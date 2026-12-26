// SPDX-License-Identifier: GPL-3.0-or-later
#include "rule_views.h"
#include "yrpp_ini.hpp"
#include <cstddef>
#include "phase3_rule_text.h"
#include <cstring>
#include <type_traits>

namespace PhobosRules {
namespace {
template<class T>
bool ReadField(const YR_SidebarConfigV2& cfg,const char* section,const char* key,
               uint32_t first,uint32_t last,T& target)
{
    constexpr size_t capacity=std::is_array_v<T> ? sizeof(T)+2 : 80;
    return YRpp::Ini::Read<capacity>(cfg,section,key,first,last,[&](std::string_view token) {
        if constexpr (std::is_array_v<T>) return Text::ParseName(token,target);
        else if constexpr (std::is_same_v<T,uint32_t>) return YRpp::Ini::Boolean(token,target);
        else if constexpr (std::is_same_v<T,int32_t>) return YRpp::Ini::Integer(token,target);
        else return Text::ParseReal(token,target);
    }) == YRpp::Ini::Result::Applied;
}
} // namespace

int32_t __cdecl trigger_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_TriggerRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, "AI", "AI.Scheduler", YR_INI_RULES, YR_INI_MAP, out->ai_scheduler)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "AI.Group", YR_INI_RULES, YR_INI_MAP, out->group)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "AI.Priority", YR_INI_RULES, YR_INI_MAP, out->priority)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "AI.MaxPreparing", YR_INI_RULES, YR_INI_MAP, out->max_preparing)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "AI.PrepareTimeout", YR_INI_RULES, YR_INI_MAP, out->prepare_timeout)) out->present |= 1u << 4;
    return out->present ? 1 : 0;
}

int32_t __cdecl bind_defense(const YR_SidebarConfigV2* cfg, const char* section, PH_BindDefenseV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "ConditionYellow", YR_INI_RULES, YR_INI_MAP, out->condition_yellow)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "ConditionRed", YR_INI_RULES, YR_INI_MAP, out->condition_red)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "Armor", YR_INI_RULES, YR_INI_MAP, out->armor)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "InheritArmorFromTechno", YR_INI_RULES, YR_INI_MAP, out->inherit_armor_from_techno)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "Powered", YR_INI_RULES, YR_INI_MAP, out->powered)) out->present |= 1u << 4;
    if (ReadField(*cfg, section, "InheritArmor.From", YR_INI_RULES, YR_INI_MAP, out->inherit_from)) out->present |= 1u << 5;
    return out->present ? 1 : 0;
}

int32_t __cdecl combat_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_CombatRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "PsychicDetectable", YR_INI_RULES, YR_INI_MAP, out->psychic_detectable)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "AggressiveStance", YR_INI_RULES, YR_INI_MAP, out->aggressive_stance)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "ExtraThreat.IsThreat", YR_INI_RULES, YR_INI_MAP, out->extra_threat_is_threat)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "Engineer.CanAutoFire", YR_INI_RULES, YR_INI_MAP, out->engineer_can_auto_fire)) out->present |= 1u << 3;
    return out->present ? 1 : 0;
}

int32_t __cdecl life_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_LifeRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "IronCurtain.KeptOnDeploy", YR_INI_RULES, YR_INI_MAP, out->iron_curtain_kept_on_deploy)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "Ammo.AutoConvertMinimumAmount", YR_INI_RULES, YR_INI_MAP, out->ammo_auto_convert_minimum_amount)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "Cloak.KickOutParasite", YR_INI_RULES, YR_INI_MAP, out->cloak_kick_out_parasite)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "AutoDeath.AllowLimboed", YR_INI_RULES, YR_INI_MAP, out->auto_death_allow_limboed)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "MindControl.IgnoreSize", YR_INI_RULES, YR_INI_MAP, out->mind_control_ignore_size)) out->present |= 1u << 4;
    if (ReadField(*cfg, section, "Convert.ResetMindControl", YR_INI_RULES, YR_INI_MAP, out->convert_reset_mind_control)) out->present |= 1u << 5;
    return out->present ? 1 : 0;
}

