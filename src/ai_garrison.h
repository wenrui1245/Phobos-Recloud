// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include <algorithm>
#include <climits>
#include <cstdlib>

namespace PhobosAI {
struct Garrison {
    using Rules=PhobosRules::Rules;
    bool enabled{};
    int limit=1;
    void bind(const Rules& ai) {
        enabled=ai.flag("AI.GarrisonDefense",0)!=0;
        limit=(std::max)(0,ai.number("AI.GarrisonDefense.MaxUnready",1,INT_MIN,INT_MAX));
    }
    bool active(bool campaign,bool human,bool passive,bool defeated) const noexcept {
        return enabled && !campaign && !human && !passive && !defeated;
    }

    // Read the effective text before validation. Never retain a base roster
    // when a supplied map ID cannot be resolved. No borrowed INI views escape.
    enum class Error { None, Country, Role, Unit, Count, Capacity };
    static YRpp::Ini::Result field(const Rules& section,const char* key,char (&text)[1025]) {
        using namespace YRpp::Ini;
        const auto copy=[&](std::string_view token) {
            if (token.empty()) return false;
            std::memcpy(text,token.data(),token.size());
            text[token.size()]=0;
            return true;
        };
        auto result=Read<1026>(section.ini,section.section,key,YR_INI_MAP,YR_INI_MAP,copy);
        return result!=Result::Missing ? result :
            Read<1026>(section.ini,section.section,key,YR_INI_RULES,YR_INI_RULES,copy);
    }
    template<class F>
    static bool tokens(std::string_view text,F accept) {
        // Only at bind time, bounded by field(). All elements matter.
        for (;;) {
            const auto split=text.find(',');
            const auto part=YRpp::Ini::Trim(text.substr(0,split));
            if (part.empty() || !accept(part)) return false;
            if (split==text.npos) return true;
            text.remove_prefix(split+1);
        }
    }
    struct Options { int index[64];unsigned size; };
    template<class Resolve>
    static YRpp::Ini::Result options(const Rules& building,Resolve resolve,Options& result) {
        char text[1025];
        using YRpp::Ini::Result;
        const auto state=field(building,"AI.GarrisonDefense.Plans",text);
        if (state!=Result::Applied) return state;
        Options staged{};
        if (!tokens(text,[&](auto id) {
            if (staged.size==64) return false;
            const int index=resolve(id);
            if (index<0) return false;
            staged.index[staged.size++]=index;
            return true;
        })) return Result::Invalid;
        result=staged;
        return state;
    }

