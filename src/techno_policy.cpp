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
#include <cfloat>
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

namespace {
#include "p02_land.inc"
// Typed reads are rules+map views valid only during binding. Resolve global
// defaults before individual overrides, including explicit false values.
// Mix WarheadType/Hooks.cpp uses the live attacker, then the firing
// house. The host owns the eligibility check and the research bitset.
int32_t __cdecl Research(const YR_BindSourceV1* src,const char* warhead,int32_t* mode) noexcept
{
    if (!src || !src->number || !warhead || !*warhead || !mode) return 0;
    const int value=src->number(src->context,YR_RULE_VALUE,warhead,"ReverseEngineer",YR_BOOLEAN,0);
    if (value!=0 && value!=1) return 0;
    *mode=value ? PH_RESEARCH_ATTACKER_OR_HOUSE : PH_RESEARCH_NONE;
    return 1;
}
int32_t __cdecl TypePlan(const YR_BindSourceV1* src,const char* id,int32_t kind,
    uint32_t facts,PH_TypePlanV1* out) noexcept
{
    if (!src || !src->number || !id || !*id || !out || out->struct_size<sizeof(*out) ||
        (kind!=YR_TECHNO_INFANTRY && kind!=YR_TECHNO_UNIT &&
         kind!=YR_TECHNO_AIRCRAFT && kind!=YR_TECHNO_BUILDING)) return 0;
    auto flag=[&](const char* section,const char* key,int fallback) {
        return src->number(src->context,YR_RULE_VALUE,section,key,YR_BOOLEAN,fallback);
    };
    auto inherited=[&](const char* section,const char* key,int fallback) {
        return flag(id,key,flag(section,key,fallback));
    };
    auto number=[&](const char* key,int fallback) {
        return src->number(src->context,YR_RULE_VALUE,id,key,YR_INTEGER,fallback);
    };
    PH_TypePlanV1 p{sizeof(p)};
    if (out->struct_size>=sizeof(PH_DeployArtPlanV1)) {
        auto& art=*reinterpret_cast<PH_DeployArtPlanV1*>(out);
        art.deploy_art_present=0;
        art.deploying_anims[0]=0;
        if (kind==YR_TECHNO_UNIT && (facts&PH_FACT_SIMPLE)) {
            art.keep_visible=flag(id,"DeployingAnim.KeepUnitVisible",0);
            art.reverse_undeploy=flag(id,"DeployingAnim.ReverseForUndeploy",1);
            art.use_unit_drawer=flag(id,"DeployingAnim.UseUnitDrawer",1);
            if (unsigned(art.keep_visible|art.reverse_undeploy|art.use_unit_drawer)<=1) {
                art.deploy_art_present=1;
                if (src->text) src->text(src->context,YR_RULE_VALUE,id,"DeployingAnims",
                    art.deploying_anims,sizeof(art.deploying_anims));
            }
        }
    }
    if (facts&PH_FACT_GATTLING) {
        const int below=number("RateDown.Cover.AmmoBelow",-2);
        const int rate=number("RateDown.Cover.Value",0);
        // The ABI offers one opaque key and no per-ruleset destructor. Pack
        // exact pairs only. Wider INI values stay on the host's full-int path.
        if (below>=INT16_MIN && below<=INT16_MAX && rate>=INT16_MIN && rate<=INT16_MAX) {
            p.decay_key=int32_t((uint32_t(uint16_t(below))<<16)|uint16_t(rate));
            p.delay=number("RateDown.Delay",0);
            p.present|=PH_PLAN_DECAY;
        }
    }
    p.sync_owner=inherited("General","Passengers.SyncOwner",0);
    p.revert_owner=inherited("General","Passengers.SyncOwner.RevertOnExit",1);
    if (unsigned(p.sync_owner|p.revert_owner)<=1) p.present|=PH_PLAN_OWNER;
    p.shared=flag(id,"Ammo.Shared",0);
    if (unsigned(p.shared)<=1) {
        p.group=p.shared ? number("Ammo.Shared.Group",-1) : -1;
        p.present|=PH_PLAN_SHARE;
    }
    if (kind==YR_TECHNO_INFANTRY) {
        p.auto_deploy=inherited("General","InfantryAutoDeploy",0);
        if (unsigned(p.auto_deploy)<=1) p.present|=PH_PLAN_AUTO;
        if (src->real) {
            const bool crawl=(facts&PH_FACT_CRAWLS)!=0;
            const double base=src->real(src->context,"General",
                crawl ? "ProneSpeed.Crawls" : "ProneSpeed.NoCrawls",crawl ? 0.67 : 1.5);
            p.prone=src->real(src->context,id,"ProneSpeed",base);
            if (std::isfinite(p.prone) && p.prone>=0) p.present|=PH_PLAN_PRONE;
        }
    }
    if (kind==YR_TECHNO_UNIT || kind==YR_TECHNO_BUILDING) {
        p.keep_iron=inherited("CombatDamage","IronCurtain.KeptOnDeploy",1);
        p.keep_force=inherited("CombatDamage","ForceShield.KeptOnDeploy",0);
        if (unsigned(p.keep_iron|p.keep_force)<=1) p.present|=PH_PLAN_PROTECTION;
    }
    if (kind==YR_TECHNO_UNIT) {
        if (src->real) {
            p.keep_target=flag(id,"KeepTargetOnMove",0);
            p.weapon=number("KeepTargetOnMove.Weapon",-1);
            p.no_pursuit=flag(id,"KeepTargetOnMove.NoMorePursuit",1);
            const double cells=src->real(src->context,id,"KeepTargetOnMove.ExtraDistance",0.);
            // Only the host knows the slot count and actual weapon availability.
            if (unsigned(p.keep_target|p.no_pursuit)<=1 && p.weapon>=-1 &&
                    cells>=-65536. && cells<=65536.) {
                p.distance=int32_t(std::nearbyint(cells*256.));
                p.present|=PH_PLAN_TARGET;
            }
        }
        if (src->real) {
            const double base=src->real(src->context,"General","HarvesterDumpAmount",0.);
            const double cap=src->real(src->context,id,"HarvesterDumpAmount",base);
            if (std::isfinite(cap) && cap<=FLT_MAX) {
                p.dump_limit=cap>0 ? float(cap) : 0.f;
                p.present|=PH_PLAN_DUMP;
            }
        }
        if ((facts&PH_FACT_SIMPLE) && BindDeploymentLand(*src,id,p)) {
            p.check_path=flag(id,"IsSimpleDeployer.ConsiderPathfinding",0);
            p.block_buildings=flag(id,"IsSimpleDeployer.DisallowOnBuildings",0);
            if (unsigned(p.check_path|p.block_buildings)<=1) p.present|=PH_PLAN_LAND;
        }
        p.empty_hold=flag(id,"Deploy.NoTiberium",0);
        if (unsigned(p.empty_hold)<=1) p.present|=PH_PLAN_ORE;
        p.auto_min=number("Ammo.AutoDeployMinimumAmount",-1);
        p.auto_max=number("Ammo.AutoDeployMaximumAmount",-1);
        p.unlock_min=number("Ammo.DeployUnlockMinimumAmount",-1);
        p.unlock_max=number("Ammo.DeployUnlockMaximumAmount",-1);
        p.delta=number("Ammo.AddOnDeploy",0);
        if (p.auto_min>=-1 && p.auto_max>=-1 && p.unlock_min>=-1 && p.unlock_max>=-1)
            p.present|=PH_PLAN_AMMO;
    }
    if (kind==YR_TECHNO_AIRCRAFT) {
        const auto delay=[&](const char* key) {
            return number(key,src->number(src->context,YR_RULE_VALUE,"General",key,YR_INTEGER,5));
        };
        p.drop=delay("ParadropDelay");
        p.drop_end=delay("ParadropEndDelay");
        if (p.drop_end<0) p.drop_end=-1;
        if (p.drop>=0) p.present|=PH_PLAN_DROP;
    }
    if (src->real && (kind==YR_TECHNO_AIRCRAFT || kind==YR_TECHNO_UNIT)) {
        const double multiplier=src->real(src->context,id,"CrashSpin.Multiplier",1.);
        if (std::isfinite(multiplier) && std::abs(multiplier)<=3.4028234663852886e38) {
            p.spin=float(multiplier);
            p.present|=PH_PLAN_SPIN;
        }
    }
    if (!p.present) return 0;
    *out=p;
    return 1;
}

int32_t __cdecl DecayRate(int32_t key,int32_t ammo,int32_t,int32_t* rate) noexcept
{
    // Mix Techno/Hooks.Misc.cpp uses <= in both decay paths.
    if (!rate || ammo>int16_t(uint32_t(key)>>16)) return 0;
    *rate=int16_t(key);
    return 1;
}

int32_t __cdecl ShareAmmo(int32_t carrier,int32_t rider) noexcept
{
    // Mix Techno/Body.Update.cpp: only the carrier may act as a wildcard.
    return carrier<0 || carrier==rider;
}

int32_t __cdecl StopPlanning(const YR_BindSourceV1* src,int32_t* out) noexcept
{
    if (!src || !src->number || !out) return 0;
    const auto stop=src->number(src->context,YR_RULE_VALUE,"General","StopPlanningOnEnter",YR_BOOLEAN,1);
    if (unsigned(stop)>1) return 0;
    *out=stop;
    return 1;
}
}

