// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phase3_rules_api.h"
#include "yrpp_b2_plans.h"
#include <cstdio>
#include <cstring>
#include <cstddef>

#include "chrono_pair.inc"
#include "ai_routes.inc"
#include "income_notice.inc"
#include "map_parameters.inc"
#include "team_decisions.inc"
struct Phase3RuleTables {
    const YR_ProjectileRulesV1* dataProjectileRules{};
    const YR_SuperRulesV1* dataSuperRules{};
    uint32_t superSize{};
    const YR_WorldRulesV1* dataWorldRules{};
    const YR_TeamPlansV1* routes{};
    uint32_t worldSize{};
    const YR_AIPlanningV1* dataAIPlanning{};
    const YR_ArtRulesV1* dataArtRules{};
    void Store(const char* name, const void* table, uint32_t bytes) {
        if (!std::strcmp(name,YR_PROJECTILE_RULES_SERVICE) && bytes >= sizeof(YR_ProjectileRulesV1))
            dataProjectileRules = static_cast<const YR_ProjectileRulesV1*>(table);
        if (!std::strcmp(name,YR_SUPER_RULES_SERVICE) && bytes >= sizeof(YR_SuperRulesV1))
        {
            dataSuperRules = static_cast<const YR_SuperRulesV1*>(table);
            superSize=bytes;
        }
        if (!std::strcmp(name,YR_WORLD_RULES_SERVICE) && bytes >= sizeof(YR_WorldRulesV1))
            {dataWorldRules = static_cast<const YR_WorldRulesV1*>(table);worldSize=bytes;}
        if (!std::strcmp(name,YR_AI_ROUTES_SERVICE) && bytes==sizeof(YR_TeamPlansV1))
            routes=static_cast<const YR_TeamPlansV1*>(table);
        if (!std::strcmp(name,YR_AI_PLANNING_SERVICE) && bytes >= sizeof(YR_AIPlanningV1))
            dataAIPlanning = static_cast<const YR_AIPlanningV1*>(table);
        if (!std::strcmp(name,YR_ART_RULES_SERVICE) && bytes >= sizeof(YR_ArtRulesV1))
            dataArtRules = static_cast<const YR_ArtRulesV1*>(table);
    }
    const void* FindService(const char* name, uint32_t version, uint32_t bytes) {
        if (version != 1) return nullptr;
        if (!std::strcmp(name,YR_PROJECTILE_RULES_SERVICE) && bytes <= sizeof(YR_ProjectileRulesV1)) return dataProjectileRules;
        if (!std::strcmp(name,YR_SUPER_RULES_SERVICE) && bytes <= superSize) return dataSuperRules;
        if (!std::strcmp(name,YR_WORLD_RULES_SERVICE) && bytes <= worldSize) return dataWorldRules;
        if (!std::strcmp(name,YR_AI_ROUTES_SERVICE) && bytes<=sizeof(YR_TeamPlansV1)) return routes;
        if (!std::strcmp(name,YR_AI_PLANNING_SERVICE) && dataAIPlanning && bytes <= dataAIPlanning->struct_size) return dataAIPlanning;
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
    const auto* routes=static_cast<const YR_TeamPlansV1*>(game.FindService(YR_AI_ROUTES_SERVICE,1,sizeof(YR_TeamPlansV1)));
    check(routes && routes->base.base.struct_size==sizeof(*routes) && routes->base.base.semantics==1 &&
        !game.FindService(YR_AI_PLANNING_SERVICE,1,sizeof(YR_AIPlansV1)) &&
        !game.FindService(YR_AI_ROUTES_SERVICE,1,sizeof(*routes)+1) &&
        !game.FindService(YR_AI_ROUTES_SERVICE,2,sizeof(*routes)),"separate route and placement services");
    CheckIncomeNotice(check);
    CheckMapParameters(check);
    CheckTeamDecisions(check);
    CheckChronoPair(routes->chrono,check);
    CheckAIExpansion(routes->base,check);
    CheckAITeamPolicy(*routes,check);
    CheckAIGates(*routes,check);
    CheckAIRoutes(routes->base,check);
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
        f.map="yes";f.value="no";
        check(fn(&s,&out,sizeof(out)) && out.present==YR_PAYLOAD_AA_ONLY,"D107 local rule opts in");
        out.present=17;
        check(!fn(&s,&out,sizeof(out)-1) && out.present==17,"D107 short output untouched");
    }
    const auto* apiSuperRules = static_cast<const YR_SuperRulesV1*>(
        game.FindService(YR_SUPER_RULES_SERVICE,1,sizeof(YR_SuperRulesV1)));
    check(apiSuperRules && apiSuperRules->struct_size >= sizeof(*apiSuperRules) &&
        apiSuperRules->semantics == 1, "SuperRules table");
    {
        const auto* plans=static_cast<const YR_SuperPlansV1*>(
            game.FindService(YR_SUPER_RULES_SERVICE,1,sizeof(YR_SuperPlansV1)));
        check(plans && &plans->base==apiSuperRules && plans->base.struct_size==sizeof(*plans) &&
              plans->tab && plans->weeds && !game.FindService(YR_SUPER_RULES_SERVICE,1,sizeof(*plans)+1),
              "super plan full extent");
        f={YR_INI_RULES,"Type","TabIndex","3","0"};
        int tab=-1;
        check(plans->tab(&s,&tab) && tab==0,"map overrides super tab");
        f.map=nullptr;
        check(plans->tab(&s,&tab) && tab==3,"super tab from rules");
        f.map="4";
        check(plans->tab(&s,&tab) && tab==1,"invalid super tab defaults to one");
        Phase3Test::Ini second{YR_INI_RULES,"Other","TabIndex","2",nullptr};
        auto cfg2=cfg;
        cfg2.context=&second;
        auto other=s;
        other.config=&cfg2;
        other.section=second.section;
        f.map="0";
        check(plans->tab(&other,&tab) && tab==2 && plans->tab(&s,&tab) && tab==0 &&
              plans->tab(&other,&tab) && tab==2,"independent super tab sources");
        second.map="";
        check(plans->tab(&other,&tab) && tab==1,"explicit empty clears previous tab");
        second.map="-1";
        check(plans->tab(&other,&tab) && tab==1,"negative super tab");
        second.map=nullptr;
        second.key="Other";
        check(plans->tab(&other,&tab) && tab==1,"missing tab on next bind");
        --other.struct_size;
        tab=71;
        check(!plans->tab(&other,&tab) && !plans->tab(&s,nullptr) && tab==71,
              "short super tab source leaves output alone");
        other=s;
        other.has=[](void*,uint32_t,const char*,const char*)->int32_t {return -1;};
        check(!plans->tab(&other,&tab) && tab==71,"tab lookup failure falls back");
        other=s;
        other.config=&cfg2;
        cfg2.read=[](void*,uint32_t,const char*,const char*,char*,uint32_t n)->int32_t {
            return int32_t(n-1);
        };
        check(!plans->tab(&other,&tab) && tab==71,"truncated super tab leaves output alone");
        f={YR_INI_RULES,"Type","UseWeeds","yes",nullptr};
        YR_SuperDeliveryDataV1 rule{};
        YR_WeedPlanV1 p{sizeof(p)};
        check(plans->base.delivery(&s,&rule,sizeof(rule)) && plans->weeds(&s,&rule,120,&p) &&
              p.amount==120 && !p.storage_timer && p.threshold==.9 && p.near_frames==15 &&
              p.far_frames==915,"weed plan defaults and capacity");
        rule.present|=YR_DELIVERY_AMOUNT|YR_DELIVERY_STORAGE_TIMER|YR_DELIVERY_READINESS;
        rule.amount=42;rule.storage_timer=1;rule.readiness=.75;
        check(plans->weeds(&s,&rule,0,&p) && p.amount==42 && p.storage_timer==1 &&
              p.threshold==.75,"explicit weed plan");
        rule.readiness=1.1;
        check(!plans->weeds(&s,&rule,120,&p) && p.threshold==.75,"invalid threshold atomic");
        rule.readiness=0;rule.use_weeds=0;
        check(!plans->weeds(&s,&rule,120,&p),"disabled weed plan");
        rule.use_weeds=1;--p.struct_size;
        check(!plans->weeds(&s,&rule,120,&p) && p.threshold==.75,"short weed output");
    }
    {
        constexpr auto oldSize=offsetof(YR_SuperRulesV1,limbo_kill);
        check(game.FindService(YR_SUPER_RULES_SERVICE,1,uint32_t(oldSize))==apiSuperRules,
            "legacy super table prefix remains available");
        Phase3Test::KillIni ini;
        const YR_SidebarConfigV2 killCfg{nullptr,&ini,Phase3Test::KillIni::ReadKey,nullptr};
        const YR_RuleSourceV1 source{sizeof(source),&killCfg,Phase3Test::KillIni::HasKey,"Type",nullptr};
        YR_LimboKillDataV1 out{};
        const auto accept=apiSuperRules->accepts;
        check(accept && accept(1,1,1,0) && !accept(2,1,1,0) && accept(2,0,1,0) &&
            accept(4,0,0,1) && accept(8,0,0,1) && !accept(8,0,0,0) && !accept(4,0,1,0),
            "kill uses current ownership, alliance and legacy neutral semantics");
        check(apiSuperRules->keep_empty("LimboKill.IDs") && !apiSuperRules->keep_empty("LimboKill.Unused"),
            "kill retains only authored empty overrides");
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
        Phase3Test::KillIni batch{{
            {YR_INI_RULES,"Type","LimboDelivery.Types","HQ,LAB",nullptr},
            {YR_INI_RULES,"Type","LimboDelivery.IDs","5,8","1,3"},
            {YR_INI_RULES,"Type","SW.Next","A,B","B,A"},
            {YR_INI_RULES,"Type","SW.Next.RealLaunch","yes","no"}}};
        const YR_SidebarConfigV2 config{nullptr,&batch,Phase3Test::KillIni::ReadKey,nullptr};
        YR_RuleSourceV1 source{sizeof(source),&config,Phase3Test::KillIni::HasKey,"Type",nullptr};
        check(fn(&source,&out,sizeof(out)) && !std::strcmp(out.ids,"1,3") &&
              !std::strcmp(out.types,"HQ,LAB") && !std::strcmp(out.next,"B,A") &&
              !out.real_launch && (out.present&YR_DELIVERY_REAL_LAUNCH),"delivery and next map precedence");
        source.has=[](void* c,uint32_t l,const char* section,const char* key)->int32_t {
            if (!std::strcmp(key,"SW.Next.RealLaunch")) return -1;
            return Phase3Test::KillIni::HasKey(c,l,section,key);
        };
        out.present=0x4567;
        check(!fn(&source,&out,sizeof(out)) && out.present==0x4567,"no partial delivery on failed lookup");
        source.has=Phase3Test::KillIni::HasKey;
        char truncated[1024];
        std::memset(truncated,'9',sizeof(truncated)-1);
        truncated[sizeof(truncated)-1]=0;
        batch.fields[1].map=truncated;
        check(!fn(&source,&out,sizeof(out)) && out.present==0x4567,"no partial delivery on truncated group");
    }
    const auto* apiWorldRules = static_cast<const YR_WorldRulesV1*>(
        game.FindService(YR_WORLD_RULES_SERVICE,1,sizeof(YR_WorldRulesV1)));
    check(apiWorldRules && apiWorldRules->struct_size >= sizeof(*apiWorldRules) &&
        apiWorldRules->semantics == 1, "WorldRules table");
    #include "save_policy.inc"
    {
        f = {YR_INI_RULES,"General","KeepAlive.Buildings","yes",nullptr};
        YR_ScenarioRulesDataV1 out{};
        const auto fn = apiWorldRules->scenario;
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == YR_SCENARIO_KEEP_BUILDINGS
              && out.keep_buildings == 1, "scenario typed binding");
        constexpr auto prefix = offsetof(YR_ScenarioRulesDataV1,keep_defenses);
        out.keep_defenses = out.keep_aircraft = out.fire_sale_delay = out.gather_mcv = -1;
        check(fn(&s,&out,prefix) && out.keep_defenses==-1 &&
            fn(&s,&out,offsetof(YR_ScenarioRulesDataV1,fire_sale_delay)-1) && out.keep_aircraft==-1 &&
            fn(&s,&out,offsetof(YR_ScenarioRulesDataV1,gather_mcv)-1) && out.keep_aircraft==0 && out.fire_sale_delay==-1 &&
            fn(&s,&out,sizeof(out)-1) && out.fire_sale_delay==0 && out.gather_mcv==-1,
            "scenario accepts complete fields only");
        check(!fn(&s,&out,prefix-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)),
            "scenario short output and missing context");
        f.map = "";
        check(!fn(&s,&out,sizeof(out)) && out.present == YR_SCENARIO_KEEP_BUILDINGS, "scenario explicit empty");
        f={YR_INI_RULES,"General","KeepAlive.Defenses","yes","no"};
        out.keep_defenses=-1;
        check(!fn(&s,&out,prefix+3) && out.keep_defenses==-1 && fn(&s,&out,prefix+4) &&
            out.present==(1u<<8) && !out.keep_defenses,"defense override only with full field");
        f={YR_INI_RULES,"General","KeepAlive.Infantry","yes",nullptr};
        check(fn(&s,&out,prefix+8) && out.present==(1u<<9) && out.keep_infantry==1,"infantry survival");
        f={YR_INI_RULES,"General","KeepAlive.Units","no","yes"};
        check(fn(&s,&out,prefix+12) && out.present==(1u<<10) && out.keep_units==1,"vehicle map override");
        f={YR_INI_RULES,"General","KeepAlive.Aircraft","yes",nullptr};
        check(!fn(&s,&out,prefix+15) && fn(&s,&out,sizeof(out)) && out.present==(1u<<11) &&
            out.keep_aircraft==1 && !out.keep_units,"aircraft tail and no stale vehicle bit");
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
        const auto* placement=static_cast<const YR_AIPlacementV1*>(
            game.FindService(YR_AI_PLANNING_SERVICE,1,sizeof(YR_AIPlacementV1)));
        check(placement && placement->overlap,"placement extension");
        const auto overlap=placement->overlap;
        YR_PlotSpanV1 runs[]={{0,0,3},{1,0,1},{1,2,3},{2,0,3}};
        YR_PlotV1 ring{7,9,3,3,1,4,runs},cell{8,10,1,1,0,0,nullptr};
        check(!overlap(&ring,&cell,0) && !overlap(&cell,&ring,0) &&
            overlap(&cell,&ring,1)==1,"real footprint hole and spacing");
        YR_PlotSpanV1 span{0,63,64};
        YR_PlotV1 edge{-55,10,64,1,0,1,&span};
        check(!overlap(&ring,&edge,0) && overlap(&edge,&cell,0)==1,"high bit");
        edge.x-=1;
        check(overlap(&edge,&ring,0)==1 && overlap(&ring,&edge,0)==1,"symmetric spans");
        runs[2].x=0;
        check(overlap(&ring,&edge,0)==-1 && overlap(&cell,&edge,5)==-1 &&
            overlap(nullptr,&cell,0)==-1,"malformed plots decline");
    }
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
        f={YR_INI_RULES,"AI","AI.AircraftDockGate","yes","no"};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BASE_RULES_DOCK_GATE && !out.dock_gate,
            "dock gate map override preserves explicit false");
        f={YR_INI_RULES,"AI","AIAdjacentMax","-1","0"};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BASE_RULES_ADJACENT_MAX && out.adjacent_max==0,
            "zero cell adjacency is enabled");
        f={YR_INI_RULES,"AI","AI.ReactiveDefense","yes",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BASE_RULES_REACTIVE_DEFENSE && out.reactive_defense,
            "reactive defense independent from adaptive planner");
        f={YR_INI_RULES,"AI","AI.BasePlan.Rebuild","no",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BASE_RULES_REBUILD && !out.rebuild,
            "explicit global no rebuild");
        f={YR_INI_RULES,"AI","AI.BuildingPlanner.Expand","yes","no"};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BASE_RULES_EXPAND && !out.expand,
            "expansion can be disabled independently");
        f={YR_INI_RULES,"AI","AI.BuildingPlanner.ExpansionBudget","16","10000"};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BASE_RULES_EXPANSION_BUDGET &&
            out.expansion_budget==64,"bounded expansion probes");
        f={YR_INI_RULES,"AI","AI.BuildingPlanner.ExpansionRetryDelay","900","-2"};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BASE_RULES_RETRY_DELAY &&
            out.retry_delay==150,"expansion retry independent of site retry");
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
        f={YR_INI_RULES,"AI","AI.System.Support.ChaseRadius","12","99"};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_SUPPORT_RULES_CHASE_RADIUS &&
            out.chase_radius==32,"support chase clamp");
        f={YR_INI_RULES,"AI","AI.System.Support.Responders","0",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.responders==1,"minimum responders");
        f={YR_INI_RULES,"AI","AI.MapAdaptation","yes","no"};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_SUPPORT_RULES_MAP_ADAPTATION &&
            !out.map_adaptation,"map disables adaptation");
        f={YR_INI_RULES,"AI","AI.GarrisonDefense","yes",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_SUPPORT_RULES_GARRISON && out.garrison,
            "independent garrison switch");
        f.map="no";
        check(fn(&s,&out,sizeof(out)) && out.present==YR_SUPPORT_RULES_GARRISON && !out.garrison,
            "map can disable garrison without enabling the global support system");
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
        f={YR_INI_RULES,"Type","DiskLaser.Radius","240.5",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BEAM_RADIUS && out.radius==240.5,
            "fractional disk radius survives binding");
        f={YR_INI_RULES,"AudioVisual","EBoltZAdjust","-12","+19"};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BEAM_BOLT_Z && out.bolt_z==19,
            "map overrides global bolt depth");
        f={YR_INI_RULES,"AudioVisual","LaserZAdjust","-120",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BEAM_LASER_Z && out.laser_z==-120 &&
            out.bolt_z==0 && !out.single_color,"laser default does not retain bolt or color");
        f={YR_INI_RULES,"Type","IsSingleColor","yes","no"};
        check(fn(&s,&out,sizeof(out)) && out.present==YR_BEAM_SINGLE_COLOR && !out.single_color,
            "map cancels single color");
        f.map=nullptr;
        check(fn(&s,&out,sizeof(out)) && out.single_color==1,"single color from weapon only");
        f.section="AudioVisual";
        check(!fn(&s,&out,sizeof(out)) && out.single_color==1,"no global single color override");
        Phase3Test::KillIni follow{{
            {YR_INI_RULES,"AudioVisual","LaserPositionUpdate.StopOnFirerConvert","yes",nullptr},
            {YR_INI_RULES,"Type","LaserPositionUpdate","All",nullptr},
            {YR_INI_RULES,"Type","LaserPositionUpdate.StopOnFirerConvert","",nullptr},
            {YR_INI_RULES,"Type","IsSingleColor","yes",nullptr}}};
        const YR_SidebarConfigV2 followCfg{nullptr,&follow,Phase3Test::KillIni::ReadKey,nullptr};
        YR_RuleSourceV1 laser{sizeof(laser),&followCfg,Phase3Test::KillIni::HasKey,"Type",nullptr};
        check(fn(&laser,&out,sizeof(out)) && out.present==(YR_BEAM_LASER_UPDATE|YR_BEAM_STOP_CONVERT|YR_BEAM_SINGLE_COLOR) &&
              out.single_color && out.stop_convert==1,"laser follow uses the global conversion setting");
        follow.fields[2].map="no";
        check(fn(&laser,&out,sizeof(out)) && !out.stop_convert,"map override disables conversion stop");
        Phase3Test::KillIni beam{{
            {YR_INI_RULES,"AudioVisual","LaserZAdjust","-56",nullptr},
            {YR_INI_RULES,"AudioVisual","EBoltZAdjust","20",nullptr},
            {YR_INI_RULES,"Type","LaserZAdjust","0",nullptr},
            {YR_INI_RULES,"Type","EBoltZAdjust","-6","-11"}}};
        const YR_SidebarConfigV2 beamCfg{nullptr,&beam,Phase3Test::KillIni::ReadKey,nullptr};
        YR_RuleSourceV1 source{sizeof(source),&beamCfg,Phase3Test::KillIni::HasKey,"Type",nullptr};
        check(fn(&source,&out,sizeof(out)) && out.present==(YR_BEAM_BOLT_Z|YR_BEAM_LASER_Z) &&
            !out.laser_z && out.bolt_z==-11,"weapon zero and negative map override independent defaults");
        beam.fields[2].map="2147483648";
        beam.fields[3].map="";
        check(fn(&source,&out,sizeof(out)) && out.laser_z==-56 && out.bolt_z==20,
            "invalid type and explicit empty override use global layer");
        source.section="Different";
        beam.fields[0].map="-23";
        check(fn(&source,&out,sizeof(out)) && out.laser_z==-23 && out.bolt_z==20 && !out.single_color,
            "alternate weapon takes its own rules");
        source.has=[](void*,uint32_t,const char*,const char* key)->int32_t {
            return !strcmp(key,"EBoltZAdjust") ? -1 : 0;
        };
        check(!fn(&source,&out,sizeof(out)) && out.laser_z==-23 && out.bolt_z==20,
            "lookup failure does not publish partial weapon settings");
        constexpr auto clampKey="EBoltZAdjust.ClampInitialDepthForBuilding";
        beam.fields[0]={YR_INI_RULES,"AudioVisual",clampKey,"no",nullptr};
        beam.fields[1]={YR_INI_RULES,"Type",clampKey,"yes",nullptr};
        source.section="Type";
        beam.fields[2].map=nullptr;
        source.has=Phase3Test::KillIni::HasKey;
        check(fn(&source,&out,sizeof(out)) && out.present==YR_BEAM_LASER_Z && !out.laser_z,
            "explicit weapon clamp cancels global opt-out");
        beam.fields[1].map="no";
        [&]<class Flags>(Flags) {
            if constexpr (requires { Flags::YR_BEAM_UNCLAMP_BOLT; }) {
                constexpr uint32_t opt=Flags::YR_BEAM_UNCLAMP_BOLT;
                check(fn(&source,&out,sizeof(out)) && out.present==(YR_BEAM_LASER_Z|opt) && !out.laser_z,
                    "map can opt out without a bolt adjustment");
                beam.fields[1].map="";
                check(fn(&source,&out,sizeof(out)) && (out.present&opt),"empty map restores global opt-out");
                beam.fields[0].map="yes";
                check(fn(&source,&out,sizeof(out)) && !(out.present&opt),"global map restores native clamp");
                beam.fields[0].map="bad";
                check(fn(&source,&out,sizeof(out)) && !(out.present&opt),"malformed clamp defaults on");
                source.section="Other";beam.fields[0].map="no";
                check(fn(&source,&out,sizeof(out)) && out.present==opt,"unclamp bit alone publishes a record");
            } else {
                check(fn(&source,&out,sizeof(out)) && out.present==YR_BEAM_LASER_Z && !out.laser_z,
                    "old SDK never emits an unknown beam bit");
            }
        }(YR_BEAM_ANIM_UPDATE);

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
        constexpr uint32_t defaults=YR_SCENE_LIGHT_FIX|YR_SCENE_RAIN_SOUND|YR_SCENE_SNOW_SOUND|
            YR_SCENE_GAME_TIME|YR_SCENE_WEATHER_CONFIG|YR_SCENE_WEATHER_DETAIL;
        constexpr uint32_t prefix=offsetof(YR_SceneRulesDataV1,game_time);
        check(fn && fn(&s,&out,sizeof(out)) == 1 && out.present == (defaults|YR_SCENE_RAIN)
              && out.rain == 1 && out.light_fix==1 && !out.game_time && out.game_time_opacity==40,
              "scene typed binding and explicit weather defaults");
        out.game_time=-1;
        check(!fn(&s,&out,prefix-1) && !fn(nullptr,&out,sizeof(out)) && !fn(&s,nullptr,sizeof(out)) &&
            fn(&s,&out,prefix) && out.rain && out.game_time==-1,"scene prefix and missing context");
        f.map = "";
        check(fn(&s,&out,sizeof(out)) && out.present==defaults && !out.rain, "scene explicit empty");
        f.map="0";
        check(fn(&s,&out,sizeof(out)) && out.present==(defaults|YR_SCENE_RAIN) && !out.rain,"map stops rain");
        f.map=nullptr;
        check(fn(&s,&out,sizeof(out)) && out.rain,"next map restores player rain");
        f={YR_INI_PLAYER,"Phobos","LightConvert.AutoFix","false","true"};
        check(fn(&s,&out,sizeof(out)) && out.present==defaults && !out.light_fix,
            "map cannot override local light cache setting");
        f.value="on";f.map=nullptr;
        check(fn(&s,&out,sizeof(out)) && out.light_fix==1,"enable light cache");
        f={YR_INI_PLAYER,"Phobos.Weather","CloudMode","2","-1"};
        check(fn(&s,&out,sizeof(out)) && out.present==(defaults|YR_SCENE_CLOUD_MODE) && !out.cloud_mode,
            "negative map cloud mode is off");
        f.map="3";
        check(fn(&s,&out,sizeof(out)) && !out.cloud_mode,"unknown cloud mode is off");
        f.map="1";
        check(fn(&s,&out,sizeof(out)) && out.cloud_mode==1,"map shadow");
        f.map=nullptr;
        check(fn(&s,&out,sizeof(out)) && out.cloud_mode==2,"player fog restored");
        f={YR_INI_PLAYER,"Phobos.Weather","RainSound","RainLoop","MapRain"};
        check(fn(&s,&out,sizeof(out)) && out.present==defaults &&
            !strcmp(out.rain_sound,"MapRain") && !strcmp(out.snow_sound,"_Amb_WindCold"),"borrowed map sound copied");
        auto bad=s;
        bad.has=[](void*,uint32_t,const char*,const char*)->int32_t {return -1;};
        f={YR_INI_PLAYER,"Phobos","LightConvert.AutoFix","yes",nullptr};
        check(!fn(&bad,&out,sizeof(out)) && out.present==defaults &&
            !strcmp(out.rain_sound,"MapRain"),"failed map lookup never publishes a partial scene");
        bad=s;bad.struct_size=sizeof(bad)-1;
        check(!fn(&bad,&out,sizeof(out)) && out.present==defaults,"short scene source unchanged");
        f={YR_INI_PLAYER,"Phobos.Weather","Fire","true",nullptr};
        check(fn(&s,&out,sizeof(out)) && out.present==(defaults|YR_SCENE_FIRE) && out.fire &&
            !strcmp(out.rain_sound,"RainLoop") && !out.rain && !out.cloud_mode,"only fire after reset");
        f.key="Snow";
        check(fn(&s,&out,sizeof(out)) && out.present==(defaults|YR_SCENE_SNOW) && out.snow,"snow only");
        f.key="Thunder";
        check(fn(&s,&out,sizeof(out)) && out.present==(defaults|YR_SCENE_THUNDER) && out.thunder,"thunder without rain");
    }
}
