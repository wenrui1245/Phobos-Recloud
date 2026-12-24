// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shield_policy.h"
#include "type_values.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace PhobosShield {
// Configuration only. A single step cannot consume more than a full shield.
// Clamp before narrowing, including large negative fixed-point INI values.
inline void ReadRecovery(const PhobosRules::Rules& profile,YR_ShieldRuleV1& r) noexcept {
    const auto points=[&](const char* key) {
        const double a=profile.real(key,0,-DBL_MAX,DBL_MAX);
        if (a>=-1. && a<=1.) return int(std::round(a*r.maximum));
        return int(std::clamp(a,-double(r.maximum),double(r.maximum)));
    };
    const auto frames=[&](const char* key) {
        const double minutes=profile.real(key,0,0,DBL_MAX);
        return minutes>=double(INT32_MAX)/900. ? INT32_MAX : int(minutes*900.);
    };
    r.heal=points("SelfHealing");
    r.interval=frames("SelfHealing.Rate");
    r.respawn=(std::max)(0,points("Respawn"));
    r.delay=frames("Respawn.Rate");
    r.restart=profile.flag("SelfHealing.RestartInCombat",1);
}
}
