// SPDX-License-Identifier: GPL-3.0-or-later
#include "passenger_rules.h"
#include <climits>
#include <cfloat>

namespace PhobosCargo {
constexpr unsigned self=1,allied=2,enemy=4,neutral=8;

bool Houses(const PhobosRules::Rules& c,const char* key,unsigned& result) {
    return YRpp::Ini::Read<256>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view text) {
            unsigned mask=0;
            // One ordered list per INI layer, at most 254 bytes at bind.
            for (;;) {
                const auto pos=text.find(',');
                const auto token=YRpp::Ini::Trim(text.substr(0,pos));
                const auto is=[&](const char* str) {
                    return token.size()==std::strlen(str) && !_strnicmp(token.data(),str,token.size());
                };
                if (is("self") || is("owner")) mask|=self;
                else if (is("allies") || is("ally")) mask|=allied;
                else if (is("enemy") || is("enemies")) mask|=enemy;
                else if (is("team")) mask|=self|allied;
                else if (is("others")) mask|=allied|enemy;
                else if (is("all")) mask|=15;
                else if (is("neutral")) mask|=neutral;
                else if (!is("none")) return false;
                if (pos==text.npos) break;
                text.remove_prefix(pos+1);
            }
            result=mask;
            return true;
        })!=YRpp::Ini::Result::Invalid;
}
bool Read(const PhobosRules::Rules& source,Policy& result) {
    Policy p;
    // Rate=0 removes the policy unless this very layer requests cost.
    // Resolve both activation keys once per layer, before any modifiers.
    const auto activate=[&](uint32_t layer) {
        int rate=-1,cost=-1;
        YRpp::Ini::Read<80>(source.ini,source.section,"PassengerDeletion.Rate",layer,layer,
            [&](std::string_view v) {
                int value{};
                if (!PhobosRules::Text::ParseInt(v,value) || value<0) return false;
                rate=value;
                return true;
            });
        YRpp::Ini::Read<80>(source.ini,source.section,"PassengerDeletion.UseCostAsRate",layer,layer,
            [&](std::string_view v){return PhobosRules::Text::ParseBool(v,cost);});
        if (rate>=0) p.rate=rate;
        if (cost>=0 || rate==0) p.byCost=cost==1;
        return p.byCost || p.rate>0;
    };
    const bool inherited=activate(YR_INI_RULES);
    if (!activate(YR_INI_MAP)) return false;
    // When the map creates the policy, no rules-layer modifiers exist.
    // This view is borrowed only for the synchronous reads below.
    auto* original=&source.ini;
    const YR_SidebarConfigV2 mapOnly{nullptr,&original,
        [](void* ctx,uint32_t layer,const char* section,const char* key,char* dest,uint32_t cap)->int32_t {
            if (layer!=YR_INI_MAP) return 0;
            const auto& ini=**static_cast<const YR_SidebarConfigV2* const*>(ctx);
            return ini.read(ini.context,layer,section,key,dest,cap);
        },nullptr};
    const PhobosRules::Rules c{inherited ? source.ini : mapOnly,source.section};
    p.bySize=c.flag("PassengerDeletion.Rate.SizeMultiply",1)!=0;
    p.cap=c.number("PassengerDeletion.CostRateCap",-1,0,INT_MAX);
    p.costFactor=c.real("PassengerDeletion.CostMultiplier",1,0,DBL_MAX);
    p.dontScore=c.flag("PassengerDeletion.DontScore",0)!=0;
    p.refund=c.flag("PassengerDeletion.Soylent",0)!=0;
    p.display=c.flag("PassengerDeletion.DisplaySoylent",0)!=0;
    p.refundFactor=c.real("PassengerDeletion.SoylentMultiplier",1,0,DBL_MAX);
    p.underEMP=c.flag("PassengerDeletion.UnderEMP",0)!=0;
    if (!Houses(c,"PassengerDeletion.DisplaySoylentToHouses",p.displayHouses) ||
        !Houses(c,"PassengerDeletion.AllowedHouses",p.targets) ||
        !Houses(c,"PassengerDeletion.SoylentAllowedHouses",p.refunds)) return false;
    result=p;
    return true;
}

Step Decide(const Policy& p,Timer& timer,const YR_TechnoRefV1& carrier,
            std::span<const YR_SeatInfoV1> seats,YR_CargoSettlementV1& out) noexcept {
    if (!carrier.generation || !carrier.registration || !carrier.id) return Step::Invalid;
    if (!seats.empty() && !p.underEMP &&
        (seats.front().flags&(YR_SEAT_HOST_EMP|YR_SEAT_HOST_DISABLED))) return Step::Wait;
    // A neutral permission is additive to diplomacy for non-self riders.
    // Old seat snapshots cannot resolve neutral-only eligibility or refunds.
    const auto needsPassive=[](unsigned mask) {
        return (mask&neutral) && (mask&(allied|enemy))!=(allied|enemy);
    };
    const bool strict=needsPassive(p.targets) || (p.refund && needsPassive(p.refunds));
    // Mix EatPassengers takes the oldest eligible member, not the head.
    // Only this carrier's native hold is available. Search from the tail
    // so an unrestricted configuration checks exactly one ordinary seat.
    for (auto it=seats.rbegin();it!=seats.rend();++it) {
        const auto& row=*it;
        if (row.flags&YR_SEAT_SLING) continue;
        if (strict && !(row.flags&YR_SEAT_RELATION_VALID)) return Step::Invalid;
        unsigned side=self;
        if (row.member_owner!=row.carrier_owner) {
            side=(row.flags&YR_SEAT_ALLIED) ? allied : enemy;
            if (strict && (row.flags&YR_SEAT_PASSIVE)) side|=neutral;
        }
        if (!(p.targets&side)) continue;
        if (row.member.generation!=carrier.generation || !row.member.registration ||
            row.member.id==carrier.id || !row.member.id) return Step::Invalid;
        if (timer.remaining<0) {
            double ticks=p.rate;
            if (p.byCost) {
                if (row.cost<0) return Step::Invalid;
                ticks=row.cost*p.costFactor;
                if (p.cap>=0 && ticks>p.cap) ticks=p.cap;
            } else if (p.bySize) {
                if (!std::isfinite(row.size) || row.size<0) return Step::Invalid;
                if (row.size>1) ticks*=std::floor(row.size+0.5);
            }
            if (!(ticks>=0 && ticks<=INT_MAX)) return Step::Invalid;
            timer.remaining=int(ticks);
            return Step::Wait;
        }
        if (timer.remaining>0 && --timer.remaining>0) return Step::Wait;
        out={};
        out.request={sizeof(out),YR_CARGO_SETTLE,carrier,row.member,row.carrier_owner,row.member_owner,{}};
        out.credit_kill=!p.dontScore;
        out.factor=p.refund && (p.refunds&side) ? p.refundFactor : 0.;
        out.suppression_ticks=(row.flags&YR_SEAT_PARASITE) ? 50 : 0;
        timer={};
        return Step::Ready;
    }
    timer={};
    return Step::Wait;
}
}
