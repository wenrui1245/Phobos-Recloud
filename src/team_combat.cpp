// SPDX-License-Identifier: GPL-3.0-or-later
#include "team_combat_api.h"
#include <algorithm>
#include <cstddef>
#include <cstring>

namespace {
int32_t __cdecl Plan(int32_t id,int32_t argument,PH_CombatPlanV1* result)
{
    if (!result) return 0;
    auto& p = *result;
    p = {};
    p.value = argument;
    if (id >= 10000 && id <= 10017) {
        p.kind = PH_COMBAT_ATTACK;
        p.threat = id >= 10010;
        p.farther = p.threat ? id >= 10014 : id >= 10005;
        const int variant = p.threat ? (id-10010)%4 : (id-10000)%5;
        p.list = variant >= 2;
        p.random = variant == 4;
        p.single = variant & 1;
    } else if (id >= 10050 && id <= 10061) {
        p.kind = PH_COMBAT_MOVE;
        p.farther = id >= 10056;
        p.friendly = (id-10050)%6 >= 3;
        p.list = (id-10050)%3 != 0;
        p.random = (id-10050)%3 == 2;
    } else switch (id) {
    case 12000: p.kind = PH_COMBAT_WAIT; if (argument <= 0) p.value = -1; break;
    case 12001: p.kind = PH_COMBAT_DISTANCE; if (argument <= 0) p.value = -1; break;
    case 12002: if (argument >= 0 && argument <= 2) p.kind = PH_COMBAT_END_MODE; break;
    case 14000: if (argument > 0) p.kind = PH_COMBAT_REWARD; break;
    case 14004: p.kind = PH_COMBAT_ENEMY; if (argument < 0 || argument > 2) p.value = -1; break;
    default: return 0;
    }
    return 1;
}

double __cdecl Score(const PH_CombatPlanV1* plan,const PH_CombatTargetV1* target)
{
    if (!plan || !target) return 0;
    const auto& c = *target;
    if (!plan->threat) return plan->farther ? double(c.distance) : -double(c.distance);
    double risk = c.risk + c.special + c.enemy_bonus;
    if (c.maximum > 0) risk += c.health * (1.0 - double(c.health)/c.maximum);
    double value = risk * 128.0 / (1.0 + c.distance/256.0);
    if (c.vhp == 1) {
        if (c.estimated <= 0) value *= .5;
        else if (c.estimated <= c.maximum/2) value *= 2;
    }
    return plan->farther ? -value : value;
}
}
extern "C" const PhobosTeamCombatV1* PhobosTeamCombatAPI()
{
    static constexpr PhobosTeamCombatV1 api{sizeof(PhobosTeamCombatV1),1,Plan,Score};
    return &api;
}

