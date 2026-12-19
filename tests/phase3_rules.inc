// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phase3_rules_api.h"
#include <cstdio>
#include <cstring>
#include <cstddef>

struct Phase3RuleTables {
    const YR_ProjectileRulesV1* dataProjectileRules{};
    const YR_SuperRulesV1* dataSuperRules{};
    const YR_WorldRulesV1* dataWorldRules{};
    const YR_AIPlanningV1* dataAIPlanning{};
    const YR_ArtRulesV1* dataArtRules{};
    void Store(const char* name, const void* table, uint32_t bytes) {
        if (!std::strcmp(name,YR_PROJECTILE_RULES_SERVICE) && bytes >= sizeof(YR_ProjectileRulesV1))
            dataProjectileRules = static_cast<const YR_ProjectileRulesV1*>(table);
        if (!std::strcmp(name,YR_SUPER_RULES_SERVICE) && bytes >= sizeof(YR_SuperRulesV1))
            dataSuperRules = static_cast<const YR_SuperRulesV1*>(table);
        if (!std::strcmp(name,YR_WORLD_RULES_SERVICE) && bytes >= sizeof(YR_WorldRulesV1))
            dataWorldRules = static_cast<const YR_WorldRulesV1*>(table);
        if (!std::strcmp(name,YR_AI_PLANNING_SERVICE) && bytes >= sizeof(YR_AIPlanningV1))
            dataAIPlanning = static_cast<const YR_AIPlanningV1*>(table);
        if (!std::strcmp(name,YR_ART_RULES_SERVICE) && bytes >= sizeof(YR_ArtRulesV1))
            dataArtRules = static_cast<const YR_ArtRulesV1*>(table);
    }
    const void* FindService(const char* name, uint32_t version, uint32_t bytes) {
        if (version != 1) return nullptr;
        if (!std::strcmp(name,YR_PROJECTILE_RULES_SERVICE) && bytes <= sizeof(YR_ProjectileRulesV1)) return dataProjectileRules;
        if (!std::strcmp(name,YR_SUPER_RULES_SERVICE) && bytes <= sizeof(YR_SuperRulesV1)) return dataSuperRules;
        if (!std::strcmp(name,YR_WORLD_RULES_SERVICE) && bytes <= sizeof(YR_WorldRulesV1)) return dataWorldRules;
        if (!std::strcmp(name,YR_AI_PLANNING_SERVICE) && bytes <= sizeof(YR_AIPlanningV1)) return dataAIPlanning;
        if (!std::strcmp(name,YR_ART_RULES_SERVICE) && bytes <= sizeof(YR_ArtRulesV1)) return dataArtRules;
        return nullptr;
    }
};

namespace Phase3Test {
struct Ini {
    uint32_t layer;
    const char* section;
    const char* key;
    const char* value;
    const char* map;
};
inline int32_t __cdecl Has(void* context, uint32_t layer, const char* section, const char* key) {
    const auto& f = *static_cast<const Ini*>(context);
    return !std::strcmp(section,f.section) && !std::strcmp(key,f.key)
        && (layer == YR_INI_MAP ? f.map != nullptr : layer == f.layer);
}
inline int32_t __cdecl Read(void* context, uint32_t layer, const char* section, const char* key,
                            char* text, uint32_t size) {
    const auto& f = *static_cast<const Ini*>(context);
    if (!Has(context,layer,section,key)) return 0;
    return std::snprintf(text,size,"%s",layer == YR_INI_MAP ? f.map : f.value);
}
struct KillIni {
    Ini fields[4]{{YR_INI_RULES,"Type","LimboKill.IDs","4,4,5,6",nullptr},
        {YR_INI_RULES,"Type","LimboKill.Counts","0,8,1",nullptr},
        {YR_INI_RULES,"Type","LimboKill.Affected","Enemies",nullptr},
        {YR_INI_RULES,"Type","LimboKill.AffectsHouse","Team",nullptr}};
    static int32_t __cdecl HasKey(void* raw,uint32_t layer,const char* section,const char* key) {
        for (auto& field:static_cast<KillIni*>(raw)->fields)
            if (Has(&field,layer,section,key)) return 1;
        return 0;
    }
    static int32_t __cdecl ReadKey(void* raw,uint32_t layer,const char* section,const char* key,char* text,uint32_t size) {
        for (auto& field:static_cast<KillIni*>(raw)->fields)
            if (Has(&field,layer,section,key)) return Read(&field,layer,section,key,text,size);
        return 0;
    }
};
}

