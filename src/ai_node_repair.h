// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_ini.hpp"

namespace PhobosAI {
// Mix House/Body.cpp:892 accepts a prefix of at most three booleans.
// A missing slot inherits Basic, including when the last explicit slot is
// false. Only a host-resolved House.IniName is a valid local section.
struct NodeRepair {
    uint8_t supplied{},values{};
    YRpp::Ini::Result bind(const YR_SidebarConfigV2& cfg,const char* section) noexcept {
        using namespace YRpp::Ini;
        *this={};
        if (!section || !*section) return Result::Missing;
        return Read<80>(cfg,section,"RepairBaseNodes",YR_INI_MAP,YR_INI_MAP,
            [&](std::string_view text) {
                NodeRepair next{};
                // Only at bind time. Easy, normal, hard in file order.
                for (unsigned bit=1;bit<=4;bit<<=1) {
                    const auto comma=text.find(',');
                    uint32_t yes{};
                    if (!Boolean(text.substr(0,comma),yes)) return false;
                    next.supplied|=uint8_t(bit);
                    if (yes) next.values|=uint8_t(bit);
                    if (comma==text.npos) {
                        *this=next;
                        return true;
                    }
                    text.remove_prefix(comma+1);
                }
                return false;
            });
    }
    bool enabled(int difficulty,bool global) const noexcept {
        if (unsigned(difficulty)>=3) return global;
        const auto bit=1u<<difficulty;
        return supplied&bit ? (values&bit)!=0 : global;
    }
    bool grant(int difficulty,bool global,int mode,int preplaced,int repair,
               int original,int current) const noexcept {
        return !mode && !preplaced && !repair && !original && !current && enabled(difficulty,global);
    }
};
}
