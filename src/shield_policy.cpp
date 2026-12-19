// SPDX-License-Identifier: GPL-3.0-or-later
#include "rule_views.h"
#include "shield_policy.h"
#include <algorithm>
#include <cmath>
#include <charconv>
#include <cstring>
#include <set>
#include <string>

namespace {
std::set<std::string,std::less<>> registered;
bool failed{};
int32_t __cdecl begin(const YR_SidebarConfigV2* cfg,YR_ListEntriesV1 values) noexcept {
    registered.clear();
    failed=false;
    if (!cfg || !values) return 0;
    auto visit=[](void*,const char* name) noexcept {
        if (!name || !*name || !strcmp(name,"none") || strlen(name)>=128) return;
        try { registered.emplace(name); } catch (...) { failed=true; }
    };
    // Registration values are visited once per scenario. Runtime lookups
    // use the host's compiled profiles and never enumerate this list.
    values(cfg->context,YR_INI_RULES,"ShieldTypes",visit,nullptr);
    values(cfg->context,YR_INI_MAP,"ShieldTypes",visit,nullptr);
    if (failed) registered.clear();
    return !registered.empty();
}
int32_t __cdecl bind(const YR_SidebarConfigV2* cfg,const char* type,YR_ShieldRuleV1* out) noexcept {
    if (!cfg || !cfg->read || !type || !out) return 0;
    auto& r=*out;
    r={};
    auto read=[&](const char* section,const char* key,char (&s)[128]) {
        s[0]=0;
        if (!cfg->read(cfg->context,YR_INI_MAP,section,key,s,sizeof s) &&
            !cfg->read(cfg->context,YR_INI_RULES,section,key,s,sizeof s)) s[0]=0;
        s[127]=0;
        return s[0]!=0;
    };
    if (!read(type,"ShieldType",r.name) || !registered.contains(r.name)) return 0;
    char text[128]{};
    auto number=[&](const char* key,double fallback) {
        if (!read(r.name,key,text)) return fallback;
        double d{};
        auto end=text+strlen(text);
        const bool percent=end[-1]=='%';
        if (percent) --end;
        auto result=std::from_chars(text,end,d);
        if (result.ec!=std::errc{} || result.ptr!=end || !std::isfinite(d)) return fallback;
        return percent ? d*.01 : d;
    };
    auto flag=[&](const char* key,bool fallback) {
        return !read(r.name,key,text) ? fallback :
            (!_stricmp(text,"yes") || !_stricmp(text,"true") || !strcmp(text,"1"));
    };
    r.maximum=int(std::clamp(number("Strength",0),0.,2147483647.));
    if (!r.maximum) return 0;
    auto points=[&](const char* key) {
        double a=number(key,0);
        return int(std::round(std::clamp(a<=1 ? a*r.maximum : a,0.,double(r.maximum))));
    };
    auto frames=[&](const char* key){return int(std::clamp(number(key,0)*900.,0.,2147483647.));};
    r.initial=int(std::clamp(number("InitialStrength",r.maximum),0.,double(r.maximum)));
    r.heal=points("SelfHealing");
    r.interval=frames("SelfHealing.Rate");
    r.respawn=points("Respawn");
    r.delay=frames("Respawn.Rate");
    r.absorb=int(std::round(1000.*std::clamp(number("AbsorbPercent",1),0.,1.)));
    r.pass=int(std::round(1000.*std::clamp(number("PassPercent",0),0.,1.)));
    r.discard=flag("AbsorbOverDamage",false);
    r.restart=flag("SelfHealing.RestartInCombat",true);
    r.offset=int(std::clamp(number("BracketDelta",0),-128.,128.));
    return 1;
}
}
extern "C" const YR_ShieldPolicyV1* PhobosShieldAPI() {
    static const PhobosShieldRulesV1 api{{sizeof(api),begin,bind},PhobosRules::bind_defense};
    return &api.base;
}
