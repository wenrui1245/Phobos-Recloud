// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_expansion.h"
#include "ai_team_policy.h"
#include "ai_gates.h"
#include "ai_routes.h"
#include "phase3_services.h"
#include "yrpp_b2_plans.h"
#include "phase3_rule_text.h"
#include <cstddef>
#include <cstring>

namespace {
using namespace PhobosRules::Text;

// The host only lends the INIs for rule binding. Reject ambiguous truncation
// rather than treating a numeric prefix as a complete value. Whitespace,
// booleans, numbers and bounded lists are parsed once in the loading phase.
class ReadRule {
    const YR_RuleSourceV1& source;
    char text[1024];
    bool valid = true;
    std::string_view read(uint32_t layer, const char* section, const char* key) {
        if (!section || !*section) return {};
        auto& cfg = *source.config;
        const auto n = cfg.read(cfg.context, layer, section, key, text, sizeof(text));
        if (n < 0 || n >= int32_t(sizeof(text)-1) || (n > 0 && text[n] != 0)) {
            valid = false;
            return {};
        }
        if (!n) return {};
        return {text, static_cast<size_t>(n)};
    }
    std::string_view merged(const char* section, const char* key, uint32_t base = YR_INI_RULES) {
        if (!section || !*section) return {};
        const auto present = source.has(source.config->context, YR_INI_MAP, section, key);
        if (present < 0) { valid = false; return {}; }
        return read(present ? YR_INI_MAP : base, section, key);
    }
public:
    explicit ReadRule(const YR_RuleSourceV1& s) : source(s) {}
    bool good() const { return valid; }
    std::string_view rules(const char* key) { return merged(source.section, key); }
    std::string_view art(const char* key) {
        return read(YR_INI_ART, source.art_section ? source.art_section : source.section, key);
    }
    std::string_view general(const char* key) { return merged("General", key); }
    std::string_view combat(const char* key) { return merged("CombatDamage", key); }
    std::string_view ai(const char* key) { return merged("AI", key); }
    std::string_view visual(const char* key) { return merged("AudioVisual", key); }
    std::string_view weather(const char* key) { return merged("Phobos.Weather", key, YR_INI_PLAYER); }
    std::string_view player(const char* key) { return read(YR_INI_PLAYER, "Phobos", key); }
};

bool Clamped(std::string_view text, int32_t& out, int32_t low, int32_t high) {
    int32_t n{};
    if (!ParseInt(text,n)) return false;
    out = n < low ? low : n > high ? high : n;
    return true;
}

template<class T>
bool Ready(const YR_RuleSourceV1* s, T* out, uint32_t capacity) {
    return s && s->struct_size >= sizeof(*s) && s->config && s->config->read &&
        s->has && out && capacity >= sizeof(T);
}

int32_t __cdecl Trajectory(const YR_RuleSourceV1* source, YR_TrajectoryDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_TrajectoryDataV1 value{};
    if (ParseName(ini.rules("Trajectory"), value.kind))
        value.present |= YR_TRAJECTORY_KIND;
    if (ParseReal(ini.rules("Gravity"), value.gravity))
        value.present |= YR_TRAJECTORY_GRAVITY;
    if (ParseBool(ini.rules("Arcing.AllowElevationInaccuracy"), value.elevation_inaccuracy))
        value.present |= YR_TRAJECTORY_ELEVATION_INACCURACY;
    if (ParseBool(ini.rules("Shrapnel.AffectsGround"), value.affect_ground))
        value.present |= YR_TRAJECTORY_AFFECT_GROUND;
    if (ParseBool(ini.rules("Trajectory.Straight.PassThrough"), value.pass_through))
        value.present |= YR_TRAJECTORY_PASS_THROUGH;
    if (ParseReal(ini.rules("Trajectory.Bombard.Height"), value.bombard_height))
        value.present |= YR_TRAJECTORY_BOMBARD_HEIGHT;
    if (ParseBool(ini.rules("Trajectory.Missile.IgnoreWaterSurface"), value.ignore_water))
        value.present |= YR_TRAJECTORY_IGNORE_WATER;
    if (ParseList(ini.rules("Trajectory.Engrave.SourceCoord"), value.source_coord))
        value.present |= YR_TRAJECTORY_SOURCE_COORD;
    if (ParseName(ini.rules("Trajectory.Parabola.OpenFireMode"), value.fire_mode))
        value.present |= YR_TRAJECTORY_FIRE_MODE;
    if (ParseName(ini.rules("Trajectory.Tracing.TraceMode"), value.trace_mode))
        value.present |= YR_TRAJECTORY_TRACE_MODE;
    if (ParseBool(ini.rules("SubjectToLand"), value.subject_to_land))
        value.present |= YR_TRAJECTORY_SUBJECT_TO_LAND;
    if (ParseBool(ini.rules("BallisticScatter.IncreaseByRange"), value.scale_scatter))
        value.present |= YR_TRAJECTORY_SCALE_SCATTER;
    if (ParseReal(ini.rules("BallisticScatter.Min"), value.scatter_min))
        value.present |= YR_TRAJECTORY_SCATTER_MIN;
    if (ParseReal(ini.rules("BallisticScatter.Max"), value.scatter_max))
        value.present |= YR_TRAJECTORY_SCATTER_MAX;
    if (ParseReal(ini.rules("ClusterScatter.Min"), value.cluster_min))
        value.present |= YR_TRAJECTORY_CLUSTER_MIN;
    if (ParseReal(ini.rules("ClusterScatter.Max"), value.cluster_max))
        value.present |= YR_TRAJECTORY_CLUSTER_MAX;
    if (ParseInt(ini.art("ZAdjust"), value.z_adjust))
        value.present |= YR_TRAJECTORY_Z_ADJUST;
    if (!value.present) return 0;
    *out = value;
    return 1;
}

int32_t __cdecl ProjectilePayload(const YR_RuleSourceV1* source, YR_ProjectilePayloadDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_ProjectilePayloadDataV1 value{};
    decltype(value.pass_detonate) aaOnly{};
    if (ParseBool(ini.rules("AAOnly"),aaOnly) && aaOnly)
        value.present |= YR_PAYLOAD_AA_ONLY;
    if (ParseInt(ini.rules("LifeDuration"), value.lifetime))
        value.present |= YR_PAYLOAD_LIFETIME;
    if (ParseBool(ini.rules("PassDetonate"), value.pass_detonate))
        value.present |= YR_PAYLOAD_PASS_DETONATE;
    if (ParseName(ini.rules("PassDetonateWarhead"), value.warhead))
        value.present |= YR_PAYLOAD_WARHEAD;
    if (ParseInt(ini.rules("PassDetonateDamage"), value.damage))
        value.present |= YR_PAYLOAD_DAMAGE;
    if (ParseInt(ini.rules("PassDetonateDelay"), value.interval))
        value.present |= YR_PAYLOAD_INTERVAL;
    if (ParseInt(ini.rules("PassDetonateInitialDelay"), value.initial_delay))
        value.present |= YR_PAYLOAD_INITIAL_DELAY;
    if (ParseBool(ini.rules("PassDetonateLocal"), value.local))
        value.present |= YR_PAYLOAD_LOCAL;
    if (ParseBool(ini.rules("UseDisperseCoord"), value.disperse_coord))
        value.present |= YR_PAYLOAD_DISPERSE_COORD;
    if (ParseList(ini.rules("DisperseWeapons"), value.weapons))
        value.present |= YR_PAYLOAD_WEAPONS;
    if (ParseList(ini.rules("DisperseBursts"), value.bursts))
        value.present |= YR_PAYLOAD_BURSTS;
    if (ParseList(ini.rules("DisperseDelays"), value.delays))
        value.present |= YR_PAYLOAD_DELAYS;
    if (ParseInt(ini.rules("RetargetInterval"), value.retarget_interval))
        value.present |= YR_PAYLOAD_RETARGET_INTERVAL;
    if (ParseReal(ini.rules("RetargetRadius"), value.retarget_radius))
        value.present |= YR_PAYLOAD_RETARGET_RADIUS;
    if (ParseList(ini.rules("RetargetHouses"), value.retarget_houses))
        value.present |= YR_PAYLOAD_RETARGET_HOUSES;
    if (capacity >= sizeof(YR_ProjectileTravelV1)) {
        YR_ProjectileTravelV1 ext{};
        ext.capacity=-1;
        (void)ParseInt(ini.rules("CreateCapacity"),ext.capacity);
        (void)ParseInt(ini.rules("ProximityImpact"),ext.impacts);
        if (ext.capacity>=0 || ext.impacts) {
            ext.base=value;
            ext.travel_bytes=sizeof(ext);
            ext.damage=INT32_MIN;
            ext.sphere=ext.vehicles=ext.buildings=1;
            ext.attenuation=ext.edge=1.;
            double cells=.7;
            (void)ParseReal(ini.rules("ProximityRadius"),cells);
            ext.radius=cells>0. && cells<=2048. ? int32_t(cells*256.) : 0;
            (void)ParseName(ini.rules("ProximityWarhead"),ext.warhead);
            (void)ParseInt(ini.rules("ProximityDamage"),ext.damage);
            (void)ParseBool(ini.rules("ProximityDirect"),ext.direct);
            (void)ParseBool(ini.rules("ProximityMedial"),ext.medial);
            (void)ParseBool(ini.rules("ProximityAllies"),ext.allies);
            (void)ParseBool(ini.rules("ProximityFlight"),ext.flight);
            (void)ParseBool(ini.rules("ProximitySphere"),ext.sphere);
            (void)ParseBool(ini.rules("PassThroughVehicles"),ext.vehicles);
            (void)ParseBool(ini.rules("PassThroughBuilding"),ext.buildings);
            (void)ParseReal(ini.rules("DamageCountAttenuation"),ext.attenuation);
            (void)ParseReal(ini.rules("DamageEdgeAttenuation"),ext.edge);
            *reinterpret_cast<YR_ProjectileTravelV1*>(out)=ext;
            return 1;
        }
    }
    if (!value.present) return 0;
    *out = value;
    return 1;
}

int32_t __cdecl SuperDelivery(const YR_RuleSourceV1* source, YR_SuperDeliveryDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_SuperDeliveryDataV1 value{};
    if (ParseBool(ini.rules("UseWeeds"), value.use_weeds))
        value.present |= YR_DELIVERY_USE_WEEDS;
    if (ParseInt(ini.rules("UseWeeds.Amount"), value.amount))
        value.present |= YR_DELIVERY_AMOUNT;
    if (ParseBool(ini.rules("UseWeeds.StorageTimer"), value.storage_timer))
        value.present |= YR_DELIVERY_STORAGE_TIMER;
    if (ParseReal(ini.rules("UseWeeds.ReadinessAnimationPercentage"), value.readiness))
        value.present |= YR_DELIVERY_READINESS;
    if (ParseList(ini.rules("LimboDelivery.Types"), value.types))
        value.present |= YR_DELIVERY_TYPES;
    if (ParseList(ini.rules("LimboDelivery.IDs"), value.ids))
        value.present |= YR_DELIVERY_IDS;
    if (ParseList(ini.rules("SW.Next"), value.next))
        value.present |= YR_DELIVERY_NEXT;
    if (ParseBool(ini.rules("SW.Next.RealLaunch"), value.real_launch))
        value.present |= YR_DELIVERY_REAL_LAUNCH;
    if (ParseBool(ini.rules("SW.Next.IgnoreInhibitors"), value.ignore_inhibitors))
        value.present |= YR_DELIVERY_IGNORE_INHIBITORS;
    if (ParseBool(ini.rules("SW.Next.IgnoreDesignators"), value.ignore_designators))
        value.present |= YR_DELIVERY_IGNORE_DESIGNATORS;
    if (ParseReal(ini.rules("SW.RangeMinimum"), value.min_range))
        value.present |= YR_DELIVERY_MIN_RANGE;
    if (ParseReal(ini.rules("SW.RangeMaximum"), value.max_range))
        value.present |= YR_DELIVERY_MAX_RANGE;
    if (ParseList(ini.rules("SW.Designators"), value.designators))
        value.present |= YR_DELIVERY_DESIGNATORS;
    if (ParseList(ini.rules("SW.Inhibitors"), value.inhibitors))
        value.present |= YR_DELIVERY_INHIBITORS;
    // A failed lookup can otherwise change a strike into a charged launch.
    if (!ini.good() || !value.present) return 0;
    *out = value;
    return 1;
}

template<class Parse>
bool KillTokens(std::string_view text, Parse parse) {
    text=trim(text);
    if (text.empty()) return true;
    // Rule-load only, bounded by ReadRule's input buffer; no simulation scans.
    for (;;) {
        const auto comma=text.find(',');
        if (!parse(trim(text.substr(0,comma)))) return false;
        if (comma==std::string_view::npos) return true;
        text.remove_prefix(comma+1);
    }
}

bool KillHouses(std::string_view text,uint32_t& out) {
    if (trim(text).empty()) return false;
    uint32_t mask=0;
    const bool ok=KillTokens(text,[&](std::string_view token) {
        static constexpr const char* names[]={"owner","self","allies","ally","enemies","enemy",
            "neutral","team","others","all","none"};
        static constexpr uint32_t bits[]={1,1,2,2,4,4,8,3,6,15,0};
        for (size_t i=0;i<sizeof(bits)/sizeof(bits[0]);++i)
            if (detail::EqualIgnoreCase(token,names[i])) { mask|=bits[i]; return true; }
        return false;
    });
    if (ok) out=mask;
    return ok;
}

int32_t __cdecl LimboKill(const YR_RuleSourceV1* source,YR_LimboKillDataV1* out,uint32_t capacity) {
    if (!Ready(source,out,capacity)) return 0;
    ReadRule ini(*source);
    YR_LimboKillDataV1 value{};
    int32_t ids[YR_LIMBO_KILL_MAX_GROUPS]{}, counts[YR_LIMBO_KILL_MAX_GROUPS]{};
    uint32_t idCount=0, countCount=0;
    auto numbers=[](std::string_view text,int32_t* list,uint32_t& size) {
        return KillTokens(text,[&](std::string_view token) {
            if (size==YR_LIMBO_KILL_MAX_GROUPS || !ParseInt(token,list[size])) return false;
            ++size;
            return true;
        });
    };
    if (!numbers(ini.rules("LimboKill.IDs"),ids,idCount) || !idCount) return 0;
    if (!numbers(ini.rules("LimboKill.Counts"),counts,countCount)) return 0;
    value.affects_house=1;
    KillHouses(ini.rules("LimboKill.Affected"),value.affects_house);
    KillHouses(ini.rules("LimboKill.AffectsHouse"),value.affects_house);
    if (!ini.good()) return 0;
    // Binding only: retain the first positional count, including zero.
    // The bounded set avoids allocations; runtime work is unique groups only.
    for (uint32_t i=0;i<idCount;++i) {
        bool duplicate=false;
        for (uint32_t j=0;j<value.count;++j) if (value.groups[j]==ids[i]) { duplicate=true; break; }
        if (duplicate) continue;
        value.groups[value.count]=ids[i];
        const int32_t amount=i<countCount ? counts[i] : INT32_MAX;
        value.amounts[value.count]=amount<0 ? INT32_MAX : amount;
        ++value.count;
    }
    value.present=1;
    *out=value;
    return 1;
}

int32_t __cdecl ScenarioRules(const YR_RuleSourceV1* source, YR_ScenarioRulesDataV1* out, uint32_t capacity) {
    constexpr uint32_t prefix=offsetof(YR_ScenarioRulesDataV1,shrapnel_ground)+sizeof(int32_t);
    static_assert(prefix==128 && offsetof(YR_ScenarioRulesDataV1,keep_buildings)==4);
    if (!source || source->struct_size<sizeof(*source) || !source->config ||
        !source->config->read || !source->has || !out || capacity<prefix) return 0;
    ReadRule ini(*source);
    YR_ScenarioRulesDataV1 value{};
    if (ParseBool(ini.general("KeepAlive.Buildings"), value.keep_buildings))
        value.present |= YR_SCENARIO_KEEP_BUILDINGS;
    if (ParseBool(ini.general("AIFireSale"), value.fire_sale))
        value.present |= YR_SCENARIO_FIRE_SALE;
    if (ParseBool(ini.general("AnimCraterDestroyTiberium"), value.destroy_ore))
        value.present |= YR_SCENARIO_DESTROY_ORE;
    if (ParseBool(ini.general("AmbientDamage.IgnoreTarget"), value.ignore_target))
        value.present |= YR_SCENARIO_IGNORE_TARGET;
    if (ParseBool(ini.general("InvisoLatencyFix"), value.instant_invisible))
        value.present |= YR_SCENARIO_INSTANT_INVISIBLE;
    if (ParseName(ini.combat("VeinholeWarhead"), value.vein_warhead))
        value.present |= YR_SCENARIO_VEIN_WARHEAD;
    if (ParseBool(ini.combat("BattleAdvantage.Enabled"), value.battle_advantage))
        value.present |= YR_SCENARIO_BATTLE_ADVANTAGE;
    if (ParseBool(ini.combat("Shrapnel.AffectsGround"), value.shrapnel_ground))
        value.present |= YR_SCENARIO_SHRAPNEL_GROUND;
    // A 128-byte caller can still consume the original eight fields.
    // Extend only through the last complete int32_t the caller can store.
    int32_t tail[4]{};
    const uint32_t fields=capacity>=144 ? 4 : (capacity-prefix)/sizeof(int32_t);
    if (fields>=1 && ParseBool(ini.general("KeepAlive.Defenses"),tail[0])) value.present|=1u<<8;
    if (fields>=2 && ParseBool(ini.general("KeepAlive.Infantry"),tail[1])) value.present|=1u<<9;
    if (fields>=3 && ParseBool(ini.general("KeepAlive.Units"),tail[2])) value.present|=1u<<10;
    if (fields>=4 && ParseBool(ini.general("KeepAlive.Aircraft"),tail[3])) value.present|=1u<<11;
    if (capacity>=offsetof(YR_ScenarioRulesDataV1,fire_sale_delay)+sizeof(int32_t) &&
        ParseInt(ini.general("AIFireSaleDelay"),value.fire_sale_delay)) value.present|=YR_SCENARIO_FIRE_SALE_DELAY;
    if (capacity>=sizeof(YR_ScenarioRulesDataV1) &&
        ParseBool(ini.general("GatherWhenMCVDeploy"),value.gather_mcv)) value.present|=YR_SCENARIO_GATHER_MCV;
    if (!ini.good() || !value.present) return 0;
    std::memcpy(out,&value,prefix);
    if (fields) std::memcpy(reinterpret_cast<unsigned char*>(out)+prefix,tail,fields*sizeof(int32_t));
    if (capacity>=offsetof(YR_ScenarioRulesDataV1,fire_sale_delay)+sizeof(int32_t)) out->fire_sale_delay=value.fire_sale_delay;
    if (capacity>=sizeof(YR_ScenarioRulesDataV1)) out->gather_mcv=value.gather_mcv;
    return 1;
}

int32_t __cdecl TerrainRules(const YR_RuleSourceV1* source, YR_TerrainRulesDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_TerrainRulesDataV1 value{};
    if (ParseInt(ini.rules("AnimationLength"), value.animation_length))
        value.present |= YR_TERRAIN_ANIMATION_LENGTH;
    if (ParseInt(ini.rules("SpawnsTiberium.Type"), value.resource_type))
        value.present |= YR_TERRAIN_RESOURCE_TYPE;
    if (ParseInt(ini.rules("SpawnsTiberium.Range"), value.resource_range))
        value.present |= YR_TERRAIN_RESOURCE_RANGE;
    if (ParseList(ini.rules("DestroyAnim"), value.destroy_anim))
        value.present |= YR_TERRAIN_DESTROY_ANIM;
    if (ParseName(ini.rules("DestroySound"), value.destroy_sound))
        value.present |= YR_TERRAIN_DESTROY_SOUND;
    if (ParseRGB(ini.rules("MinimapColor"), value.radar))
        value.present |= YR_TERRAIN_RADAR;
    if (ParseName(ini.art("Palette"), value.palette))
        value.present |= YR_TERRAIN_PALETTE;
    if (ParseBool(ini.art("PaletteRemap"), value.palette_remap))
        value.present |= YR_TERRAIN_PALETTE_REMAP;
    if (!value.present) return 0;
    *out = value;
    return 1;
}

int32_t __cdecl OverlayRules(const YR_RuleSourceV1* source, YR_OverlayRulesDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_OverlayRulesDataV1 value{};
    if (ParseInt(ini.art("ZAdjust"), value.z_adjust))
        value.present |= YR_OVERLAY_Z_ADJUST;
    if (ParseName(ini.art("Palette"), value.palette))
        value.present |= YR_OVERLAY_PALETTE;
    if (ParseBool(ini.art("PaletteRemap"), value.palette_remap))
        value.present |= YR_OVERLAY_PALETTE_REMAP;
    if (ParseBool(ini.rules("IgnoredByMouse"), value.ignore_mouse))
        value.present |= YR_OVERLAY_IGNORE_MOUSE;
    if (!value.present) return 0;
    *out = value;
    return 1;
}

int32_t __cdecl BaseRules(const YR_RuleSourceV1* source, YR_BaseRulesDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_BaseRulesDataV1 value{};
    if (ParseBool(ini.ai("AI.BuildingPlanner"), value.planner))
        value.present |= YR_BASE_RULES_PLANNER;
    if (ParseBool(ini.ai("AI.BuildingPlanner.Expand"), value.expand))
        value.present |= YR_BASE_RULES_EXPAND;
    if (Clamped(ini.ai("AI.BuildingPlanner.ExpansionBudget"), value.expansion_budget, 1, 64))
        value.present |= YR_BASE_RULES_EXPANSION_BUDGET;
    if (Clamped(ini.ai("AI.BuildingPlanner.PlacementTimeout"), value.placement_timeout, 0, 7200))
        value.present |= YR_BASE_RULES_PLACEMENT_TIMEOUT;
    if (Clamped(ini.ai("AI.BuildingPlanner.ExpansionRetryDelay"), value.retry_delay, 150, 18000))
        value.present |= YR_BASE_RULES_RETRY_DELAY;
    if (ParseBool(ini.ai("AI.ReactiveDefense"), value.reactive_defense))
        value.present |= YR_BASE_RULES_REACTIVE_DEFENSE;
    if (ParseBool(ini.ai("AIAutoDeployMCV"), value.auto_deploy))
        value.present |= YR_BASE_RULES_AUTO_DEPLOY;
    if (ParseBool(ini.ai("AI.BasePlan.Rebuild"), value.rebuild))
        value.present |= YR_BASE_RULES_REBUILD;
    if (ParseBool(ini.ai("AI.Power.AffectedByEnhancers"), value.enhancers))
        value.present |= YR_BASE_RULES_ENHANCERS;
    if (ParseInt(ini.ai("AIAdjacentMax"), value.adjacent_max))
        value.present |= YR_BASE_RULES_ADJACENT_MAX;
    if (ParseBool(ini.ai("AI.AircraftDockGate"), value.dock_gate))
        value.present |= YR_BASE_RULES_DOCK_GATE;
    if (capacity>=offsetof(YR_BaseSiegeRulesV1,spawn_bias)) {
        YR_BaseSiegeRulesV1 extended{};
        if (detail::EqualIgnoreCase(trim(ini.ai("AI.System.Mode")),"assisted")) {
            value.present |= YR_BASE_RULES_ASSISTED;
            extended.assisted=1;
        }
        if (Clamped(ini.ai("AI.Strategy.SellHealthPercent"),extended.sell_health_percent,0,100))
            value.present |= YR_BASE_RULES_SELL_HEALTH;
        const auto option=[&](const char* name,int32_t& field,uint32_t bit) {
            const auto offset=uint32_t(reinterpret_cast<const unsigned char*>(&field)-
                reinterpret_cast<const unsigned char*>(&extended));
            if (capacity>=offset+sizeof(field) && ParseBool(ini.ai(name),field)) value.present|=bit;
        };
        option("AIBiasSpawnCell",extended.spawn_bias,YR_BASE_RULES_SPAWN_BIAS);
        option("AIForbidConYard",extended.forbid_yard,YR_BASE_RULES_FORBID_YARD);
        option("AINodeWallsOnly",extended.node_walls,YR_BASE_RULES_NODE_WALLS);
        option("AICleanWallNode",extended.clean_wall,YR_BASE_RULES_CLEAN_WALL);
        if (!value.present) return 0;
        extended.base=value;
        const auto bytes=(std::min)(capacity,uint32_t(sizeof(extended)));
        std::memcpy(out,&extended,bytes-bytes%sizeof(int32_t));
        return 1;
    }
    if (!value.present) return 0;
    *out = value;
    return 1;
}

int32_t __cdecl TaskBudget(const YR_RuleSourceV1* source, YR_TaskBudgetDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_TaskBudgetDataV1 value{};
    if (ParseBool(ini.ai("AI.System.Arbitration"), value.arbitration))
        value.present |= YR_TASK_BUDGET_ARBITRATION;
    if (ParseBool(ini.ai("AI.System.Diagnostics"), value.diagnostics))
        value.present |= YR_TASK_BUDGET_DIAGNOSTICS;
    if (Clamped(ini.ai("AI.System.Arbitration.Interval"), value.interval, 1, 300))
        value.present |= YR_TASK_BUDGET_INTERVAL;
    if (Clamped(ini.ai("AI.System.Arbitration.CandidateBudget"), value.candidates, 3, 96))
        value.present |= YR_TASK_BUDGET_CANDIDATES;
    if (Clamped(ini.ai("AI.System.Arbitration.SubmitBudget"), value.submit, 1, 8))
        value.present |= YR_TASK_BUDGET_SUBMIT;
    if (Clamped(ini.ai("AI.System.Arbitration.FactoryBudget"), value.factories, 1, 32))
        value.present |= YR_TASK_BUDGET_FACTORIES;
    if (Clamped(ini.ai("AI.System.ReserveMoney"), value.reserve, 0, 1000000))
        value.present |= YR_TASK_BUDGET_RESERVE;
    if (Clamped(ini.ai("AI.System.Arbitration.AgeStep"), value.age_step, 1, 18000))
        value.present |= YR_TASK_BUDGET_AGE_STEP;
    if (Clamped(ini.ai("AI.System.Arbitration.AgeLimit"), value.age_limit, 0, 1000))
        value.present |= YR_TASK_BUDGET_AGE_LIMIT;
    if (!value.present) return 0;
    *out = value;
    return 1;
}

int32_t __cdecl SupportRules(const YR_RuleSourceV1* source, YR_SupportRulesDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_SupportRulesDataV1 value{};
    if (ParseBool(ini.ai("AI.System.Support"), value.support))
        value.present |= YR_SUPPORT_RULES_SUPPORT;
    if (ParseBool(ini.ai("AI.Retarget"), value.retarget))
        value.present |= YR_SUPPORT_RULES_RETARGET;
    if (ParseBool(ini.ai("AI.Strategy.CaptureRaids"), value.capture_raids))
        value.present |= YR_SUPPORT_RULES_CAPTURE_RAIDS;
    if (ParseBool(ini.ai("AI.MapAdaptation"), value.map_adaptation))
        value.present |= YR_SUPPORT_RULES_MAP_ADAPTATION;
    if (ParseBool(ini.ai("AI.GarrisonDefense"), value.garrison))
        value.present |= YR_SUPPORT_RULES_GARRISON;
    if (Clamped(ini.ai("AI.System.Support.Interval"), value.interval, 1, 300))
        value.present |= YR_SUPPORT_RULES_INTERVAL;
    if (Clamped(ini.ai("AI.System.Support.ScanBudget"), value.scan_budget, 4, 128))
        value.present |= YR_SUPPORT_RULES_SCAN_BUDGET;
    if (Clamped(ini.ai("AI.System.Support.PairBudget"), value.pair_budget, 1, 64))
        value.present |= YR_SUPPORT_RULES_PAIR_BUDGET;
    if (Clamped(ini.ai("AI.System.Support.OrderBudget"), value.order_budget, 1, 4))
        value.present |= YR_SUPPORT_RULES_ORDER_BUDGET;
    if (Clamped(ini.ai("AI.System.Support.Radius"), value.radius, 4, 32))
        value.present |= YR_SUPPORT_RULES_RADIUS;
    if (Clamped(ini.ai("AI.System.Support.ChaseRadius"), value.chase_radius, 2, 32))
        value.present |= YR_SUPPORT_RULES_CHASE_RADIUS;
    if (Clamped(ini.ai("AI.System.Support.QuietFrames"), value.quiet_frames, 30, 900))
        value.present |= YR_SUPPORT_RULES_QUIET_FRAMES;
    if (Clamped(ini.ai("AI.System.Support.MaxDuration"), value.max_duration, 60, 1800))
        value.present |= YR_SUPPORT_RULES_MAX_DURATION;
    if (Clamped(ini.ai("AI.System.Support.Responders"), value.responders, 1, 8))
        value.present |= YR_SUPPORT_RULES_RESPONDERS;
    if (!value.present) return 0;
    *out = value;
    return 1;
}

int32_t __cdecl TechnoArt(const YR_RuleSourceV1* source, YR_TechnoArtDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_TechnoArtDataV1 value{};
    if (ParseName(ini.rules("Image.ConditionYellow"), value.yellow))
        value.present |= YR_TYPE_ART_YELLOW;
    if (ParseName(ini.rules("Image.ConditionRed"), value.red))
        value.present |= YR_TYPE_ART_RED;
    if (ParseList(ini.rules("InsigniaFrames"), value.insignia_frames))
        value.present |= YR_TYPE_ART_INSIGNIA_FRAMES;
    if (ParseReal(ini.art("Voxel.Scale"), value.voxel_scale))
        value.present |= YR_TYPE_ART_VOXEL_SCALE;
    if (ParseReal(ini.art("SHP.Scale"), value.shp_scale))
        value.present |= YR_TYPE_ART_SHP_SCALE;
    if (ParseList(ini.art("ShadowIndices"), value.shadow_indices))
        value.present |= YR_TYPE_ART_SHADOW_INDICES;
    if (!value.present) return 0;
    *out = value;
    return 1;
}

int32_t __cdecl AnimationRules(const YR_RuleSourceV1* source, YR_AnimationRulesDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_AnimationRulesDataV1 value{};
    if (ParseInt(ini.art("XDrawOffset"), value.x_offset))
        value.present |= YR_ANIMATION_X_OFFSET;
    if (ParseBool(ini.art("Layer.UseObjectLayer"), value.object_layer))
        value.present |= YR_ANIMATION_OBJECT_LAYER;
    if (ParseBool(ini.art("ExplodeOnWater"), value.explode_water))
        value.present |= YR_ANIMATION_EXPLODE_WATER;
    if (ParseInt(ini.art("Damage.Delay"), value.damage_delay))
        value.present |= YR_ANIMATION_DAMAGE_DELAY;
    if (ParseList(ini.art("VisibleTo"), value.visible_to))
        value.present |= YR_ANIMATION_VISIBLE_TO;
    if (ParseBool(ini.art("VisibleToObserver"), value.observer))
        value.present |= YR_ANIMATION_OBSERVER;
    if (!value.present) return 0;
    *out = value;
    return 1;
}

int32_t __cdecl ParticleRules(const YR_RuleSourceV1* source, YR_ParticleRulesDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_ParticleRulesDataV1 value{};
    if (ParseBool(ini.rules("AdjustTargetCoordsOnRotation"), value.adjust_rotation))
        value.present |= YR_PARTICLE_ADJUST_ROTATION;
    if (ParseInt(ini.rules("Gas.MaxDriftSpeed"), value.drift_speed))
        value.present |= YR_PARTICLE_DRIFT_SPEED;
    if (ParseList(ini.art("LaserTrail.Types"), value.trails))
        value.present |= YR_PARTICLE_TRAILS;
    if (!value.present) return 0;
    *out = value;
    return 1;
}

// The flag is an optional addition to the existing public mask.
// Older SDKs must not read or publish the unsupported setting.
template<class Flags>
constexpr uint32_t UnclampBit() noexcept {
    if constexpr (requires { Flags::YR_BEAM_UNCLAMP_BOLT; })
        return Flags::YR_BEAM_UNCLAMP_BOLT;
    return 0;
}
int32_t __cdecl BeamRules(const YR_RuleSourceV1* source, YR_BeamRulesDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_BeamRulesDataV1 value{};
    decltype(value.single_color) update{};
    if (!ParseBool(ini.rules("Anim.Update"),update))
        (void)ParseBool(ini.visual("FiringAnim.Update"),update);
    if (update) value.present |= YR_BEAM_ANIM_UPDATE;
    if (ParseReal(ini.rules("DiskLaser.Radius"), value.radius))
        value.present |= YR_BEAM_RADIUS;
    if (ParseBool(ini.rules("FireOnce.ResetSequence"), value.reset_sequence))
        value.present |= YR_BEAM_RESET_SEQUENCE;
    if (ParseInt(ini.rules("Bolt.Arcs"), value.arcs))
        value.present |= YR_BEAM_ARCS;
    // A present zero on the weapon cancels a global adjustment. Resolve
    // this once while binding the actual weapon; untyped beams stay native.
    if (ParseInt(ini.rules("EBoltZAdjust"),value.bolt_z) ||
        ParseInt(ini.visual("EBoltZAdjust"),value.bolt_z))
        value.present |= YR_BEAM_BOLT_Z;
    if constexpr (constexpr auto bit=UnclampBit<decltype(YR_BEAM_ANIM_UPDATE)>();bit!=0) {
        constexpr auto key="EBoltZAdjust.ClampInitialDepthForBuilding";
        int32_t clamp=1;
        if ((ParseBool(ini.rules(key),clamp) || ParseBool(ini.visual(key),clamp)) && !clamp)
            value.present |= bit;
    }
    if (ParseInt(ini.rules("LaserZAdjust"),value.laser_z) ||
        ParseInt(ini.visual("LaserZAdjust"),value.laser_z))
        value.present |= YR_BEAM_LASER_Z;
    if (ParseBool(ini.rules("IsSingleColor"), value.single_color))
        value.present |= YR_BEAM_SINGLE_COLOR;
    if (ParseName(ini.rules("LaserPositionUpdate"), value.laser_update))
        value.present |= YR_BEAM_LASER_UPDATE;
    constexpr auto stopKey="LaserPositionUpdate.StopOnFirerConvert";
    if (ParseBool(ini.rules(stopKey),value.stop_convert) ||
        ((value.present&YR_BEAM_LASER_UPDATE) && ParseBool(ini.visual(stopKey),value.stop_convert)))
        value.present |= YR_BEAM_STOP_CONVERT;
    if (!ini.good() || !value.present) return 0;
    *out = value;
    return 1;
}

int32_t __cdecl AudioRules(const YR_RuleSourceV1* source, YR_AudioRulesDataV1* out, uint32_t capacity) {
    if (!Ready(source, out, capacity)) return 0;
    ReadRule ini(*source);
    YR_AudioRulesDataV1 value{};
    if (ParseName(ini.rules("VoicePickup"), value.pickup))
        value.present |= YR_AUDIO_PICKUP;
    if (ParseBool(ini.rules("DisableDamageSound"), value.disable_damage))
        value.present |= YR_AUDIO_DISABLE_DAMAGE;
    if (ParseName(ini.rules("VoiceEnterGrinder"), value.grinder))
        value.present |= YR_AUDIO_GRINDER;
    if (ParseName(ini.rules("EVA.Sold"), value.sold))
        value.present |= YR_AUDIO_SOLD;
    if (ParseBool(ini.rules("CombatAlert"), value.combat_alert))
        value.present |= YR_AUDIO_COMBAT_ALERT;
    if (!value.present) return 0;
    *out = value;
    return 1;
}

#include "weather_rules.inc"

int32_t __cdecl SceneRules(const YR_RuleSourceV1* source, YR_SceneRulesDataV1* out, uint32_t capacity) {
    if (!Ready(source,out,sizeof(YR_SceneRulesDataV1)) || capacity<offsetof(YR_SceneRulesDataV1,game_time)) return 0;
    ReadRule ini(*source);
    YR_SceneRulesDataV1 value{};
    int32_t allowTime=1,showTime=0;
    (void)ParseBool(ini.general("ShowGameTime"),allowTime);
    (void)ParseBool(ini.player("ShowGameTime"),showTime);
    value.game_time=allowTime && showTime;
    value.game_time_opacity=40;
    Clamped(ini.player("ShowGameTime.BoardOpacity"),value.game_time_opacity,0,100);
    value.present|=YR_SCENE_GAME_TIME;
    value.present|=YR_SCENE_WEATHER_CONFIG|YR_SCENE_RAIN_SOUND|YR_SCENE_SNOW_SOUND;
    strcpy_s(value.rain_sound,"RainLoop");strcpy_s(value.snow_sound,"_Amb_WindCold");
    strcpy_s(value.thunder_sound,"WeatherIntro,WeatherStart,WeatherStrike");
    value.rain_volume=value.snow_volume=value.thunder_volume=100;
    value.rain_sound_enable=value.snow_sound_enable=value.thunder_flash=value.thunder_bolt=1;
    value.cloud_opacity=10;value.thunder_min=300;value.thunder_max=900;
    value.rain_color=0x96afd2;value.snow_color=0xf0f5ff;value.thunder_color=0xdce6ff;
    const auto weatherInt=[&](const char* key,int32_t& dst,int lo,int hi) {Clamped(ini.weather(key),dst,lo,hi);};
    weatherInt("RainVolume",value.rain_volume,0,200);weatherInt("SnowVolume",value.snow_volume,0,200);
    weatherInt("RainSoundEnable",value.rain_sound_enable,0,1);weatherInt("SnowSoundEnable",value.snow_sound_enable,0,1);
    weatherInt("CloudOpacity",value.cloud_opacity,0,100);weatherInt("ThunderVolume",value.thunder_volume,0,200);
    weatherInt("ThunderFlash",value.thunder_flash,0,1);weatherInt("ThunderBolt",value.thunder_bolt,0,1);
    auto frames=ini.weather("ThunderFrames");const auto comma=frames.find(',');
    if (comma!=frames.npos) {
        int32_t lo{},hi{};
        if (ParseInt(frames.substr(0,comma),lo) && ParseInt(frames.substr(comma+1),hi) && lo>0 && hi>=lo && hi<=INT32_MAX/2)
            {value.thunder_min=lo;value.thunder_max=hi;}
    }
    const auto weatherColor=[&](const char* key,uint32_t& dst) {
        int32_t rgb[3]{};if (ParseRGB(ini.weather(key),rgb)) dst=(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];
    };
    weatherColor("RainColor",value.rain_color);weatherColor("SnowColor",value.snow_color);weatherColor("ThunderColor",value.thunder_color);
    (void)ParseList(ini.weather("ThunderSound"),value.thunder_sound);
    value.light_fix=1;value.present|=YR_SCENE_LIGHT_FIX;
    (void)ParseBool(ini.player("LightConvert.AutoFix"),value.light_fix);
    if (ParseInt(ini.general("ChronoSparkleDisplayDelay"), value.sparkle_delay))
        value.present |= YR_SCENE_SPARKLE_DELAY;
    if (ParseBool(ini.visual("IsVoiceCreatedGlobal"), value.global_voice))
        value.present |= YR_SCENE_GLOBAL_VOICE;
    if (ParseBool(ini.visual("DrawTurretShadow"), value.turret_shadow))
        value.present |= YR_SCENE_TURRET_SHADOW;
    if (ParseBool(ini.visual("ColorAddUse8BitRGB"), value.color_rgb8))
        value.present |= YR_SCENE_COLOR_RGB8;
    if (ParseBool(ini.visual("WarheadParticleAlphaImageIsLightFlash"), value.particle_flash))
        value.present |= YR_SCENE_PARTICLE_FLASH;
    if (ParseBool(ini.weather("Rain"), value.rain))
        value.present |= YR_SCENE_RAIN;
    if (ParseBool(ini.weather("Snow"), value.snow))
        value.present |= YR_SCENE_SNOW;
    if (ParseBool(ini.weather("Fire"), value.fire))
        value.present |= YR_SCENE_FIRE;
    if (ParseBool(ini.weather("Thunder"), value.thunder))
        value.present |= YR_SCENE_THUNDER;
    if (ParseInt(ini.weather("CloudMode"), value.cloud_mode)) {
        // The three local modes are off, shadow and fog. An explicit
        // out-of-range map choice turns clouds off, leaving rain intact.
        if (uint32_t(value.cloud_mode)>2) value.cloud_mode=0;
        value.present |= YR_SCENE_CLOUD_MODE;
    }
    if (ParseName(ini.weather("RainSound"), value.rain_sound))
        value.present |= YR_SCENE_RAIN_SOUND;
    if (ParseName(ini.weather("SnowSound"), value.snow_sound))
        value.present |= YR_SCENE_SNOW_SOUND;
    if (!ini.good() || !value.present) return 0;
    WeatherDetail::Bind(ini,value);
    std::memcpy(out,&value,capacity<sizeof(value) ? capacity:sizeof(value));
    return 1;
}
} // namespace

