// SPDX-License-Identifier: GPL-3.0-or-later
#include "rule_views.h"
// Mix Ext/TechnoType/Body.cpp and Ext/UnitType/Body.cpp.
#include "techno_policy_api.h"
#include "queue_policy.h"
#include "range_policy.h"
#include "provider_rules.h"
#include "range_extras.h"
#include <charconv>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdlib>

namespace {
int Setting(const YR_SidebarConfigV2& config, const char* section, const char* key)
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
    return overlay < 0 ? source(YR_INI_RULES) : overlay;
}

int IntegerSetting(const YR_SidebarConfigV2& config, const char* section, const char* key, int fallback)
{
    int result = fallback;
    for (const auto ini : {YR_INI_RULES,YR_INI_MAP}) {
        char value[64]{};
        if (config.read(config.context,ini,section,key,value,sizeof(value)) <= 0) continue;
        const char* first = value;
        int base = 10;
        if (*first == '$') {
            ++first;
        } else {
            const size_t length = strlen(value);
            if (length && (value[length-1] == 'h' || value[length-1] == 'H')) {
                value[length-1] = 0;
                base = 16;
            }
        }
        char* end = nullptr;
        errno = 0;
        const long parsed = std::strtol(first,&end,base);
        if (end != first && errno != ERANGE && (base == 10 || !*end)) result = int(parsed);
    }
    return result;
}

bool Enabled(const YR_SidebarConfigV2& config, const char* section, const char* key)
{
    return Setting(config,section,key) == 1;
}

int BerzerkValue(const YR_SidebarConfigV2& config, uint32_t layer)
{
    char value[128]{};
    const int length = config.read(config.context,layer,"CombatDamage","BerzerkTargeting",
        value,sizeof(value));
    if (length <= 0 || length >= int(sizeof(value))) return -1;
    struct Token { const char* name; unsigned mask; };
    static constexpr Token names[] = {
        {"owner",1},{"self",1},{"allies",2},{"ally",2},{"enemies",4},{"enemy",4},
        {"neutral",8},{"team",3},{"others",7},{"all",15},{"none",0}};
    unsigned result = 0;
    const char* part = value;
    for (;;) {
        const char* end = part;
        while (*end && *end != ',') ++end;
        const char* first = part;
        while (first < end && (*first == ' ' || *first == '\t' || *first == '\r')) ++first;
        const char* last = end;
        while (last > first && (last[-1] == ' ' || last[-1] == '\t' || last[-1] == '\r')) --last;
        bool matched = false;
        for (const auto& token : names) {
            const size_t size = strlen(token.name);
            if (size_t(last - first) == size && _strnicmp(first,token.name,size) == 0) {
                result |= token.mask;
                matched = true;
                break;
            }
        }
        if (!matched) return -1;
        if (!*end) return int(result);
        part = end + 1;
    }
}

enum class Option : int8_t { absent = -1, off = 0, on = 1, reset = 2 };

Option ParseOption(const char* value)
{
    while (*value == ' ' || *value == '\t') ++value;
    if (!*value || !_stricmp(value, "<default>")) return Option::reset;
    switch (*value) {
    case '1': case 'T': case 't': case 'Y': case 'y': return Option::on;
    case '0': case 'F': case 'f': case 'N': case 'n': return Option::off;
    default: return Option::absent;
    }
}

Option LayerOption(const YR_SidebarConfigV2& config, uint32_t layer, const char* section,
    const char* key, const char* alias)
{
    Option result = Option::absent;
    for (const char* name : {alias, key}) {
        char value[32]{};
        if (config.read(config.context,layer,section,name,value,sizeof(value)) <= 0) continue;
        const auto parsed = ParseOption(value);
        if (parsed != Option::absent) result = parsed;
    }
    return result;
}