bool pursuit(const YR_SidebarConfigV2& cfg,const char* section,uint32_t& value) {
    // Each map key overrides the previous layer. Within a layer the new
    // spelling wins, even over an explicit true in the deprecated key.
    const auto layer=[&](uint32_t source) {
        return ReadField(cfg,section,"ApproachTarget.PursuitTarget",source,source,value) ||
            ReadField(cfg,section,"AttackMove.PursuitTarget",source,source,value);
    };
    return layer(YR_INI_MAP) || layer(YR_INI_RULES);
}

int32_t __cdecl movement_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_MovementRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    // F115: Drive and Ship multiply the live speed directly. Bound the
    // factor once at bind, preserving a valid rules value on bad map data.
    if (YRpp::Ini::Read<80>(*cfg,section,"DamagedSpeed",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view token) {
                double factor{};
                if (!Text::ParseReal(token,factor) || factor<0.) return false;
                out->damaged_speed=factor>1. ? 1. : factor;
                return true;
            })==YRpp::Ini::Result::Applied) out->present |= 1u << 0;
    if (pursuit(*cfg,section,out->approach_target_pursuit_target)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "SubterraneanHeight", YR_INI_RULES, YR_INI_MAP, out->subterranean_height)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "KeepTargetOnMove", YR_INI_RULES, YR_INI_MAP, out->keep_target_on_move)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "AttackMove.Follow", YR_INI_RULES, YR_INI_MAP, out->attack_move_follow)) out->present |= 1u << 4;
    if (ReadField(*cfg, section, "FiringByPassMovingCheck", YR_INI_RULES, YR_INI_MAP, out->firing_by_pass_moving_check)) out->present |= 1u << 5;
    if (ReadField(*cfg, section, "KeepWarping", YR_INI_RULES, YR_INI_MAP, out->keep_warping)) out->present |= 1u << 6;
    return out->present ? 1 : 0;
}

int32_t __cdecl transport_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_TransportRulesV1* out, uint32_t bytes)
{
    constexpr auto prefix=offsetof(PH_TransportRulesV1,no_queue_up_to_unload);
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < prefix) return -1;
    std::memset(out,0,bytes>=sizeof(*out) ? sizeof(*out) : prefix);
    if (ReadField(*cfg, section, "Parasite.AllowWaterExit", YR_INI_RULES, YR_INI_MAP, out->parasite_allow_water_exit)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "Passengers.SyncOwner", YR_INI_RULES, YR_INI_MAP, out->passengers_sync_owner)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "OpenTopped.IgnoreRangefinding", YR_INI_RULES, YR_INI_MAP, out->open_topped_ignore_rangefinding)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "NoQueueUpToEnter", YR_INI_RULES, YR_INI_MAP, out->no_queue_up_to_enter) ||
        ReadField(*cfg, "General", "NoQueueUpToEnter", YR_INI_RULES, YR_INI_MAP, out->no_queue_up_to_enter)) out->present |= 1u << 3;
    if (bytes>=sizeof(*out) &&
        (ReadField(*cfg, section, "NoQueueUpToUnload", YR_INI_RULES, YR_INI_MAP, out->no_queue_up_to_unload) ||
         ReadField(*cfg, "General", "NoQueueUpToUnload", YR_INI_RULES, YR_INI_MAP, out->no_queue_up_to_unload))) out->present |= 1u << 5;
    if (ReadField(*cfg, section, "AmphibiousEnter", YR_INI_RULES, YR_INI_MAP, out->amphibious_enter)) out->present |= 1u << 4;
    return out->present ? 1 : 0;
}

int32_t __cdecl mount_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_MountRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "RateDown.Delay", YR_INI_RULES, YR_INI_MAP, out->rate_down_delay)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "ForceWeapon.InRange.TechnoOnly", YR_INI_RULES, YR_INI_MAP, out->force_weapon_in_range_techno_only)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "CanManualReload", YR_INI_RULES, YR_INI_MAP, out->can_manual_reload)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "RecountBurst", YR_INI_RULES, YR_INI_MAP, out->recount_burst)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "Ammo.Shared", YR_INI_RULES, YR_INI_MAP, out->ammo_shared)) out->present |= 1u << 4;
    return out->present ? 1 : 0;
}