const YR_BuildingPolicyV1* BuildingPolicyAPI();
extern "C" const PhobosTechnoPolicyV1* PhobosTechnoPolicyAPI()
{
    static const PH_TypePlanRulesV1 policy{{{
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
        PhobosRules::relation_rules,BuildingPolicyAPI()},
        TypePlan,ShareAmmo,DecayRate,Research,nullptr,StopPlanning,
        [](const PH_LayerInputV1* in,int32_t* out)->int32_t {
            if (!in || in->struct_size<sizeof(*in) || !in->read || !out) return 0;
            if (in->operation==PH_LAYER_UPDATES) {
                if (unsigned(in->previous)>7) return 0;
                const auto read=[&](const char* key,int bit) {
                    return in->read(in->context,"General",key,(in->previous>>bit)&1,1);
                };
                const int occupier=read("UpdateInLimbo.Occupier",0);
                const int passenger=read("UpdateInLimbo.NormalPassenger",1);
                const int parasite=read("UpdateInLimbo.Parasite",2);
                if (unsigned(occupier|passenger|parasite)>1) return 0;
                *out=occupier|(passenger<<1)|(parasite<<2);
                return 1;
            }
            if (in->operation==PH_LAYER_SIGHT) {
                // Mix Rules/Body.cpp:102,651. Carry the signed INI setting
                // across layers. The host applies positive deltas once to
                // positive base sight, with its native map limit.
                *out=in->read(in->context,"General","ExtraSight",in->previous,0);
                return 1;
            }
            if (in->operation==PH_LAYER_ROTATION) {
                if (!in->section || !*in->section || unsigned(in->previous)>3) return 0;
                // Boolean readers normalize every nonzero fallback to true.
                // Opposite defaults distinguish explicit false from absence.
                const auto read=[&](int fallback) {
                    return in->read(in->context,in->section,"JumpjetRotateOnCrash",fallback,1);
                };
                const int lo=read(0),hi=read(1);
                if (unsigned(lo)>1 || unsigned(hi)>1 || lo>hi) return 0;
                if (lo==hi) *out=2|lo;
                else if (in->previous&2) *out=in->previous;
                else {
                    const int global=in->read(in->context,"JumpjetControls","RotateOnCrash",in->previous,1);
                    if (unsigned(global)>1) return 0;
                    *out=global;
                }
                return 1;
            }
            if (in->operation!=PH_LAYER_TRAFFIC || unsigned(in->previous)>1) return 0;
            const auto value=in->read(in->context,"General","ExtendedScatterAction",in->previous,1);
            if (unsigned(value)>1) return 0;
            *out=value;
            return 1;
        }};
    return &policy.base.base;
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
        !_stricmp(key,allowedExtra) || !_stricmp(key,deniedExtra) ||
        !_stricmp(key,"FactoryPlant.AllowTypes") || !_stricmp(key,"FactoryPlant.DisallowTypes"));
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