bool InheritedBoolean(const YR_SidebarConfigV2& config, const char* section, const char* key,
    const char* globalKey, bool fallback)
{
    for (const auto layer : {YR_INI_MAP,YR_INI_RULES}) {
        char value[32]{};
        if (config.read(config.context,layer,section,key,value,sizeof(value)) <= 0) continue;
        const auto parsed = ParseOption(value);
        if (parsed == Option::reset) break;
        if (parsed != Option::absent) return parsed == Option::on;
    }
    const int global = Setting(config,"General",globalKey);
    return global < 0 ? fallback : global == 1;
}

// Optional booleans inherit from the global setting. A map reset shadows rules.
int ApproachSetting(const YR_SidebarConfigV2& config, const char* section)
{
    for (const auto layer : {YR_INI_MAP,YR_INI_RULES}) {
        const auto value = LayerOption(config,layer,section,"ApproachTarget.StopWhenInRange",
            "AttackMove.StopWhenTargetAcquired");
        if (value == Option::reset) return -1;
        if (value != Option::absent) return int(value);
    }
    return -1;
}

int TimerSetting(const YR_SidebarConfigV2& config, const char* section, const char* key)
{
    for (const auto layer : {YR_INI_MAP,YR_INI_RULES}) {
        char value[32]{};
        if (config.read(config.context,layer,section,key,value,sizeof(value)) <= 0) continue;
        const auto parsed = ParseOption(value);
        if (parsed == Option::reset) return -1;
        if (parsed != Option::absent) return int(parsed);
    }
    return -1;
}

bool ChanceValue(const YR_SidebarConfigV2& config, uint32_t layer, const char* section,
    const char* key, uint32_t& bits)
{
    char value[128]{};
    const int length = config.read(config.context,layer,section,key,value,sizeof(value));
    if (length <= 0 || length >= int(sizeof(value))) return false;
    char* end = nullptr;
    errno = 0;
    const double parsed = strtod(value,&end);
    if (end == value || errno == ERANGE) return false;
    float chance = float(parsed);
    if (strchr(value,'%')) chance *= 0.01f;
    if (!(chance > 0.0f)) {
        bits = 0;
        return true;
    }
    if (chance >= 1.0f) {
        bits = 0x3f800000u;
        return true;
    }
    memcpy(&bits,&chance,sizeof(bits));
    return true;
}

uint32_t ChanceSetting(const YR_SidebarConfigV2& config, const char* section)
{
    uint32_t bits = 0;
    if (ChanceValue(config,YR_INI_MAP,section,"CrateGoodie.RerollChance",bits)) return bits;
    return ChanceValue(config,YR_INI_RULES,section,"CrateGoodie.RerollChance",bits) ? bits : 0;
}

bool PowerPlantDamageValue(const YR_SidebarConfigV2& config, uint32_t layer, const char* section,
    uint32_t& bits)
{
    char value[128]{};
    const int length = config.read(config.context,layer,section,"PowerPlant.DamageFactor",value,sizeof(value));
    if (length <= 0 || length >= int(sizeof(value))) return false;
    errno = 0;
    char* end = nullptr;
    const double parsed = strtod(value,&end);
    if (end == value || errno == ERANGE) return false;
    float factor = float(parsed);
    if (strchr(value,'%')) factor *= 0.01f;
    if (!std::isfinite(factor)) return false;
    if (factor == 0.0f) factor = 0.0f;
    if (factor == 1.0f) {
        bits = 0x3f800000u;
        return true;
    }
    memcpy(&bits,&factor,sizeof(bits));
    return true;
}