int32_t __cdecl spawn_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_SpawnRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "Spawner.AttackImmediately", YR_INI_RULES, YR_INI_MAP, out->spawner_attack_immediately)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "Spawns.Queue", YR_INI_RULES, YR_INI_MAP, out->spawns_queue)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "InitialSpawnsNumber", YR_INI_RULES, YR_INI_MAP, out->initial_spawns_number)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "Promote.IncludeSpawns", YR_INI_RULES, YR_INI_MAP, out->promote_include_spawns)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "MissileSpawnUseOtherFLHs", YR_INI_RULES, YR_INI_MAP, out->missile_spawn_use_other_flhs)) out->present |= 1u << 4;
    return out->present ? 1 : 0;
}

int32_t __cdecl facility_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_FacilityRulesV1* out, uint32_t bytes)
{
    constexpr uint32_t old = offsetof(PH_FacilityRulesV1,engineer_capture_delay);
    static_assert(old == 56);
    if (!cfg || !cfg->read || !section || !*section || !out || (bytes != old && bytes < sizeof(*out))) return -1;
    std::memset(out, 0, bytes == old ? old : sizeof(*out));
    if (ReadField(*cfg, section, "PowerPlant.DamageFactor", YR_INI_RULES, YR_INI_MAP, out->power_plant_damage_factor)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "Grinding.AllowAllies", YR_INI_RULES, YR_INI_MAP, out->grinding_allow_allies)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "Grinding.AllowOwner", YR_INI_RULES, YR_INI_MAP, out->grinding_allow_owner)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "Units.RepairRate", YR_INI_RULES, YR_INI_MAP, out->units_repair_rate)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "Units.RepairStep", YR_INI_RULES, YR_INI_MAP, out->units_repair_step)) out->present |= 1u << 4;
    if (ReadField(*cfg, section, "Units.RepairPercent", YR_INI_RULES, YR_INI_MAP, out->units_repair_percent)) out->present |= 1u << 5;
    if (ReadField(*cfg, section, "Units.UseRepairCost", YR_INI_RULES, YR_INI_MAP, out->units_use_repair_cost)) out->present |= 1u << 6;
    if (bytes >= sizeof(*out)) {
        if (ReadField(*cfg, section, "Engineer.CaptureDelay", YR_INI_RULES, YR_INI_MAP, out->engineer_capture_delay)) out->present |= 1u << 7;
        if (ReadField(*cfg, section, "Engineer.CaptureDelay.IgnoreNeutral", YR_INI_RULES, YR_INI_MAP, out->engineer_ignore_neutral)) out->present |= 1u << 8;
        if (ReadField(*cfg, section, "Engineer.CaptureProgress.Offset", YR_INI_RULES, YR_INI_MAP, out->engineer_progress_offset)) out->present |= 1u << 9;
    }
    if (bytes>=sizeof(PH_FacilityOptionsV1)) {
        auto& x=*reinterpret_cast<PH_FacilityOptionsV1*>(out);
        x.fields=0;
        if (ReadField(*cfg,section,"GuardRetryDelay",YR_INI_RULES,YR_INI_MAP,x.guard)) x.fields|=1u<<0;
        if (ReadField(*cfg,section,"BunkerStateUpdateDelay",YR_INI_RULES,YR_INI_MAP,x.bunker_delay)) x.fields|=1u<<1;
        if (ReadField(*cfg,section,"BunkerableAnyway",YR_INI_RULES,YR_INI_MAP,x.bunker_any)) x.fields|=1u<<2;
        if (ReadField(*cfg,section,"OccupyDamageMultiplier",YR_INI_RULES,YR_INI_MAP,x.occupy_damage)) x.fields|=1u<<3;
        if (ReadField(*cfg,section,"OccupyROFMultiplier",YR_INI_RULES,YR_INI_MAP,x.occupy_rof)) x.fields|=1u<<4;
        if (ReadField(*cfg,section,"BunkerDamageMultiplier",YR_INI_RULES,YR_INI_MAP,x.bunker_damage)) x.fields|=1u<<5;
        if (ReadField(*cfg,section,"BunkerROFMultMultiplier",YR_INI_RULES,YR_INI_MAP,x.bunker_rof)) x.fields|=1u<<6;
        if (ReadField(*cfg,section,"ExtraBunkerDamageMultiplier",YR_INI_RULES,YR_INI_MAP,x.extra_damage)) x.fields|=1u<<7;
        if (ReadField(*cfg,section,"ExtraBunkerROFMultiplier",YR_INI_RULES,YR_INI_MAP,x.extra_rof)) x.fields|=1u<<8;
        if (ReadField(*cfg,section,"BunkerWallsUpSound",YR_INI_RULES,YR_INI_MAP,x.walls_up)) x.fields|=1u<<9;
        if (ReadField(*cfg,section,"BunkerWallsDownSound",YR_INI_RULES,YR_INI_MAP,x.walls_down)) x.fields|=1u<<10;
        if (ReadField(*cfg,section,"SellSound",YR_INI_RULES,YR_INI_MAP,x.sell)) x.fields|=1u<<11;
        if (ReadField(*cfg,section,"Overpower.KeepOnline",YR_INI_RULES,YR_INI_MAP,x.online)) x.fields|=1u<<12;
        if (ReadField(*cfg,section,"Overpower.ChargeWeapon",YR_INI_RULES,YR_INI_MAP,x.charge)) x.fields|=1u<<13;
        if (ReadField(*cfg,section,"SpySat.Powered",YR_INI_RULES,YR_INI_MAP,x.satellite)) x.fields|=1u<<14;
        if (ReadField(*cfg,section,"HoverDrownable",YR_INI_RULES,YR_INI_MAP,x.drown)) x.fields|=1u<<15;
        if (ReadField(*cfg,section,"Power",YR_INI_RULES,YR_INI_MAP,x.power)) x.fields|=1u<<16;
        if (ReadField(*cfg,section,"AI.Power",YR_INI_RULES,YR_INI_MAP,x.ai_power)) x.fields|=1u<<17;
        if (ReadField(*cfg,section,"AI.Power.AffectedByEnhancers",YR_INI_RULES,YR_INI_MAP,x.ai_enhancers)) x.fields|=1u<<18;
        if (ReadField(*cfg,section,"SpyEffect.RadarJamDuration",YR_INI_RULES,YR_INI_MAP,x.radar_jam)) x.fields|=1u<<19;
        if (ReadField(*cfg,section,"SelfHealGainType",YR_INI_RULES,YR_INI_MAP,x.gain)) x.fields|=1u<<20;
        if (x.fields) return 1;
    }
    return out->present ? 1 : 0;
}

