// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"

namespace PhobosSimulation {
// Existing host-only SharedOrders path. This policy grants no actor or
// target. Permitted checks both alliances and Allowed repeats them on
// execution with the original owner's ID and the actual sender.
inline int32_t SharePolicy(bool enabled,const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
    const auto& owner=e.owner;
    const auto& actor=e.actor;
    if (!enabled || e.original || e.current || unsigned(e.instance)>=32 ||
        unsigned(owner.slot)>=32 || owner.slot==e.instance || owner.id<=0 ||
        !owner.generation || owner.generation!=actor.generation ||
        !actor.registration || actor.id<=0 || unsigned(actor.kind)>YR_TECHNO_AIRCRAFT)
        return YR_B_PASS;
    out.value=1;
    return YR_B_SET;
}
}