bool PowerPlantDamageSetting(const YR_SidebarConfigV2& config, const char* section, uint32_t& bits)
{
    return PowerPlantDamageValue(config,YR_INI_MAP,section,bits) ||
        PowerPlantDamageValue(config,YR_INI_RULES,section,bits);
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
    if (const int approach = ApproachSetting(*config,id); approach >= 0)
        result |= PH_APPROACH_STOP_IN_RANGE_SET | (approach ? PH_APPROACH_STOP_IN_RANGE : 0);
    if (Enabled(*config,id,"IgnoreForBaseCenter")) result |= PH_IGNORE_FOR_BASE_CENTER;
    if (kind == YR_TECHNO_AIRCRAFT) {
        const int loaner = Setting(*config,id,"IsALoaner");
        if (loaner >= 0) result |= PH_AIRCRAFT_IS_A_LOANER_SET | (loaner ? PH_AIRCRAFT_IS_A_LOANER : 0);
    }
    int ownPosition = Setting(*config,id,"AutoFire");
    const int ownPositionOverride = Setting(*config,id,"AutoTargetOwnPosition");
    if (ownPositionOverride >= 0) ownPosition = ownPositionOverride;
    if (ownPosition == 1) {
        result |= PH_AUTO_TARGET_OWN_POSITION;
        int self = Setting(*config,id,"AutoFire.TargetSelf");
        const int selfOverride = Setting(*config,id,"AutoTargetOwnPosition.Self");
        if (selfOverride >= 0) self = selfOverride;
        if (self == 1) result |= PH_AUTO_TARGET_OWN_POSITION_SELF;
    }
    if (Setting(*config,id,"RateDown.Reset") == 1) result |= PH_RATE_DOWN_RESET;
    if (kind == YR_TECHNO_BUILDING) {
        if (Enabled(*config,id,"FactoryPlant.Powered")) result |= PH_FACTORY_PLANT_POWERED;
        if (Enabled(*config,id,"OrePurifier.Powered")) result |= PH_ORE_PURIFIER_POWERED;
        if (Setting(*config,id,"Cloning.Powered") == 0) result |= PH_CLONING_POWERED_OFF;
        uint32_t factorBits = 0;
        if (PowerPlantDamageSetting(*config,id,factorBits) && factorBits != 0x3f800000u)
            result |= PH_POWER_PLANT_DAMAGE_FACTOR;
    }
    return result;
}

uint32_t __cdecl ConfigureGlobal(const YR_SidebarConfigV2* config)
{
    if (!config || !config->read) return 0;
    uint32_t result = 0;
    if (Enabled(*config,"General","AllowDeployControlledMCV")) result |= PH_ALLOW_DEPLOY_CONTROLLED_MCV;
    if (Enabled(*config,"General","AttackMove.IgnoreWeaponCheck")) result |= PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK;
    if (ApproachSetting(*config,"General") == 1) result |= PH_APPROACH_STOP_IN_RANGE;
    int berzerk = BerzerkValue(*config,YR_INI_MAP);
    if (berzerk < 0) berzerk = BerzerkValue(*config,YR_INI_RULES);
    if (berzerk >= 0 && berzerk != 15)
        result |= PH_BERZERK_TARGETING | (uint32_t(berzerk) << PH_BERZERK_TARGETING_SHIFT);
    if (Enabled(*config,"CrateRules","CrateOnlyOnLand")) result |= PH_CRATE_ONLY_ON_LAND;
    if (Setting(*config,"CrateRules","HealBaseNoScatter") != 0) result |= PH_HEAL_BASE_NO_SCATTER;
    if (Enabled(*config,"General","BuildingWaypoints")) result |= PH_BUILDING_WAYPOINTS;
    if (Enabled(*config,"General","DisableOveroptimizationInTargeting")) result |= PH_DISABLE_OVEROPTIMIZATION;
    return result;
}

uint32_t __cdecl ConfigureWarhead(const YR_SidebarConfigV2* config, const char* id)
{
    if (!config || !config->read || !id || !*id) return 0;
    uint32_t result = Setting(*config,id,"CanKill") == 0 ? PH_NO_KILL : 0;
    if (InheritedBoolean(*config,id,"AllowDamageOnSelf","AllowDamageOnSelf",false))
        result |= PH_ALLOW_DAMAGE_ON_SELF;
    return result;
}