int32_t __cdecl factory_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_FactoryRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "BarracksExitCell", YR_INI_RULES, YR_INI_MAP, out->barracks_exit_cell)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "ExcludeFromMultipleFactoryBonus", YR_INI_RULES, YR_INI_MAP, out->exclude_from_multiple_factory_bonus)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "FactoryPlant.MaxCount", YR_INI_RULES, YR_INI_MAP, out->factory_plant_max_count)) out->present |= 1u << 2;
    if (bytes>=sizeof(PH_BuildingOptionsV1)) {
        auto& x=*reinterpret_cast<PH_BuildingOptionsV1*>(out);
        x.fields=0;
        if (ReadField(*cfg,section,"ConsideredVehicle",YR_INI_RULES,YR_INI_MAP,x.vehicle)) x.fields|=1u<<0;
        if (ReadField(*cfg,section,"StartFacing",YR_INI_RULES,YR_INI_MAP,x.face)) x.fields|=1u<<1;
        if (ReadField(*cfg,section,"StartFacing.Random",YR_INI_RULES,YR_INI_MAP,x.random)) x.fields|=1u<<2;
        if (ReadField(*cfg,section,"SellBuildupLength",YR_INI_RULES,YR_INI_MAP,x.sell)) x.fields|=1u<<3;
        if (ReadField(*cfg,section,"NoAlphaImageOnBuildup",YR_INI_RULES,YR_INI_MAP,x.hide_alpha)) x.fields|=1u<<4;
        if (ReadField(*cfg,section,"DeployFireDelay",YR_INI_RULES,YR_INI_MAP,x.fire_delay)) x.fields|=1u<<5;
        if (ReadField(*cfg,section,"TurretAnim.IdleFrames",YR_INI_RULES,YR_INI_MAP,x.idle)) x.fields|=1u<<6;
        if (ReadField(*cfg,section,"TurretAnim.LowPowerIdleFrames",YR_INI_RULES,YR_INI_MAP,x.off_idle)) x.fields|=1u<<7;
        if (ReadField(*cfg,section,"TurretAnim.FiringFrames",YR_INI_RULES,YR_INI_MAP,x.fire)) x.fields|=1u<<8;
        if (ReadField(*cfg,section,"TurretAnim.LowPowerFiringFrames",YR_INI_RULES,YR_INI_MAP,x.off_fire)) x.fields|=1u<<9;
        if (ReadField(*cfg,section,"TurretAnim.IdleRate",YR_INI_RULES,YR_INI_MAP,x.idle_rate)) x.fields|=1u<<10;
        if (ReadField(*cfg,section,"TurretAnim.FiringRate",YR_INI_RULES,YR_INI_MAP,x.fire_rate)) x.fields|=1u<<11;
        if (ReadField(*cfg,section,"IsDestroyableObstacle",YR_INI_RULES,YR_INI_MAP,x.obstacle)) x.fields|=1u<<12;
        if (ReadField(*cfg,section,"RallyPointIgnoreReachability",YR_INI_RULES,YR_INI_MAP,x.rally)) x.fields|=1u<<13;
        if (ReadField(*cfg,section,"RallySpeedType",YR_INI_RULES,YR_INI_MAP,x.rally_speed)) x.fields|=1u<<14;
        if (ReadField(*cfg,section,"CleanUpAirBarrier",YR_INI_RULES,YR_INI_MAP,x.air_barrier)) x.fields|=1u<<15;
        if (x.fields) return 1;
    }
    return out->present ? 1 : 0;
}

