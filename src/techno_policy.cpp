// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Ext/TechnoType/Body.cpp and Ext/UnitType/Body.cpp.
#include "techno_policy_api.h"
#include "queue_policy.h"
#include "range_policy.h"
#include "provider_rules.h"
#include "range_extras.h"
#include <charconv>

namespace {
bool Enabled(const YR_SidebarConfigV2& config, const char* section, const char* key)
{
    // An explicit map "no" cancels a rules "yes". An absent or unparseable
    // overlay leaves the previously configured value intact.
    auto source = [&](uint32_t ini) {
        char value[32]{};
        if (config.read(config.context,ini,section,key,value,sizeof(value)) <= 0) return -1;
        // Mix Utilities/Parser.h accepts the first ASCII character.
        switch (*value) {
        case '1': case 'T': case 't': case 'Y': case 'y': return 1;
        case '0': case 'F': case 'f': case 'N': case 'n': return 0;
        default: return -1;
        }
    };
    const int overlay = source(YR_INI_MAP);
    return (overlay < 0 ? source(YR_INI_RULES) : overlay) == 1;
}

uint32_t __cdecl Configure(const YR_SidebarConfigV2* config, int32_t kind, const char* id)
{
    if (!config || !config->read || !id || !*id || kind < 0 || kind > YR_TECHNO_BUILDING) return 0;
    uint32_t result = 0;
    if (Enabled(*config,id,"NoManualMove")) result |= PH_NO_MANUAL_MOVE;
    if (Enabled(*config,id,"NoAutoFire.AI")) result |= PH_NO_AUTO_FIRE_AI;
    if (kind == YR_TECHNO_UNIT) {
        if (Enabled(*config,id,"NoManualEject")) result |= PH_NO_MANUAL_EJECT;
        if (Enabled(*config,id,"Deploy.SkipPassengerUnload")) result |= PH_DEPLOY_SKIP_PASSENGER_UNLOAD;
        if (Enabled(*config,id,"Deploy.NoPassenger")) result |= PH_DEPLOY_NO_PASSENGER;
    }
    return result;
}
}

extern "C" const PhobosTechnoPolicyV1* PhobosTechnoPolicyAPI()
{
    static const PhobosTechnoPolicyV1 policy{sizeof(policy),1,Configure};
    return &policy;
}

namespace {
PhobosPlacement::ProviderRules providers;
bool invalidProviders{};
constexpr auto allowed="Adjacent.Allowed";
constexpr auto disallowed="Adjacent.Disallowed";
constexpr auto allowedExtra="Adjacent.AllowedExtra";
constexpr auto deniedExtra="Adjacent.DisallowedExtra";
PhobosPlacement::ExtraRules extra;
bool checkExtra{};
int32_t __cdecl keepList(const char* key) noexcept {
    return key && (!_stricmp(key,allowed) || !_stricmp(key,disallowed) ||
        !_stricmp(key,allowedExtra) || !_stricmp(key,deniedExtra));
}
int32_t __cdecl beginExtra(const YR_SidebarConfigV2* cfg) noexcept {
    extra.clear();
    checkExtra=cfg && cfg->read && Enabled(*cfg,"General","CheckExtraBaseNormal");
    return checkExtra;
}
int32_t __cdecl unitExtra(const YR_SidebarConfigV2* cfg,int32_t key,const char* id) noexcept {
    if (!checkExtra || !cfg || !cfg->read || key<0 || !id || !Enabled(*cfg,id,"ExtraBaseNormal")) return 0;
    try { extra.addUnit(key,Enabled(*cfg,id,"ExtraBaseForAllyBuilding")); }
    catch (...) { invalidProviders=true; return 0; }
    return 1;
}
void __cdecl targetExtra(const YR_SidebarConfigV2* cfg,YR_RangeHas has,YR_RangeFind find,int32_t index,const char* id) noexcept {
    if (!cfg || !cfg->read || !has || !find || !id || index<0 || invalidProviders) return;
    int radius=0;
    if (Enabled(*cfg,id,"Adjacent.Disallowed.Prohibit")) {
        for (auto layer:{YR_INI_RULES,YR_INI_MAP}) {
            char buf[32]{};
            if (cfg->read(cfg->context,layer,id,"Adjacent.Disallowed.ProhibitDistance",buf,sizeof(buf))<=0) continue;
            int value=0;
            const auto end=buf+strlen(buf);
            const auto result=std::from_chars(buf,end,value);
            if (result.ec==std::errc{} && result.ptr==end) radius=value>0?value:0;
        }
    }
    if (!checkExtra && !radius) return;
    auto list=[&](const char* key) {
        char text[4096]{};
        if (checkExtra) {
            const auto layer=has(cfg->context,YR_INI_MAP,id,key)?YR_INI_MAP:YR_INI_RULES;
            cfg->read(cfg->context,layer,id,key,text,sizeof(text));
        }
        return PhobosPlacement::ProviderRules::parse(text,find);
    };
    try { extra.addTarget(index,list(allowedExtra),list(deniedExtra),radius); }
    catch (...) { invalidProviders=true; }
}
void __cdecl addProvider(const YR_SidebarConfigV2* cfg,YR_RangeHas has,YR_RangeFind find,int32_t index,const char* id) noexcept {
    if (!cfg || !cfg->read || !id || !has || !find || invalidProviders) return;
    auto read=[&](const char* key,char (&text)[4096]) {
        auto layer=has(cfg->context,YR_INI_MAP,id,key)?YR_INI_MAP:YR_INI_RULES;
        cfg->read(cfg->context,layer,id,key,text,sizeof(text));
    };
    char yes[4096]{},no[4096]{};
    read(allowed,yes);
    read(disallowed,no);
    try {
        providers.add(index,Enabled(*cfg,id,"NoBuildAreaOnBuildup"),yes,no,
            Enabled(*cfg,id,"Adjacent.Disallowed.Prohibit"),find);
    } catch (...) { invalidProviders=true; }
}
}
extern "C" const PhobosAdjacencyV1* PhobosAdjacencyAPI()
{
    static const PhobosAdjacencyV1 api{sizeof(api),
        [](int32_t target)->uint32_t {
            return invalidProviders ? (PH_ADJ_FILTER | PH_ADJ_VETO) : providers.flags(target);
        }};
    return &api;
}

extern "C" const YR_RangeFilterV1* PhobosProvidersAPI()
{
    static const YR_RangeFilterV1 api{sizeof(api),
        []{ providers.clear(); invalidProviders=false; },keepList,addProvider,
        [](int32_t target,int32_t provider,int32_t own,int32_t building)->int32_t {
            return invalidProviders ? -1 : providers.test(target,provider,own!=0,building!=0);
        }};
    return &api;
}

extern "C" const YR_RangeExtrasV1* PhobosRangeExtrasAPI()
{
    static const YR_RangeExtrasV1 api{sizeof(api),beginExtra,unitExtra,targetExtra,
        [](int32_t target,int32_t key,int32_t own)->int32_t {
            return !invalidProviders && extra.accepts(target,key,own!=0);
        },
        [](int32_t target)->int32_t { return extra.distance(target); }};
    return &api;
}

// Mix Ext/Rules/Body.cpp and Ext/Building/Hooks.cpp (EnableBuildingProductionQueue).
extern "C" const YR_QueuePolicyV1* PhobosQueuePolicyAPI()
{
    static const YR_QueuePolicyV1 policy{sizeof(policy),
        [](const YR_SidebarConfigV2* config) -> int32_t {
            return config && config->read && Enabled(*config, "General", "BuildingProductionQueue");
        }};
    return &policy;
}