extern "C" const YR_ProjectileRulesV1* PhobosProjectileRulesAPI(void) {
    static const YR_ProjectileRulesV1 api{sizeof(YR_ProjectileRulesV1), 1,
        Trajectory, ProjectilePayload};
    return &api;
}

extern "C" const YR_SuperRulesV1* PhobosSuperRulesAPI(void) {
    static const YR_SuperPlansV1 api{{sizeof(YR_SuperPlansV1), 1,
        SuperDelivery, LimboKill,
        [](uint32_t mask,int32_t same,int32_t ally,int32_t neutral)->int32_t {
            if (same) return (mask&1u)!=0;
            return (mask&(ally ? 2u : 4u)) || (neutral && (mask&8u));
        },
        [](const char* key)->int32_t {
            return key && !_strnicmp(key,"LimboKill.",10) &&
                (!_stricmp(key+10,"IDs") || !_stricmp(key+10,"Counts") ||
                 !_stricmp(key+10,"AffectsHouse") || !_stricmp(key+10,"Affected"));
        }},
        [](const YR_RuleSourceV1* s,int32_t* tab)->int32_t {
            if (!Ready(s,tab,sizeof(*tab)) || !s->section || !*s->section) return 0;
            ReadRule ini(*s);
            int32_t selected{};
            const bool valid=ParseInt(ini.rules("TabIndex"),selected);
            if (!ini.good()) return 0;
            *tab=valid && unsigned(selected)<4 ? selected : 1;
            return 1;
        },
        [](const YR_RuleSourceV1* s,const YR_SuperDeliveryDataV1* rule,int32_t capacity,
           YR_WeedPlanV1* out)->int32_t {
            if (!s || s->struct_size<sizeof(*s) || !out || out->struct_size<sizeof(*out) ||
                !rule || !(rule->present&YR_DELIVERY_USE_WEEDS) || rule->use_weeds!=1) return 0;
            const int amount=rule->present&YR_DELIVERY_AMOUNT ? rule->amount:capacity;
            const int timer=rule->present&YR_DELIVERY_STORAGE_TIMER ? rule->storage_timer:0;
            const double threshold=rule->present&YR_DELIVERY_READINESS ? rule->readiness:0.9;
            if (amount<=0 || unsigned(timer)>1 || !(threshold>=0 && threshold<=1)) return 0;
            // Mix SWType/Hooks.cpp: near 1s, far 61s. The host rechecks
            // actual storage before charging; this plan never debits it.
            *out={sizeof(*out),amount,timer,15,915,threshold};
            return 1;
        }};
    return &api.base;
}

