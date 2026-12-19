// SPDX-License-Identifier: GPL-3.0-or-later
#include "rule_views.h"
#include <charconv>
#include <cstddef>
#include "phase3_rule_text.h"
#include <cstring>
#include <limits>
#include <type_traits>

namespace PhobosRules {
namespace {
bool IniParseInt32(const char* first, const char* last,
                   int32_t& result) noexcept
{
    if (first == last) {
        return false;
    }

    bool negative = false;
    if (*first == '+' || *first == '-') {
        negative = *first == '-';
        if (++first == last) {
            return false;
        }
    }

    int base = 10;
    if (*first == '$') {
        base = 16;
        ++first;
    } else if (last[-1] == 'h' || last[-1] == 'H') {
        base = 16;
        --last;
    }

    if (first == last) {
        return false;
    }

    uint32_t magnitude = 0;
    const auto parsed = std::from_chars(first, last, magnitude, base);
    if (parsed.ec != std::errc{} || parsed.ptr != last) {
        return false;
    }

    constexpr uint32_t positiveLimit =
        static_cast<uint32_t>((std::numeric_limits<int32_t>::max)());
    constexpr uint32_t negativeLimit = positiveLimit + uint32_t{1};

    if (negative) {
        if (magnitude > negativeLimit) {
            return false;
        }
        result = magnitude == negativeLimit
            ? (std::numeric_limits<int32_t>::min)()
            : -static_cast<int32_t>(magnitude);
    } else {
        if (magnitude > positiveLimit) {
            return false;
        }
        result = static_cast<int32_t>(magnitude);
    }
    return true;
}

template<class T>
bool ReadField(const YR_SidebarConfigV2& cfg,const char* section,const char* key,
               uint32_t first,uint32_t last,T& target)
{
    // Rules binding only. A malformed override must not destroy a valid default.
    const auto layer = [&](uint32_t source) {
        char buffer[std::is_array_v<T> ? sizeof(T)+2 : 80]{};
        const int32_t count=cfg.read(cfg.context,source,section,key,buffer,sizeof(buffer));
        if (count<=0 || count>=int32_t(sizeof(buffer)-1) || buffer[count] ||
            std::memchr(buffer,0,count)) return false;
        const auto token=Text::trim({buffer,static_cast<size_t>(count)});
        if constexpr (std::is_array_v<T>) {
            return Text::ParseName(token,target);
        } else if constexpr (std::is_same_v<T,uint32_t>) {
            int32_t flag=0;
            if (!Text::ParseBool(token,flag)) return false;
            target=static_cast<uint32_t>(flag);
            return true;
        } else if constexpr (std::is_same_v<T,int32_t>) {
            return IniParseInt32(token.data(),token.data()+token.size(),target);
        } else {
            return Text::ParseReal(token,target);
        }
    };
    const bool valid=layer(first);
    return (last!=first && layer(last)) || valid;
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

int32_t __cdecl movement_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_MovementRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "DamagedSpeed", YR_INI_RULES, YR_INI_MAP, out->damaged_speed)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "ApproachTarget.PursuitTarget", YR_INI_RULES, YR_INI_MAP, out->approach_target_pursuit_target)) out->present |= 1u << 1;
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
    return out->present ? 1 : 0;
}

int32_t __cdecl factory_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_FactoryRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "BarracksExitCell", YR_INI_RULES, YR_INI_MAP, out->barracks_exit_cell)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "ExcludeFromMultipleFactoryBonus", YR_INI_RULES, YR_INI_MAP, out->exclude_from_multiple_factory_bonus)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "FactoryPlant.MaxCount", YR_INI_RULES, YR_INI_MAP, out->factory_plant_max_count)) out->present |= 1u << 2;
    return out->present ? 1 : 0;
}

int32_t __cdecl placement_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_PlacementRulesV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "CanBeBuiltOn", YR_INI_RULES, YR_INI_MAP, out->can_be_built_on)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "ExtraBaseNormal", YR_INI_RULES, YR_INI_MAP, out->extra_base_normal)) out->present |= 1u << 1;
    if (ReadField(*cfg, section, "ExtraBaseForAllyBuilding", YR_INI_RULES, YR_INI_MAP, out->extra_base_for_ally_building)) out->present |= 1u << 2;
    if (bytes >= sizeof(PH_DeployFormsV1)) {
        auto& forms=*reinterpret_cast<PH_DeployFormsV1*>(out);
        forms.land[0]=forms.water[0]=0;
        forms.extra=0;
        if (ReadField(*cfg,section,"PlaceBuilding.Extra",YR_INI_RULES,YR_INI_MAP,forms.extra))
            out->present |= 1u << 3;
        if (forms.extra) {
            if (ReadField(*cfg,section,"PlaceBuilding.OnLand",YR_INI_RULES,YR_INI_MAP,forms.land))
                out->present |= 1u << 4;
            if (ReadField(*cfg,section,"PlaceBuilding.OnWater",YR_INI_RULES,YR_INI_MAP,forms.water))
                out->present |= 1u << 5;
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
    return out->present ? 1 : 0;
}

int32_t __cdecl entry_style(const YR_SidebarConfigV2* cfg, const char* section, PH_EntryStyleV1* out, uint32_t bytes)
{
    if (!cfg || !cfg->read || !section || !*section || !out || bytes < sizeof(*out)) return -1;
    *out = {};
    if (ReadField(*cfg, section, "UniqueTechno", YR_INI_RULES, YR_INI_MAP, out->unique_techno)) out->present |= 1u << 0;
    if (ReadField(*cfg, section, "LowSelectionPriority", YR_INI_RULES, YR_INI_MAP, out->low_selection_priority)) out->present |= 1u << 1;
    return out->present ? 1 : 0;
}
} // namespace PhobosRules