#include "team_decisions_api.h"
#include "team_decisions.h"
#include "type_values.h"
namespace {
int32_t __cdecl TeamSettings(const YR_SidebarConfigV2* c,PH_TeamSettingsV1* out) {
    if (!c || !c->read || !out) return 0;
    const PhobosRules::Rules ai{*c,"AI"},general{*c,"General"};
    *out={general.flag("ExtendedStray",0),ai.flag("AI.Scheduler",0),ai.flag("AI.Retarget",0),
        ai.number("AI.Retarget.Interval",30,1,900),ai.number("AI.Retarget.HoldFrames",90,0,18000),
        ai.number("AI.Strategy.AssaultPeriod",0,0,180000),ai.number("AI.Strategy.ScanBudget",12,1,64),
        ai.real("AI.Retarget.RiskWeight",1.,0.,1000.),ai.real("AI.Retarget.Improvement",.3,0.,1000.),
        ai.number("AI.Retarget.SearchRadius",12,2,32),ai.number("AI.Retarget.ScanBudget",128,8,2048),
        ai.number("AI.Retarget.PairBudget",16,1,128),ai.number("AI.Retarget.OrderBudget",4,1,64),
        ai.number("AI.Retarget.Horizon",180,15,600),ai.number("AI.Retarget.ThreatRadius",8,2,32)};
    return 1;
}
int32_t __cdecl TriggerSettings(const YR_SidebarConfigV2* c,const char* name,PH_ScheduleRulesV1* out) {
    if (!c || !c->read || !name || !out) return 0;
    *out={-1,0,-1,0,0};
    const auto read=[&](const char* key,int32_t& v,int lo,int hi) {
        const auto assign=[&](auto token) {
            int32_t n{};if (!YRpp::Ini::Integer(token,n)) return false;
            v=(std::clamp)(n,lo,hi);return true;
        };
        YRpp::Ini::Read<80>(*c,name,key,YR_INI_RULES,YR_INI_AI,assign);
        YRpp::Ini::Read<80>(*c,name,key,YR_INI_MAP,YR_INI_MAP,assign);
    };
    read("AI.Group",out->group,-1,INT_MAX);read("AI.Priority",out->priority,INT_MIN,INT_MAX);
    read("AI.MaxPreparing",out->maximum,0,INT_MAX);read("AI.PrepareTimeout",out->timeout,0,180000);
    YRpp::Ini::Read<514>(*c,name,"AI.MapRole",YR_INI_AI,YR_INI_MAP,[&](auto text) {
        int roles=0;
        while (!text.empty()) {
            const auto comma=text.find(',');const auto part=YRpp::Ini::Trim(text.substr(0,comma));
            if (PhobosRules::Text::detail::EqualIgnoreCase(part,"naval")) roles|=1;
            if (PhobosRules::Text::detail::EqualIgnoreCase(part,"antiair")) roles|=2;
            if (comma==text.npos) break;text.remove_prefix(comma+1);
        }
        out->map_roles=roles;return true;
    });
    return 1;
}
int32_t __cdecl PatrolPlan(int32_t argument,PH_PatrolV1* out) {
    PhobosTeams::Patrol p{};if (!out || !PhobosTeams::DecodePatrol(argument,p)) return 0;
    *out={p.mask,p.list,p.mode,int(p.allies),int(p.attackable)};return 1;
}
int32_t __cdecl CloseTeam(int32_t moving,int32_t cell,int32_t stray,int32_t distance,
    void* context,int32_t (__cdecl *occupied)(void*,int32_t)) {
    if (!occupied) return 0;
    return PhobosTeams::CloseEnough(true,moving!=0,cell!=0,stray,distance,
        [&](int r){return occupied(context,r);});
}
int32_t __cdecl Preparation(const PH_PreparationV1* p) {
    if (!p) return 0;
    const auto result=PhobosTeams::Timeout({p->origin,p->created,p->frame,p->timeout,p->total,p->required,
        p->launched!=0,p->full!=0,p->forced!=0,p->dirty!=0,p->cancelling!=0},p->released);
    return result==PhobosTeams::Update::Wait ? 1 : result==PhobosTeams::Update::Release ? 2:0;
}
int32_t __cdecl ReviewTeam(const PH_ExchangeV1* current,const PH_ExchangeV1* alternative,double cost,
    double risk,double improvement,int32_t elapsed,int32_t hold,double target,double leader) {
    if (!current) return 0;
    const auto convert=[](const PH_ExchangeV1& e){return PhobosTeams::Exchange{e.reward,e.loss,e.travel,
        e.dps,e.health,e.known!=0,e.eligible!=0,e.in_range!=0};};
    auto a=alternative ? convert(*alternative):PhobosTeams::Exchange{};
    return int(PhobosTeams::Review(convert(*current),alternative ? &a:nullptr,cost,risk,improvement,
        elapsed,hold,target,leader));
}
}
namespace {
int32_t __cdecl TeamSettingsLegacy(const YR_SidebarConfigV2* c,PH_TeamSettingsV1* out) {
    if (!out) return 0;
    PH_TeamSettingsV1 full{};const auto result=TeamSettings(c,&full);
    if (result==1) std::memcpy(out,&full,offsetof(PH_TeamSettingsV1,threat_radius));
    return result;
}
}
extern "C" const PhobosTeamDecisionsV1* PhobosTeamDecisionsLegacyAPI() {
    static constexpr PhobosTeamDecisionsV1 api{sizeof(api),1,TeamSettingsLegacy,TriggerSettings,PatrolPlan,
        CloseTeam,Preparation,ReviewTeam};return &api;
}
extern "C" const PhobosTeamDecisionsV1* PhobosTeamDecisionsAPI() {
    static constexpr PhobosTeamDecisionsV1 api{sizeof(api),1,TeamSettings,TriggerSettings,PatrolPlan,
        CloseTeam,Preparation,ReviewTeam};return &api;
}

#include "ai_field_policy.inc"
