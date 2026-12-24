// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_conditions_api.h"
#include <charconv>
#include <climits>
#include <string_view>

namespace PhobosRoutes {
// Mix Misc/AITriggerConditions.cpp:207-265. Folded tokens at bind time only.
// Children, route/object IDs, depth and graph sharing remain host-owned.
inline int32_t __cdecl Condition(const char* type,const char* subject,const char* op,
    uint32_t* kind,uint32_t* who,uint32_t* cmp) noexcept {
    if (!type || !subject || !op || !kind || !who || !cmp ||
        kind==who || who==cmp || kind==cmp) return 0;
    const std::string_view t=type,h=subject,o=op;
    const uint32_t k=t=="ALL" ? PH_AI_ALL:t=="ANY" ? PH_AI_ANY:t=="NOT" ? PH_AI_NOT:
        t=="COUNT" ? PH_AI_COUNT:t=="PREREQUISITE" ? PH_AI_PREREQUISITE:
        t=="MONEY" ? PH_AI_MONEY:t=="POWERSURPLUS" ? PH_AI_POWER_SURPLUS:
        t=="LOWPOWER" ? PH_AI_LOW_POWER:t=="SUPERWEAPON" ? PH_AI_SUPER_WEAPON:
        t=="TECHROUTE" ? PH_AI_TECH_ROUTE:t=="CAPTURERAIDS" ? PH_AI_CAPTURE_RAIDS:PH_AI_INVALID;
    if (!k) return 0;
    uint32_t s=PH_AI_SELF,c=0;
    if (k>PH_AI_NOT) {
        if (h=="ENEMY") s=PH_AI_ENEMY;
        else if (h=="NEUTRAL") s=PH_AI_NEUTRAL;
        else if (!h.empty() && h!="SELF") return 0;
        if (o.empty() || o==">=") c=PH_AI_GREATER_EQUAL;
        else if (o=="<") c=PH_AI_LESS;
        else if (o=="<=") c=PH_AI_LESS_EQUAL;
        else if (o=="==") c=PH_AI_EQUAL;
        else if (o==">") c=PH_AI_GREATER;
        else if (o=="!=") c=PH_AI_NOT_EQUAL;
        else return 0;
    }
    *kind=k;*who=s;*cmp=c;
    return 1;
}
inline int32_t __cdecl Levels(int32_t raw,int32_t global,const char* respect,
    const char* low,const char* high,int32_t* minimum,int32_t* maximum) noexcept {
    if (!minimum || !maximum || minimum==maximum || unsigned(global)>1) return 0;
    bool honor=global!=0;
    if (respect) {
        const std::string_view r=respect;
        if (r=="YES" || r=="TRUE" || r=="1") honor=true;
        else if (r!="NO" && r!="FALSE" && r!="0") return 0;
    }
    const auto parse=[](std::string_view token,int32_t& result) {
        if (token.empty()) return false;
        const auto end=token.data()+token.size();
        const auto read=std::from_chars(token.data(),end,result);
        return read.ec==std::errc{} && read.ptr==end;
    };
    int32_t lo=0,hi=-1;
    if ((low && !parse(low,lo)) || (high && !parse(high,hi)) ||
        lo<0 || hi< -1 || (honor && raw==INT_MIN)) return 0;
    if (honor && raw>lo) lo=raw;
    if (hi!=-1 && hi<lo) return 0;
    *minimum=lo;*maximum=hi;
    return 1;
}
}
