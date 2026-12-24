// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_ini.hpp"
#include "phase3_rule_text.h"

namespace PhobosRules {

using YRpp::Ini::Result;
struct Rules {
    const YR_SidebarConfigV2& ini;
    const char* section;
    template<size_t N> Result text(const char* key,char (&value)[N],uint32_t first=YR_INI_RULES,
                                   uint32_t last=YR_INI_MAP) const {
        return YRpp::Ini::Read<N+2>(ini,section,key,first,last,
            [&](std::string_view v){return Text::ParseName(v,value);});
    }
    int flag(const char* key,int fallback) const {
        YRpp::Ini::Read<80>(ini,section,key,YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v){return Text::ParseBool(v,fallback);});
        return fallback;
    }
    int number(const char* key,int fallback,int lo,int hi) const {
        YRpp::Ini::Read<80>(ini,section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
            int n{};
            if (!Text::ParseInt(v,n) || n<lo || n>hi) return false;
            fallback=n;
            return true;
        });
        return fallback;
    }
    double real(const char* key,double fallback,double lo,double hi) const {
        YRpp::Ini::Read<80>(ini,section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
            double n{};
            if (!Text::ParseReal(v,n) || !std::isfinite(n) || n<lo || n>hi) return false;
            fallback=n;
            return true;
        });
        return fallback;
    }
};
}