uint32_t __cdecl ConfigureCrates(const YR_SidebarConfigV2* config, PhobosCrateOptionsV1* options)
{
    if (!config || !config->read || !options) return 0;
    options->unitCrateVehicleCap = IntegerSetting(*config,"CrateRules","UnitCrateVehicleCap",50);
    options->freeMcvCreditsThreshold = IntegerSetting(*config,"CrateRules","FreeMCV.CreditsThreshold",1500);
    return PH_CRATE_OPTIONS | (Setting(*config,"CrateRules","FreeMCV") != 0 ? PH_FREE_MCV : 0);
}

uint32_t __cdecl ConfigureWeapon(const YR_SidebarConfigV2* config, const char* id)
{
    if (!config || !config->read || !id || !*id) return 0;
    uint32_t result = Setting(*config,id,"Burst.NoDelay") == 1 ? PH_BURST_NO_DELAY : 0;
    if (!InheritedBoolean(*config,id,"KickOutPassengers","AircraftWeapon.KickOutPassengers",true))
        result |= PH_NO_KICK_OUT_PASSENGERS;
    return result;
}

uint32_t __cdecl ConfigureTimers(const YR_SidebarConfigV2* config, int32_t kind, const char* id)
{
    if (!config || !config->read) return 0;
    if (kind < 0) {
        uint32_t result = 0;
        if (Enabled(*config,"General","NoRearm.UnderEMP")) result |= PH_NO_REARM_UNDER_EMP;
        if (Enabled(*config,"General","NoRearm.Temporal")) result |= PH_NO_REARM_TEMPORAL;
        if (Enabled(*config,"General","NoReload.UnderEMP")) result |= PH_NO_RELOAD_UNDER_EMP;
        if (Enabled(*config,"General","NoReload.Temporal")) result |= PH_NO_RELOAD_TEMPORAL;
        return result;
    }
    if (!id || !*id || kind > YR_TECHNO_BUILDING) return 0;
    uint32_t result = 0;
    const auto add = [&](const char* key, unsigned set, unsigned value) {
        const int setting = TimerSetting(*config,id,key);
        if (setting >= 0) result |= set | (setting ? value : 0);
    };
    add("NoRearm.UnderEMP",PH_NO_REARM_UNDER_EMP_SET,PH_NO_REARM_UNDER_EMP);
    add("NoRearm.Temporal",PH_NO_REARM_TEMPORAL_SET,PH_NO_REARM_TEMPORAL);
    add("NoReload.UnderEMP",PH_NO_RELOAD_UNDER_EMP_SET,PH_NO_RELOAD_UNDER_EMP);
    add("NoReload.Temporal",PH_NO_RELOAD_TEMPORAL_SET,PH_NO_RELOAD_TEMPORAL);
    return result;
}

uint32_t __cdecl ConfigureCrateReroll(const YR_SidebarConfigV2* config, const char* id,
    PhobosCrateRerollV1* chance)
{
    if (!config || !config->read || !id || !*id || !chance) return 0;
    chance->chanceBits = ChanceSetting(*config,id);
    return chance->chanceBits ? PH_CRATE_REROLL : 0;
}