template<class Game, class CheckFn>
void CheckPhase3Rules(Game& game, CheckFn check) {
    Phase3Test::Ini f{};
    const YR_SidebarConfigV2 cfg{nullptr,&f,Phase3Test::Read,nullptr};
    YR_RuleSourceV1 s{sizeof(s),&cfg,Phase3Test::Has,"Type","Image"};
    const auto* apiProjectileRules = static_cast<const YR_ProjectileRulesV1*>(
        game.FindService(YR_PROJECTILE_RULES_SERVICE,1,sizeof(YR_ProjectileRulesV1)));
    check(apiProjectileRules && apiProjectileRules->struct_size >= sizeof(*apiProjectileRules) &&
        apiProjectileRules->semantics == 1, "ProjectileRules table");
    {
        f = {YR_INI_RULES,"Type","Gravity","125%",nullptr};
        YR_TrajectoryDataV1 out{};
        const auto fn = apiProjectileRules->trajectory;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_TRAJECTORY_GRAVITY
              && out.gravity == 1.25, "trajectory typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "trajectory short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_TRAJECTORY_GRAVITY, "trajectory explicit empty");

        f.map = "2.5";
        check(fn(&s,&out,sizeof(out)) && out.gravity == 2.5, "map beats rules");
        f.map = "nan";
        check(!fn(&s,&out,sizeof(out)) && out.gravity == 2.5, "invalid map leaves output intact");
        s.struct_size--;
        check(!fn(&s,&out,sizeof(out)), "short input");
        ++s.struct_size;
    }
    {
        f = {YR_INI_RULES,"Type","LifeDuration","17",nullptr};
        YR_ProjectilePayloadDataV1 out{};
        const auto fn = apiProjectileRules->payload;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_PAYLOAD_LIFETIME
              && out.lifetime == 17, "payload typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "payload short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_PAYLOAD_LIFETIME, "payload explicit empty");
        f = {YR_INI_RULES,"Type","AAOnly","yes",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_PAYLOAD_AA_ONLY,"AA-only projectile");
        f.map="no";
        check(!fn(&s,&out,sizeof(out)),"map disables AA-only");
    }
    const auto* apiSuperRules = static_cast<const YR_SuperRulesV1*>(
        game.FindService(YR_SUPER_RULES_SERVICE,1,sizeof(YR_SuperRulesV1)));
    check(apiSuperRules && apiSuperRules->struct_size >= sizeof(*apiSuperRules) &&
        apiSuperRules->semantics == 1, "SuperRules table");
    {
        constexpr auto oldSize=offsetof(YR_SuperRulesV1,limbo_kill);
        check(game.FindService(YR_SUPER_RULES_SERVICE,1,uint32_t(oldSize))==apiSuperRules,
            "legacy super table prefix remains available");
        Phase3Test::KillIni ini;
        const YR_SidebarConfigV2 killCfg{nullptr,&ini,Phase3Test::KillIni::ReadKey,nullptr};
        const YR_RuleSourceV1 source{sizeof(source),&killCfg,Phase3Test::KillIni::HasKey,"Type",nullptr};
        YR_LimboKillDataV1 out{};
        const auto fn=apiSuperRules->limbo_kill;
        check(fn && fn(&source,&out,sizeof(out)) && out.present && out.count==3 && out.affects_house==3 &&
            out.groups[0]==4 && !out.amounts[0] && out.groups[1]==5 && out.amounts[1]==1 &&
            out.groups[2]==6 && out.amounts[2]==INT32_MAX,"kill first ID wins and missing counts are unlimited");
        check(!fn(&source,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) &&
            !fn(&source,nullptr,sizeof(out)) && out.count==3,"kill rejects short output without mutation");
        ini.fields[3].map="";
        check(fn(&source,&out,sizeof(out)) && out.affects_house==4,"empty new map field falls back to deprecated alias");
        ini.fields[2].value="";
        check(fn(&source,&out,sizeof(out)) && out.affects_house==1,"kill defaults to owner");
        ini.fields[3].map="Ally, Enemy";
        check(fn(&source,&out,sizeof(out)) && out.affects_house==6,"kill parses combined house aliases");
        ini.fields[3].map="Neutral";
        check(fn(&source,&out,sizeof(out)) && out.affects_house==8,"neutral flag remains distinct");
        ini.fields[3].map="All";
        check(fn(&source,&out,sizeof(out)) && out.affects_house==15,"all includes neutral");
        ini.fields[3].map="None";
        check(fn(&source,&out,sizeof(out)) && !out.affects_house,"kill supports explicit none");
        ini.fields[0].map="";
        check(!fn(&source,&out,sizeof(out)) && out.count==3,"empty map IDs disable baseline");
        ini.fields[0].map="4,broken";
        check(!fn(&source,&out,sizeof(out)),"malformed kill IDs rejected atomically");
        ini.fields[0].map=nullptr;
        ini.fields[1].map="1,,2";
        check(!fn(&source,&out,sizeof(out)),"malformed kill counts rejected atomically");
        ini.fields[1].map="-1,0";
        check(fn(&source,&out,sizeof(out)) && out.amounts[0]==INT32_MAX && out.amounts[1]==INT32_MAX,
            "negative counts match legacy unlimited selection; duplicate positions consume counts");
        ini.fields[1].map="";
        check(fn(&source,&out,sizeof(out)) && out.amounts[0]==INT32_MAX && out.amounts[1]==INT32_MAX,
            "empty map counts default independently to unlimited");
        ini.fields[0].map="0";
        check(fn(&source,&out,sizeof(out)) && out.count==1 && out.groups[0]==0,"kill supports the default limbo group");
        ini.fields[0].map="2147483648";
        check(!fn(&source,&out,sizeof(out)) && out.count==1,"overflowing group ID leaves output unchanged");
        ini.fields[0].map=nullptr;
        char oversized[1100];
        std::memset(oversized,'1',sizeof(oversized)-1); oversized[sizeof(oversized)-1]=0;
        ini.fields[1].map=oversized;
        check(!fn(&source,&out,sizeof(out)),"truncated counts cannot become unlimited revocation");
    }
    {
        f = {YR_INI_RULES,"Type","LimboDelivery.Types","Alpha,Beta",nullptr};
        YR_SuperDeliveryDataV1 out{};
        const auto fn = apiSuperRules->delivery;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_DELIVERY_TYPES
              && out.types [6] == 'B', "delivery typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "delivery short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_DELIVERY_TYPES, "delivery explicit empty");
    }
    const auto* apiWorldRules = static_cast<const YR_WorldRulesV1*>(
        game.FindService(YR_WORLD_RULES_SERVICE,1,sizeof(YR_WorldRulesV1)));
    check(apiWorldRules && apiWorldRules->struct_size >= sizeof(*apiWorldRules) &&
        apiWorldRules->semantics == 1, "WorldRules table");
    {
        f = {YR_INI_RULES,"General","KeepAlive.Buildings","yes",nullptr};
        YR_ScenarioRulesDataV1 out{};
        const auto fn = apiWorldRules->scenario;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_SCENARIO_KEEP_BUILDINGS
              && out.keep_buildings == 1, "scenario typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "scenario short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_SCENARIO_KEEP_BUILDINGS, "scenario explicit empty");
    }
    {
        f = {YR_INI_RULES,"Type","MinimapColor","10, 32, 255",nullptr};
        YR_TerrainRulesDataV1 out{};
        const auto fn = apiWorldRules->terrain;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_TERRAIN_RADAR
              && out.radar [2] == 255, "terrain typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "terrain short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_TERRAIN_RADAR, "terrain explicit empty");
        f = {YR_INI_RULES,"Type","DestroyAnim","TREE1,TREE2",nullptr};
        check(fn(&s,&out,sizeof(out)) && !std::strcmp(out.destroy_anim,"TREE1,TREE2"),
              "terrain animation list");
        f.value = "TREE1,,TREE3";
        check(!fn(&s,&out,sizeof(out)), "reject malformed animation list");
    }
    {
        f = {YR_INI_ART,"Image","ZAdjust","17",nullptr};
        YR_OverlayRulesDataV1 out{};
        const auto fn = apiWorldRules->overlay;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_OVERLAY_Z_ADJUST
              && out.z_adjust == 17, "overlay typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "overlay short output and missing context");
    }
    const auto* apiAIPlanning = static_cast<const YR_AIPlanningV1*>(
        game.FindService(YR_AI_PLANNING_SERVICE,1,sizeof(YR_AIPlanningV1)));
    check(apiAIPlanning && apiAIPlanning->struct_size >= sizeof(*apiAIPlanning) &&
        apiAIPlanning->semantics == 1, "AIPlanning table");
    {
        f = {YR_INI_RULES,"AI","AI.BuildingPlanner","yes",nullptr};
        YR_BaseRulesDataV1 out{};
        const auto fn = apiAIPlanning->base_rules;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_BASE_RULES_PLANNER
              && out.planner == 1, "base_rules typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "base_rules short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_BASE_RULES_PLANNER, "base_rules explicit empty");
        YR_BaseSiegeRulesV1 siege{};
        f={YR_INI_RULES,"AI","AI.Strategy.SellHealthPercent","250",nullptr};
        check(!fn(&s,&out,sizeof(out)) && fn(&s,&siege.base,sizeof(siege)) &&
            siege.base.present==YR_BASE_RULES_SELL_HEALTH && siege.sell_health_percent==100,
            "siege threshold needs full compatible output");
        f={YR_INI_RULES,"AI","AI.System.Mode","Assisted",nullptr};
        check(fn(&s,&siege.base,sizeof(siege)) && siege.assisted && !siege.sell_health_percent,
            "assisted mode requires explicit health threshold");
        f={YR_INI_RULES,"AI","AI.System.Mode","  aSSISTED  ",nullptr};
        check(fn(&s,&siege.base,sizeof(siege)) && siege.base.present==YR_BASE_RULES_ASSISTED && siege.assisted,
            "assisted mode accepts mixed case and surrounding spaces");
        f={YR_INI_RULES,"AI","AI.System.Mode","Classic",nullptr};
        check(!fn(&s,&siege.base,sizeof(siege)),"classic mode does not enable siege response");
    }
    {
        f = {YR_INI_RULES,"AI","AI.System.Arbitration.CandidateBudget","17",nullptr};
        YR_TaskBudgetDataV1 out{};
        const auto fn = apiAIPlanning->task_budget;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_TASK_BUDGET_CANDIDATES
              && out.candidates == 17, "task_budget typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "task_budget short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_TASK_BUDGET_CANDIDATES, "task_budget explicit empty");

        f.map = "999";
        check(fn(&s,&out,sizeof(out)) && out.candidates == 96, "arbitration budget bounded");
    }
    {
        f = {YR_INI_RULES,"AI","AI.System.Support","yes",nullptr};
        YR_SupportRulesDataV1 out{};
        const auto fn = apiAIPlanning->support_rules;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_SUPPORT_RULES_SUPPORT
              && out.support == 1, "support_rules typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "support_rules short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_SUPPORT_RULES_SUPPORT, "support_rules explicit empty");
    }
    const auto* apiArtRules = static_cast<const YR_ArtRulesV1*>(
        game.FindService(YR_ART_RULES_SERVICE,1,sizeof(YR_ArtRulesV1)));
    check(apiArtRules && apiArtRules->struct_size >= sizeof(*apiArtRules) &&
        apiArtRules->semantics == 1, "ArtRules table");
    {
        f = {YR_INI_ART,"Image","SHP.Scale","125%",nullptr};
        YR_TechnoArtDataV1 out{};
        const auto fn = apiArtRules->type_art;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_TYPE_ART_SHP_SCALE
              && out.shp_scale == 1.25, "type_art typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "type_art short output and missing context");
    }
    {
        f = {YR_INI_ART,"Image","XDrawOffset","17",nullptr};
        YR_AnimationRulesDataV1 out{};
        const auto fn = apiArtRules->animation;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_ANIMATION_X_OFFSET
              && out.x_offset == 17, "animation typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "animation short output and missing context");
    }
    {
        f = {YR_INI_RULES,"Type","AdjustTargetCoordsOnRotation","yes",nullptr};
        YR_ParticleRulesDataV1 out{};
        const auto fn = apiArtRules->particle;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_PARTICLE_ADJUST_ROTATION
              && out.adjust_rotation == 1, "particle typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "particle short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_PARTICLE_ADJUST_ROTATION, "particle explicit empty");
    }
    {
        f = {YR_INI_RULES,"Type","DiskLaser.Radius","125%",nullptr};
        YR_BeamRulesDataV1 out{};
        const auto fn = apiArtRules->beam;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_BEAM_RADIUS
              && out.radius == 1.25, "beam typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "beam short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_BEAM_RADIUS, "beam explicit empty");
        f = {YR_INI_RULES,"Type","LaserPositionUpdate","firer",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.present == YR_BEAM_LASER_UPDATE &&
              !std::strcmp(out.laser_update,"firer"), "beam follow enum");
        f = {YR_INI_RULES,"Type","Anim.Update","yes",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BEAM_ANIM_UPDATE,"weapon firing animation");
        f = {YR_INI_RULES,"AudioVisual","FiringAnim.Update","yes",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BEAM_ANIM_UPDATE,"global firing animation");

    }
    {
        f = {YR_INI_RULES,"Type","VoicePickup","Alpha",nullptr};
        YR_AudioRulesDataV1 out{};
        const auto fn = apiArtRules->audio;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_AUDIO_PICKUP
              && out.pickup [0] == 'A', "audio typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "audio short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_AUDIO_PICKUP, "audio explicit empty");
    }
    {
        f = {YR_INI_PLAYER,"Phobos.Weather","Rain","yes",nullptr};
        YR_SceneRulesDataV1 out{};
        const auto fn = apiArtRules->scene;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_SCENE_RAIN
              && out.rain == 1, "scene typed binding");
        check(!fn(&s,&out,sizeof(out)-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
              "scene short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_SCENE_RAIN, "scene explicit empty");
    }
}
