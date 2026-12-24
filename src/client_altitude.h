// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phase3_rule_text.h"
#include "yrpp_ini.hpp"
#include <cmath>
#include <limits>

namespace PhobosClient {
// Pure display arithmetic. Never infer a level from a rounded native
// brightness delta. The ground term excludes both the old level bias
// and any old bridge bonus, but includes the class's extra light.
struct Altitude {
    double aircraft=1.,jumpjet=0.;
    void bind(const YR_SidebarConfigV2& cfg) noexcept {
        *this={};
        const auto read=[&](const char* name,double& value) {
            YRpp::Ini::Read<80>(cfg,"AudioVisual",name,YR_INI_RULES,YR_INI_MAP,[&](auto token){
                double parsed{};
                if (!PhobosRules::Text::ParseReal(token,parsed) || !std::isfinite(parsed)) return false;
                value=parsed;
                return true;
            });
        };
        read("AircraftLevelLightMultiplier",aircraft);
        read("JumpjetLevelLightMultiplier",jumpjet);
    }
    enum class Kind { Unknown,Aircraft,Jumpjet };
    bool calculate(Kind kind,int height,int levelHeight,int bridgeLevels,int levelLight,
                   int ground,int32_t& output) const noexcept {
        if ((kind!=Kind::Aircraft && kind!=Kind::Jumpjet) || height<=0 || levelHeight<=0 ||
            (bridgeLevels && (kind!=Kind::Jumpjet || bridgeLevels!=4))) return false;
        const double levels=height/double(levelHeight)-bridgeLevels;
        const double delta=levelLight*levels*(kind==Kind::Aircraft ? aircraft : jumpjet);
        if (!std::isfinite(delta) || delta<(std::numeric_limits<int32_t>::min)() ||
            delta>(std::numeric_limits<int32_t>::max)()) return false;
        const int64_t value=int64_t(ground)+int64_t(levelLight)*bridgeLevels+int32_t(delta);
        if (value<0 || value>4096) return false;
        output=int32_t(value);
        return true;
    }
};
}