int32_t __cdecl placement_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_PlacementRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "CanBeBuiltOn", YR_INI_RULES, YR_INI_MAP, out->can_be_built_on)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "ExtraBaseNormal", YR_INI_RULES, YR_INI_MAP, out->extra_base_normal)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "ExtraBaseForAllyBuilding", YR_INI_RULES, YR_INI_MAP, out->extra_base_for_ally_building)) out->present |= 1u << 2;
    if (bytes>=offsetof(PH_DeployPlacementV1,can_build_under_units)+sizeof(uint32_t)) {
        auto& placement=*reinterpret_cast<PH_DeployPlacementV1*>(out);
        placement.can_build_under_units=0;
        if (ReadField(*cfg,section,"CanBuildUnderUnits",YR_INI_RULES,YR_INI_MAP,placement.can_build_under_units))
            out->present|=1u<<9;
    }
    // Keep the F140 prefix usable by hosts offering only that older size.
    constexpr auto limboOffset=offsetof(PH_DeployPlacementV1,limbo_build);
    if (bytes>=limboOffset+sizeof(uint32_t)) {
        auto& placement=*reinterpret_cast<PH_DeployPlacementV1*>(out);
        placement.limbo_build=0;
        if (ReadField(*cfg,section,"LimboBuild",YR_INI_RULES,YR_INI_MAP,placement.limbo_build))
            out->present|=1u<<10;
    }
    if (bytes>=offsetof(PH_DeployPlacementV1,limbo_build_id)+sizeof(int32_t)) {
        auto& placement=*reinterpret_cast<PH_DeployPlacementV1*>(out);
        placement.limbo_build_id=-1;
        if (ReadField(*cfg,section,"LimboBuildID",YR_INI_RULES,YR_INI_MAP,placement.limbo_build_id))
            out->present|=1u<<11;
    }
    if (bytes >= sizeof(PH_DeployFormsV1)) {
        auto& forms=*reinterpret_cast<PH_DeployFormsV1*>(out);
        forms.land[0]=forms.water[0]=0;
        forms.extra=0;
        // A consumer can reuse a full view when a map disables Extra.
        // Never touch the extension when the caller offered only a prefix.
        if (bytes>=sizeof(PH_DeployViewV1)) {
            auto& view=*reinterpret_cast<PH_DeployViewV1*>(out);
            view.count_as_main=0;
            view.direction_shape[0]=view.direction_palette[0]=0;
        }
        if (ReadField(*cfg,section,"PlaceBuilding.Extra",YR_INI_RULES,YR_INI_MAP,forms.extra))
            out->present |= 1u << 3;
        if (forms.extra) {
            if (ReadField(*cfg,section,"PlaceBuilding.OnLand",YR_INI_RULES,YR_INI_MAP,forms.land))
                out->present |= 1u << 4;
            if (ReadField(*cfg,section,"PlaceBuilding.OnWater",YR_INI_RULES,YR_INI_MAP,forms.water))
                out->present |= 1u << 5;
            if (bytes>=sizeof(PH_DeployViewV1)) {
                auto& view=*reinterpret_cast<PH_DeployViewV1*>(out);
                view.count_as_main=1;
                ReadField(*cfg,section,"PlaceBuilding.CountAsMain",YR_INI_RULES,YR_INI_MAP,view.count_as_main);
                out->present|=1u<<6;
                if (ReadField(*cfg,section,"PlaceBuilding.DirectionShape",YR_INI_RULES,YR_INI_MAP,view.direction_shape))
                    out->present|=1u<<7;
                if (ReadField(*cfg,section,"PlaceBuilding.DirectionPalette",YR_INI_RULES,YR_INI_MAP,view.direction_palette))
                    out->present|=1u<<8;
            }
        }
    }
    return out->present ? 1 : 0;
}

