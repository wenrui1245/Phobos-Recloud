// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include <algorithm>
#include <climits>

namespace PhobosAI {
struct MapRole {
    bool enabled{};
    double naval=2.,antiAir=1.5;
    enum : unsigned { Naval=1, AntiAir=2 };
    void bind(const PhobosRules::Rules& ai) {
        enabled=ai.flag("AI.MapAdaptation",0)!=0;
        naval=std::clamp(ai.real("AI.MapAdaptation.NavalWeight",2.,-1.e308,1.e308),1.,16.);
        antiAir=std::clamp(ai.real("AI.MapAdaptation.AntiAirWeight",1.5,-1.e308,1.e308),1.,16.);
    }
    static unsigned read(const PhobosRules::Rules& trigger) {
        unsigned roles=0;
        YRpp::Ini::Read<514>(trigger.ini,trigger.section,"AI.MapRole",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view text) {
                // One bounded pass at bind time for multiple roles.
                unsigned parsed=0;
                for (;;) {
                    const auto comma=text.find(',');
                    const auto token=YRpp::Ini::Trim(text.substr(0,comma));
                    if (PhobosRules::Text::detail::EqualIgnoreCase(token,"naval")) parsed|=Naval;
                    if (PhobosRules::Text::detail::EqualIgnoreCase(token,"antiair")) parsed|=AntiAir;
                    if (comma==text.npos) break;
                    text.remove_prefix(comma+1);
                }
                roles=parsed;return true;
            });
        return roles;
    }
    // Island requires a completed water + ground connectivity evaluation
    // including repairable bridges. The trigger's stored weight is immutable.
    int weight(int current,unsigned roles,bool active,bool scanned,bool island) const noexcept {
        if (!enabled || !active || !scanned || !island || current<=0 || current==5000) return current;
        const double factor=(std::max)(roles&Naval ? naval:1.,roles&AntiAir ? antiAir:1.);
        return int((std::min)(double(INT_MAX),current*factor));
    }
};
}
