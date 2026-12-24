// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_ini.hpp"

namespace PhobosAI {
// X088. Permission for the initial candidate scan only. Never use it to
// suppress ordinary damage, script or diplomacy changes in Add_Anger.
inline bool FirstAlly(const YR_SidebarConfigV2* cfg) noexcept {
    if (!cfg || !cfg->read) return false;
    uint32_t allow=1;
    const auto result=YRpp::Ini::Read<64>(*cfg,"General","AIAngerOnAlly",
        YR_INI_RULES,YR_INI_MAP,[&](auto text){return YRpp::Ini::Boolean(text,allow);});
    return result!=YRpp::Ini::Result::Invalid && allow!=0;
}
}