int32_t __cdecl fire_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_FireRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "AttackNoThreatBuildings", YR_INI_RULES, YR_INI_MAP, out->attack_no_threat_buildings)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "CylinderRangefinding", YR_INI_RULES, YR_INI_MAP, out->cylinder_rangefinding)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "AreaFire.Target", YR_INI_RULES, YR_INI_MAP, out->area_fire_target)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "ROF.RandomDelay", YR_INI_RULES, YR_INI_MAP, out->rof_random_delay)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "Burst.Delays", YR_INI_RULES, YR_INI_MAP, out->burst_delays)) out->present |= 1u << 4;
    return out->present ? 1 : 0;
}

int32_t __cdecl damage_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_DamageRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "Temporal.ApplyVersus", YR_INI_RULES, YR_INI_MAP, out->temporal_apply_versus)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "CreateAnimsOnZeroDamage", YR_INI_RULES, YR_INI_MAP, out->create_anims_on_zero_damage)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "MergeBuildingDamage", YR_INI_RULES, YR_INI_MAP, out->merge_building_damage)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "AffectsUnderground", YR_INI_RULES, YR_INI_MAP, out->affects_underground)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "DetonateOnAllMapObjects", YR_INI_RULES, YR_INI_MAP, out->detonate_on_all_map_objects)) out->present |= 1u << 4;
    if (ReadField(*cfg, section, "NoCellSpread", YR_INI_RULES, YR_INI_MAP, out->no_cell_spread)) out->present |= 1u << 5;
    if (ReadField(*cfg, section, "AffectsHarmless", YR_INI_RULES, YR_INI_MAP, out->affects_harmless)) out->present |= 1u << 6;
    return out->present ? 1 : 0;
}

int32_t __cdecl impact_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_ImpactRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "RemoveMindControl.Silent", YR_INI_RULES, YR_INI_MAP, out->remove_mind_control_silent)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "RemoveMindControl.OnVictim", YR_INI_RULES, YR_INI_MAP, out->remove_mind_control_on_victim)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "TransactMoney", YR_INI_RULES, YR_INI_MAP, out->transact_money)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "RemoveParasite", YR_INI_RULES, YR_INI_MAP, out->remove_parasite)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "RemoveDisguise", YR_INI_RULES, YR_INI_MAP, out->remove_disguise)) out->present |= 1u << 4;
    if (ReadField(*cfg, section, "BuildingSell", YR_INI_RULES, YR_INI_MAP, out->building_sell)) out->present |= 1u << 5;
    if (ReadField(*cfg, section, "VoxelScale.Factor", YR_INI_RULES, YR_INI_MAP, out->voxel_scale_factor)) out->present |= 1u << 6;
    return out->present ? 1 : 0;
}