    enum : unsigned { Air=1, Infantry=2, Armor=4 };
    struct Entry { int type,count; };
    struct Plan {
        Entry entries[64];
        unsigned size,roles;
        int total;
        bool allowed;
    };
    // Bind against the actual country and bunker. country returns -1 for
    // unknown, 0 for another country, 1 for a match. unit returns -1 for
    // unknown or ineligible (Occupier for infantry, Bunkerable for vehicles).
    template<class Country,class Unit>
    static Error compile(const Rules& section,int capacity,bool tank,Country country,Unit unit,Plan& out) {
        using YRpp::Ini::Result;
        Plan plan{};
        char text[1025];
        const auto houses=field(section,"Houses",text);
        plan.allowed=houses==Result::Missing;
        if (houses==Result::Invalid || (!plan.allowed && !tokens(text,[&](auto id) {
            const int known=country(id);
            if (known==1) plan.allowed=true;
            return known==0 || known==1;
        }))) return Error::Country;
        if (field(section,"Role",text)!=Result::Applied || !tokens(text,[&](auto id) {
            using PhobosRules::Text::detail::EqualIgnoreCase;
            if (EqualIgnoreCase(id,"antiair")) plan.roles|=Air;
            else if (EqualIgnoreCase(id,"antiinfantry")) plan.roles|=Infantry;
            else if (EqualIgnoreCase(id,"antiarmor")) plan.roles|=Armor;
            else return false;
            return true;
        })) return Error::Role;
        // Local open addressing. At most 64 distinct IDs in 128 slots.
        // Record the first occurrence so fill order never depends on hashing.
        unsigned char slots[128]{},order[64];
        unsigned length=0;
        if (field(section,"Units",text)!=Result::Applied || !tokens(text,[&](auto id) {
            if (length==64) return false;
            const int type=unit(id,tank);
            if (type<0) return false;
            unsigned i=unsigned(type)&127u;
            while (slots[i] && plan.entries[slots[i]-1].type!=type) i=(i+1)&127u;
            if (!slots[i]) {
                plan.entries[plan.size].type=type;
                slots[i]=static_cast<unsigned char>(++plan.size);
            }
            order[length++]=static_cast<unsigned char>(slots[i]-1);
            return true;
        })) return Error::Unit;
        unsigned pos=0;
        if (field(section,"Counts",text)!=Result::Applied || !tokens(text,[&](auto id) {
            int32_t count{};
            if (pos>=length || !YRpp::Ini::Integer(id,count) || count<=0 || count>INT_MAX-plan.total)
                return false;
            plan.entries[order[pos++]].count+=count;
            plan.total+=count;
            return true;
        }) || pos!=length) return Error::Count;
        if (plan.total>capacity || (tank && plan.total!=1)) return Error::Capacity;
        out=plan;
        return Error::None;
    }
    struct Need {
        double forecast;
        int coverage,lastHit;
        double demand(int now) const noexcept {
            const double estimate=std::isfinite(forecast) && forecast>0 ? forecast : 0.;
            return (1.+estimate+(lastHit>=0 && now>=lastHit && now-lastHit<1800 ? 1.:0.)) /
                (1.+(std::max)(0,coverage));
        }
    };
    struct Choice {
        int index=-1,priority{};
        unsigned roles{};
        double score{};
        // The caller provides exact own live occupant counts, never orders.
        void consider(int id,const Plan& p,bool complete,bool current,bool obtainable,
                      int now,Need air,Need infantry,Need armor) noexcept {
            if (id<0 || !p.allowed || !p.roles || (!complete && !current && !obtainable)) return;
            const int rank=current ? 3 : complete ? 2 : 1;
            const double value=(p.roles&Air ? air.demand(now):0.)+
                (p.roles&Infantry ? infantry.demand(now):0.)+(p.roles&Armor ? armor.demand(now):0.);
            if (rank<priority || (rank==priority && (rank>1 || value<=score))) return;
            index=id;priority=rank;score=value;roles=complete ? p.roles:0;
        }
    };
    enum class Start { Native, Defer, Allow };
    Start start(bool eligible,bool managed,bool obtainable,int unfinished,int cores,int pending) const noexcept {
        if (!enabled || !eligible || !managed || unfinished<0 || cores<0 || pending<0) return Start::Native;
        return obtainable && int64_t(unfinished)+cores+pending<limit ? Start::Allow:Start::Defer;
    }
    static bool stock(int dx,int dy,bool idle,bool free,bool admissible) noexcept {
        return idle && free && admissible && std::abs(int64_t(dx))+std::abs(int64_t(dy))<=20;
    }
    enum class Offer { Native, YieldOrdinary, Reserve };
    static Offer offer(int now,int last,bool ready,bool ordinary,bool miner,bool alternate,
        bool missing,bool searched,bool buildable,int funds,int cost) noexcept {
        if (!ready || miner || now<0 || (last>=0 && int64_t(now)-last<150)) return Offer::Native;
        if (ordinary && alternate) return Offer::YieldOrdinary;
        return missing && searched && buildable && funds>=(std::max)(0,cost) ?
            Offer::Reserve : Offer::Native;
    }
    enum class Order { Keep, Issue, Release, CancelOwn };
    struct Task {
        int now,progress;
        bool ownerActive,sameUnit,sameTarget,free,arrived,limbo,issued,ourOrder,canEnter;
    };
    static Order review(const Task& t) noexcept {
        if (t.arrived || !t.ownerActive || !t.sameUnit || !t.free || t.progress<0 || t.now<t.progress)
            return Order::Release;
        if (!t.sameTarget || (!t.limbo && t.now-t.progress>=1800))
            return t.issued && t.ourOrder && !t.limbo ? Order::CancelOwn : Order::Release;
        if (t.limbo) return Order::Keep;
        if (t.issued) return t.ourOrder ? Order::Keep : Order::Release;
        return t.canEnter ? Order::Issue:Order::Keep;
    }
};
}
