// SPDX-License-Identifier: GPL-3.0-or-later
#include "team_combat_api.h"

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