int32_t __cdecl attachment_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_AttachmentRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "FLH", YR_INI_RULES, YR_INI_MAP, out->flh)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "IsOnTurret", YR_INI_RULES, YR_INI_MAP, out->is_on_turret)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "RespawnAtCreation", YR_INI_RULES, YR_INI_MAP, out->respawn_at_creation)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "RespawnDelay", YR_INI_RULES, YR_INI_MAP, out->respawn_delay)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "InheritCommands", YR_INI_RULES, YR_INI_MAP, out->inherit_commands)) out->present |= 1u << 4;
    if (ReadField(*cfg, section, "InheritCommands.StopCommand", YR_INI_RULES, YR_INI_MAP, out->inherit_commands_stop_command)) out->present |= 1u << 5;
    if (ReadField(*cfg, section, "InheritCommands.DeployCommand", YR_INI_RULES, YR_INI_MAP, out->inherit_commands_deploy_command)) out->present |= 1u << 6;
    return out->present ? 1 : 0;
}

int32_t __cdecl visibility_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_VisibilityRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "RadarJamHouses", YR_INI_RULES, YR_INI_MAP, out->radar_jam_houses)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "RadarInvisibleToHouse", YR_INI_RULES, YR_INI_MAP, out->radar_invisible_to_house)) out->present |= 1u << 1;
    return out->present ? 1 : 0;
}

int32_t __cdecl relation_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_RelationRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "BuildingRadioLink.SyncOwner", YR_INI_RULES, YR_INI_MAP, out->building_radio_link_sync_owner)) out->present |= 1u << 0;
    return out->present ? 1 : 0;
}

int32_t __cdecl display_options(const YR_SidebarConfigV2* cfg, const char* section, PH_DisplayOptionsV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "SelectionFlashDuration", YR_INI_RULES, YR_INI_MAP, out->selection_flash_duration)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "ShowDesignatorRange", YR_INI_RULES, YR_INI_MAP, out->show_designator_range)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "PlacementPreview", YR_INI_RULES, YR_INI_MAP, out->placement_preview)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "PlacementPreview.Translucency", YR_INI_RULES, YR_INI_MAP, out->placement_preview_translucency)) out->present |= 1u << 3;
    if (ReadField(*cfg, section, "BuildRange.Fill", YR_INI_RULES, YR_INI_MAP, out->build_range_fill)) out->present |= 1u << 4;
    if (ReadField(*cfg, section, "BuildRange.DisableYellow", YR_INI_RULES, YR_INI_MAP, out->build_range_disable_yellow)) out->present |= 1u << 5;
    if (ReadField(*cfg, section, "BuildRange.DisableRed", YR_INI_RULES, YR_INI_MAP, out->build_range_disable_red)) out->present |= 1u << 6;
    return out->present ? 1 : 0;
}