extern "C" const YR_WorldRulesV1* PhobosWorldRulesAPI(void) {
    static const YR_WorldRulesV1 api{sizeof(YR_WorldRulesV1), 1,
        ScenarioRules, TerrainRules, OverlayRules};
    return &api;
}

namespace {
// Only pairs surviving the host's bounds check reach this point. Validate
// each supplied run once. A fixed row mask avoids a Cartesian product of
// fragmented foundations. No per-map cache or allocation.
bool ValidPlot(const YR_PlotV1& p) noexcept {
    if (p.width<1 || p.width>64 || p.height<1 || p.height>64 || unsigned(p.bib)>1 ||
        p.count>4096 || bool(p.count)!=bool(p.spans)) return false;
    int lastY=-1,lastEnd=0;
    for (uint32_t i=0;i<p.count;++i) {
        const auto& s=p.spans[i];
        if (s.y<0 || s.y>=p.height || s.x<0 || s.end>p.width || s.x>=s.end ||
            s.y<lastY || (lastY==s.y && s.x<lastEnd)) return false;
        lastY=s.y;
        lastEnd=s.end;
    }
    return true;
}
uint64_t Mask(int x,int end) noexcept {
    return (~uint64_t(0)<<x) & (~uint64_t(0)>>(64-end));
}
int32_t __cdecl Overlap(const YR_PlotV1* a,const YR_PlotV1* b,int32_t gap) noexcept {
    if (!a || !b || unsigned(gap)>4 || (!a->count && !b->count) ||
        !ValidPlot(*a) || !ValidPlot(*b)) return -1;
    // Iterate the smaller run set; an implicit rectangle needs no mask.
    if (!a->count || (b->count && b->count<a->count)) {
        const auto* tmp=a; a=b; b=tmp;
    }
    uint64_t rows[64]{};
    for (uint32_t i=0;i<b->count;++i) {
        const auto& s=b->spans[i];
        rows[s.y]|=Mask(s.x,s.end);
    }
    const int64_t dx=int64_t(a->x)-b->x,dy=int64_t(a->y)-b->y;
    for (uint32_t i=0;i<a->count;++i) {
        const auto& s=a->spans[i];
        const auto left=dx+s.x-gap,right=dx+s.end+gap,top=dy+s.y-gap,bottom=dy+s.y+gap;
        if (right<=0 || left>=b->width || bottom<0 || top>=b->height) continue;
        if (!b->count) return 1;
        const auto mask=Mask(left<0 ? 0 : int(left),right>b->width ? b->width : int(right));
        for (int y=top<0 ? 0 : int(top);y<b->height && y<=bottom;++y)
            if (rows[y]&mask) return 1;
    }
    return 0;
}
}
extern "C" const YR_TeamPlansV1* PhobosAIRoutesAPI(void) {
    static const YR_TeamPlansV1 api=[] {
        YR_TeamPlansV1 t{};
        t.base.base={sizeof(t),1,BaseRules,TaskBudget,SupportRules};
        t.base.weight=PhobosRoutes::Weight;
        t.base.route=PhobosRoutes::Route;
        // Null allow preserves the expanded whitelist without a second
        // pass over all buildings for every valid route.
        t.base.expansion=PhobosRoutes::Expansion;
        t.base.root_rank=PhobosRoutes::Root;
        t.target=PhobosRoutes::Target;
        t.sample=PhobosRoutes::Sample;
        t.retry_frames=PhobosRoutes::Retry;
        // arrived stays null: the native leader-only path short-circuits.
        t.reward=PhobosRoutes::Reward;
        t.enemy=PhobosRoutes::Enemy;
        t.condition=PhobosRoutes::Condition;
        t.levels=PhobosRoutes::Levels;
        t.chrono=PhobosSimulation::ResolveChronoPair;
        return t;
    }();
    return &api;
}

extern "C" const YR_AIPlanningV1* PhobosAIPlanningAPI(void) {
    static const YR_AIPlacementV1 api{{sizeof(api),1,
        BaseRules, TaskBudget, SupportRules},Overlap};
    return &api.base;
}

extern "C" const YR_ArtRulesV1* PhobosArtRulesAPI(void) {
    static const YR_ArtRulesV1 api{sizeof(YR_ArtRulesV1), 1,
        TechnoArt, AnimationRules, ParticleRules, BeamRules, AudioRules, SceneRules};
    return &api;
}