uint32_t __cdecl ConfigureWallDamage(const YR_SidebarConfigV2* config, PhobosWallDamageV1* value)
{
    if (!config || !config->read || !value) return 0;
    value->adjacentWallDamage = IntegerSetting(*config,"CombatDamage","AdjacentWallDamage",200);
    return PH_ADJACENT_WALL_DAMAGE;
}
bool BuildingRepairedSound(const YR_SidebarConfigV2& config, const char* section,
    int32_t (__cdecl *findSound)(const char*), int32_t& sound)
{
    if (!findSound) return false;
    bool found = false;
    for (const auto layer : {YR_INI_RULES,YR_INI_MAP}) {
        char value[128]{};
        int length = config.read(config.context,layer,section,"BuildingRepairedSound",value,sizeof(value));
        if (length <= 0) continue;
        while (length && (value[length-1] == ' ' || value[length-1] == '\t' ||
            value[length-1] == '\r' || value[length-1] == '\n')) value[--length] = 0;
        const char* first = value;
        while (*first == ' ' || *first == '\t' || *first == '\r' || *first == '\n') ++first;
        if (!_stricmp(first,"none") || !_stricmp(first,"<none>")) {
            sound = -1;
            found = true;
            continue;
        }
        const int index = findSound(first);
        if (index >= 0) {
            sound = index;
            found = true;
        }
    }
    return found;
}
uint32_t __cdecl ConfigureEngineerRepair(const YR_SidebarConfigV2* config, int32_t kind, const char* id,
    int32_t (__cdecl *findSound)(const char*), PhobosEngineerRepairV1* value)
{
    if (!config || !config->read || !id || !*id || !value || kind < 0 || kind > YR_TECHNO_BUILDING) return 0;
    value->amount = 0;
    value->repairedSound = -2;
    value->flags = 0;
    uint32_t result = 0;
    if (kind == YR_TECHNO_INFANTRY || kind == YR_TECHNO_BUILDING) {
        const int amount = IntegerSetting(*config,id,"EngineerRepairAmount",0);
        if (amount != 0) {
            value->amount = amount;
            result |= PH_ENGINEER_REPAIR;
        }
    }
    if (kind == YR_TECHNO_BUILDING && BuildingRepairedSound(*config,id,findSound,value->repairedSound)) {
        value->flags = PH_REPAIRED_SOUND_SET;
        result |= PH_REPAIRED_SOUND_SET;
    }
    return result;
}
uint32_t __cdecl ConfigurePowerPlantDamage(const YR_SidebarConfigV2* config, const char* id,
    PhobosPowerPlantDamageV1* value)
{
    if (!config || !config->read || !id || !*id || !value) return 0;
    value->factorBits = 0x3f800000u;
    uint32_t bits = 0;
    if (!PowerPlantDamageSetting(*config,id,bits) || bits == 0x3f800000u) return 0;
    value->factorBits = bits;
    return PH_POWER_PLANT_DAMAGE_FACTOR;
}
}

extern "C" const PhobosTechnoPolicyV1* PhobosTechnoPolicyAPI()
{
    static const PhobosTypeRulesV1 policy{{
        sizeof(policy),1,Configure,ConfigureGlobal,ConfigureWarhead,ConfigureCrates,ConfigureWeapon,ConfigureTimers,
        ConfigureCrateReroll,ConfigureWallDamage,ConfigureEngineerRepair,
        PH_TECHNO_CAP_ENGINEER_REPAIR | PH_TECHNO_CAP_NO_KICK_OUT_PASSENGERS |
            PH_TECHNO_CAP_ALLOW_DAMAGE_ON_SELF | PH_TECHNO_CAP_IGNORE_FOR_BASE_CENTER |
            PH_TECHNO_CAP_TARGETING_OPTIONS | PH_TECHNO_CAP_COMBAT_TARGETING |
            PH_TECHNO_CAP_FACILITY_POWER | PH_TECHNO_CAP_CLONING_POWER |
            PH_TECHNO_CAP_POWER_PLANT_DAMAGE,
        ConfigurePowerPlantDamage},
        PhobosRules::combat_rules,
        PhobosRules::life_rules,
        PhobosRules::movement_rules,
        PhobosRules::transport_rules,
        PhobosRules::mount_rules,
        PhobosRules::spawn_rules,
        PhobosRules::facility_rules,
        PhobosRules::factory_rules,
        PhobosRules::fire_rules,
        PhobosRules::damage_rules,
        PhobosRules::impact_rules,
        PhobosRules::attachment_rules,
        PhobosRules::visibility_rules,
        PhobosRules::relation_rules};
    return &policy.base;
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