int32_t __cdecl input_options(const YR_SidebarConfigV2* cfg, const char* section, PH_InputOptionsV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "ScrollSidebarStripInTactical", YR_INI_PLAYER, YR_INI_PLAYER, out->scroll_sidebar_strip_in_tactical)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "ScrollSidebarStripWhenHoldAlt", YR_INI_PLAYER, YR_INI_PLAYER, out->hold_alt)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "ScrollSidebarStripWhenHoldCtrl", YR_INI_PLAYER, YR_INI_PLAYER, out->hold_ctrl)) out->present |= 1u << 2;
    if (ReadField(*cfg, section, "ScrollSidebarStripWhenHoldShift", YR_INI_PLAYER, YR_INI_PLAYER, out->hold_shift)) out->present |= 1u << 3;
    if (ReadField(*cfg, "GlobalControls", "SelectCapturedKeyEnabled", YR_INI_RULES, YR_INI_MAP, out->select_captured)) out->present |= 1u << 4;
    if (ReadField(*cfg, "GlobalControls", "AllowSwitchNoMoveCommand", YR_INI_RULES, YR_INI_MAP, out->switch_no_move)) out->present |= 1u << 5;
    if (bytes>=sizeof(PH_InputFiltersV1)) {
        auto& filters=*reinterpret_cast<PH_InputFiltersV1*>(out);
        filters.box=filters.deploy=1;
        filters.buildings=0;
        if (ReadField(*cfg,"General","BuildingTypeSelectable",YR_INI_RULES,YR_INI_MAP,filters.buildings)) out->present|=256;
        if (ReadField(*cfg,section,"PrioritySelectionFiltering",YR_INI_PLAYER,YR_INI_PLAYER,filters.box)) out->present|=64;
        if (ReadField(*cfg,section,"PriorityDeployFiltering",YR_INI_PLAYER,YR_INI_PLAYER,filters.deploy)) out->present|=128;
    }
    return out->present ? 1 : 0;
}

int32_t __cdecl entry_style(const YR_SidebarConfigV2* cfg, const char* section, PH_EntryStyleV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "UniqueTechno", YR_INI_RULES, YR_INI_MAP, out->unique_techno)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "LowSelectionPriority", YR_INI_RULES, YR_INI_MAP, out->low_selection_priority)) out->present |= 1u << 1;
    if (bytes>=sizeof(PH_EntryFiltersV1)) {
        auto& filters=*reinterpret_cast<PH_EntryFiltersV1*>(out);
        filters.low_deploy=filters.high_deploy=0;
        filters.forbid[0]=0;
        if (ReadField(*cfg,section,"LowDeployPriority",YR_INI_RULES,YR_INI_MAP,filters.low_deploy)) out->present|=4;
        if (ReadField(*cfg,section,"HighDeployPriority",YR_INI_RULES,YR_INI_MAP,filters.high_deploy)) out->present|=8;
        if (ReadField(*cfg,section,"DeployForbidTypes",YR_INI_RULES,YR_INI_MAP,filters.forbid)) out->present|=16;
    }
    if (bytes>=sizeof(PH_EntryCameoV1)) {
        auto& cameo=*reinterpret_cast<PH_EntryCameoV1*>(out);
        cameo.always_exist=0;cameo.should_count=UINT32_MAX;cameo.statistics=0;
        cameo.override_types[0]=cameo.count_types[0]=cameo.count_water_types[0]=0;
        ReadField(*cfg,"AudioVisual","Cameo.AlwaysExist",YR_INI_RULES,YR_INI_MAP,cameo.always_exist);
        ReadField(*cfg,section,"Cameo.AlwaysExist",YR_INI_RULES,YR_INI_MAP,cameo.always_exist);
        ReadField(*cfg,section,"Cameo.ShouldCount",YR_INI_RULES,YR_INI_MAP,cameo.should_count);
        ReadField(*cfg,"Phobos","ShowBuildingStatistics",YR_INI_PLAYER,YR_INI_PLAYER,cameo.statistics);
        ReadField(*cfg,section,"Cameo.OverrideTechnos",YR_INI_RULES,YR_INI_MAP,cameo.override_types);
        // Alternative foundation forms are counted when the main form is not credited.
        int32_t extra=0,main=1;
        ReadField(*cfg,section,"PlaceBuilding.Extra",YR_INI_RULES,YR_INI_MAP,extra);
        ReadField(*cfg,section,"PlaceBuilding.CountAsMain",YR_INI_RULES,YR_INI_MAP,main);
        if (extra && !main) {
            ReadField(*cfg,section,"PlaceBuilding.OnLand",YR_INI_RULES,YR_INI_MAP,cameo.count_types);
            ReadField(*cfg,section,"PlaceBuilding.OnWater",YR_INI_RULES,YR_INI_MAP,cameo.count_water_types);
        }
        out->present|=32;
    }
    return out->present ? 1 : 0;
}
} // namespace PhobosRules
