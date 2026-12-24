// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phobos_rule_views.h"

namespace PhobosRules {
bool pursuit(const YR_SidebarConfigV2&,const char*,uint32_t&);
int32_t __cdecl trigger_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_TriggerRulesV1* out, uint32_t bytes);
int32_t __cdecl bind_defense(const YR_SidebarConfigV2* cfg, const char* section, PH_BindDefenseV1* out, uint32_t bytes);
int32_t __cdecl combat_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_CombatRulesV1* out, uint32_t bytes);
int32_t __cdecl life_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_LifeRulesV1* out, uint32_t bytes);
int32_t __cdecl movement_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_MovementRulesV1* out, uint32_t bytes);
int32_t __cdecl transport_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_TransportRulesV1* out, uint32_t bytes);
int32_t __cdecl mount_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_MountRulesV1* out, uint32_t bytes);
int32_t __cdecl spawn_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_SpawnRulesV1* out, uint32_t bytes);
int32_t __cdecl facility_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_FacilityRulesV1* out, uint32_t bytes);
int32_t __cdecl factory_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_FactoryRulesV1* out, uint32_t bytes);
int32_t __cdecl placement_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_PlacementRulesV1* out, uint32_t bytes);
int32_t __cdecl fire_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_FireRulesV1* out, uint32_t bytes);
int32_t __cdecl damage_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_DamageRulesV1* out, uint32_t bytes);
int32_t __cdecl impact_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_ImpactRulesV1* out, uint32_t bytes);
int32_t __cdecl attachment_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_AttachmentRulesV1* out, uint32_t bytes);
int32_t __cdecl visibility_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_VisibilityRulesV1* out, uint32_t bytes);
int32_t __cdecl relation_rules(const YR_SidebarConfigV2* cfg, const char* section, PH_RelationRulesV1* out, uint32_t bytes);
int32_t __cdecl display_options(const YR_SidebarConfigV2* cfg, const char* section, PH_DisplayOptionsV1* out, uint32_t bytes);
int32_t __cdecl input_options(const YR_SidebarConfigV2* cfg, const char* section, PH_InputOptionsV1* out, uint32_t bytes);
int32_t __cdecl entry_style(const YR_SidebarConfigV2* cfg, const char* section, PH_EntryStyleV1* out, uint32_t bytes);
}
