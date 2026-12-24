// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_plans.h"
namespace PhobosRoutes {
// Script masks are the public semantic predicate IDs, not native RTTIs.
// Mix Mission.Attack.cpp:693 ff. Threat distances use leader x2 / weapon x4.
inline int32_t __cdecl Target(int32_t mask,YR_TargetPlanV1* plan) noexcept {
    if (!plan || plan->struct_size<sizeof(*plan) || mask<YR_B2_ANY || mask>YR_B2_LAND) return 0;
    plan->predicate=mask;
    plan->neutral=mask==YR_B2_PASSIVE ? 2 : mask==YR_B2_THREAT || mask==YR_B2_OCCUPIED ||
        mask==YR_B2_ENGINEER || mask==YR_B2_CAPTURE || mask==YR_B2_BRIDGE_REPAIR;
    plan->threat_scale=2;
    plan->weapon_scale=4;
    return 1;
}
constexpr bool Action(int id) noexcept {
    return (id>=10000 && id<=10017) || (id>=10050 && id<=10061);
}
inline int32_t __cdecl Sample(int32_t id,int32_t,int32_t random,int32_t* out) noexcept {
    if (!out || !Action(id) || unsigned(random)>1) return 0;
    // The combat plan already decoded the ID. Request a single host draw
    // over available objects, then score the selected type, not the object.
    *out=random ? YR_B2_SAMPLE_TYPE:YR_B2_SCORE_ALL;
    return 1;
}
inline int32_t __cdecl Retry(int32_t id,int32_t left,int32_t* frames) noexcept {
    if (!frames || !Action(id) || !left || left< -1) return 0;
    *frames=30;
    return 1;
}
inline int32_t __cdecl Reward(int32_t pending,int32_t* award,int32_t* retain) noexcept {
    if (pending<0 || !award || !retain || award==retain) return 0;
    *award=pending;
    *retain=0;
    return 1;
}
inline int32_t __cdecl Enemy(int32_t mode,int32_t* next) noexcept {
    if (!next || mode< -1 || mode>2) return 0;
    *next=mode; // 2 requests the host's one synchronized fair draw.
    return 1;
}
}
