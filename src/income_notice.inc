// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "yrpp_b_api.h"

// Local presentation only. House parser is the same as the SW audience
// parser. Bind global settings once, then copy into building overrides.
namespace PhobosIncome {
struct Style {
    int enabled{},allowAI=1,delay=15,audience=15,x{},y{};
    template<class Parser> void bind(const PhobosRules::Rules& rules,bool global,Parser parseHouse) {
        enabled=rules.flag("DisplayIncome",enabled);
        delay=rules.number("DisplayIncome.Delay",delay,0,INT32_MAX);
        if (!delay) delay=1;
        YRpp::Ini::Read<256>(rules.ini,rules.section,"DisplayIncome.Houses",YR_INI_RULES,YR_INI_MAP,
            [&](auto text) {
                const int mask=parseHouse(text);
                if (unsigned(mask)>15) return false;
                audience=mask;
                return true;
            });
        if (global) {
            allowAI=rules.flag("DisplayIncome.AllowAI",allowAI);
            return;
        }
        YRpp::Ini::Read<96>(rules.ini,rules.section,"DisplayIncome.Offset",YR_INI_RULES,YR_INI_MAP,
            [&](auto text) {
                std::array<int32_t,2> point{};
                if (!YRpp::Ini::Integers(text,point) || point[0]<-8192 || point[0]>8192 ||
                    point[1]<-8192 || point[1]>8192) return false;
                x=point[0];y=point[1];return true;
            });
    }
    bool accepts(const YR_BEventV1& event) const noexcept {
        return enabled && audience && event.struct_size>=sizeof(event) &&
            event.stage==YR_B_SETTLED && event.original && event.actor.registration &&
            event.actor.kind==YR_TECHNO_BUILDING && event.owner.generation &&
            (event.kind==YR_B_SETTLED_GRIND || event.kind==YR_B_SETTLED_ORE || event.kind==YR_B_SETTLED_REPAIR);
    }
};
}
