// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_ini.hpp"
#include "yrpp_b2_plans.h"

namespace PhobosRoutes {
inline int32_t __cdecl Expansion(const YR_SidebarConfigV2* cfg,YR_ExpansionPlanV1* out) noexcept {
    if (!cfg || !cfg->read || !out || out->struct_size<sizeof(*out)) return 0;
    // Mix AIBaseGrowth::Role. The host's existing lists retain native
    // availability, payment, in-flight orders and per-difficulty counts.
    YR_ExpansionPlanV1 p{out->struct_size,900,300,1,
        {YR_B2_SUPER,YR_B2_WEAPONS,YR_B2_HELIPAD,YR_B2_BARRACKS,YR_B2_NAVAL}};
    const auto read=[&](const char* key,int32_t& dest,int32_t lo,int32_t hi) {
        return YRpp::Ini::Read<80>(*cfg,"AI",key,YR_INI_RULES,YR_INI_MAP,[&](auto token) {
            int32_t n{};
            if (!YRpp::Ini::Integer(token,n)) return false;
            dest=n<lo ? lo : n>hi ? hi : n;
            return true;
        })!=YRpp::Ini::Result::Invalid;
    };
    // ExpansionRetryDelay is a separate 150..18000 setting in BaseRules.
    if (!read("AI.BuildingPlanner.ExpansionStallDelay",p.stall,150,18000) ||
        !read("AI.BuildingPlanner.RetryDelay",p.retry,30,3600)) return 0;
    p.compact=YRpp::Ini::RulesFlag(*cfg,"AI","AI.BuildingPlanner.Compact",true);
    *out=p;
    return 1;
}
}
