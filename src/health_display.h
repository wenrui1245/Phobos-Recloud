// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include <algorithm>
#include <cmath>

namespace PhobosHealth {
struct Type {
    bool hide{},hidePips{},permanent{},permanentPips{};
};
inline Type read(const PhobosRules::Rules& src) {
    return {src.flag("HealthBar.Hide",0)!=0,src.flag("HealthBar.HidePips",0)!=0,
        src.flag("HealthBar.Permanent",0)!=0,src.flag("HealthBar.Permanent.PipScale",0)!=0};
}
struct Fill { int count,translucency; };
// Hooks.Pips.cpp 145-177. Keep the two legacy rounding steps, including
// the 24.5% threshold. Evaluate at the actual host-selected pip count.
inline bool fill(int hp,int maximum,int length,Fill& out) noexcept {
    if (maximum<=0 || hp<0 || length<=0) return false;
    const double health=double((std::min)(hp,maximum))/maximum;
    const double per=1./length;
    int n=int(std::floor(health*length));
    if (n<length && std::round(100*((health-per*n)/per))>=25.) ++n;
    const double last=std::clamp(health-per*(n-1),0.,per);
    const int percent=int(std::round(100*(last/per)));
    out={n,!n || percent>=100 ? 0 : percent>=75 ? 25 : percent>=50 ? 50 : 75};
    return true;
}
}
