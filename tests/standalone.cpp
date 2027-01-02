// SPDX-License-Identifier: GPL-3.0-or-later
#include <windows.h>
#include <bit>
#include <xmmintrin.h>
#include "../src/cargo_runtime.h"
#include "../src/module_input.h"
#include "../src/client_switches.h"
#include "../src/client_distribution.h"
#include "../src/client_stance.h"
#include "../src/client_altitude.h"
#include "extension.h"
#include "client_plans.h"
#include "ai_field_api.h"
#include "team_decisions_api.h"
#include "power_enhancer.h"
#include "attach_effect.h"
#include "interceptor_policy.h"
#include "directional_armor.h"
#include "shield_policy.h"
#include "airport_exit.h"
#include "selected_display_api.h"
#include "factory_bars.h"
#include "sw_sidebar_api.h"
#include "companion_ui.h"
#include "controls_api.h"
#include "tooltip_api.h"
#include "cameo_order_api.h"
#include "techno_policy_api.h"
#include <cstdio>
#include <cwchar>
#include <climits>
#include <cstring>
#include <cstdlib>

namespace {
void Verify(bool ok, const char* reason)
{
    if (!ok) { std::fprintf(stderr, "FAIL %s\n", reason); std::exit(1); }
    // Optional evidence for incremental builds that include test fragments.
    static const bool trace=GetEnvironmentVariableW(L"YR_PHOBOS_TRACE_CHECKS",nullptr,0)!=0;
    if (trace) std::printf("OK %s\n",reason);
}
struct Settings {
    bool hide, only, disable;
    const char* gdiMap{};
};
int32_t __cdecl Read(void* context, uint32_t source, const char* section, const char* key, char* dest, uint32_t n)
{
    const auto& opts = *static_cast<Settings*>(context);
    const char* result = "";
    if (source==YR_INI_MAP && opts.gdiMap && !strcmp(section,"GDI") && !strcmp(key,"Sidebar.GDIPositions"))
        result=opts.gdiMap;
    else if (source == YR_INI_UI && !strcmp(section, "Sidebar")) {
        if (!strcmp(key, "HarvesterCounter.Show") || !strcmp(key, "ProducingProgress.Show")) result = "yes";
        if (!strcmp(key, "HarvesterCounter.Label")) result = "TXT_MINE";
        if (!strcmp(key, "CreditsIndicator.MaxStep")) result = "60";
    } else if (source == YR_INI_PLAYER && !strcmp(key, "ShowHarvesterCounter") && opts.disable) result = "no";
    else if (source == YR_INI_RULES) {
        if (!strcmp(section, "GDI")) {
            if (!strcmp(key, "Sidebar.HarvesterCounter.Offset")) result = "2,4";
            if (!strcmp(key, "Sidebar.HarvesterCounter.HideMaxValue") && opts.hide) result = "yes";
            if (!strcmp(key, "Sidebar.HarvesterCounter.OnlyMaxValue") && opts.only) result = "yes";
            if (!strcmp(key, "Sidebar.HarvesterCounter.ColorGreen")) result = "1,2,3";
            if (!strcmp(key, "Sidebar.ProducingProgress.Offset")) result = "2,-1";
            if (!strcmp(key, "Sidebar.GDIPositions")) result = "yes";
        }
        if (!strcmp(section, "AudioVisual") && !strcmp(key, "SuperWeaponTimer.Percentage")) result = "yes";
        if (!strcmp(section, "A") && !strcmp(key, "ShowTimer.Priority")) result = "-9";
        if (!strcmp(section, "B") && !strcmp(key, "ShowTimer.Percentage")) result = "no";
        if (!strcmp(section, "A") && !strcmp(key, "Harvester.Counted")) result = "no";
        if (!strcmp(section, "B") && !strcmp(key, "Harvester.Counted")) result = "yes";
    }
    return std::snprintf(dest, n, "%s", result);
}
const wchar_t* __cdecl Localize(void*, const char* key) { return !strcmp(key, "TXT_MINE") ? L"M%" : nullptr; }
}

#include "cameo_order.inc"
#include "attach_effect.inc"
#include "techno_policy.inc"
#include "map_variables.inc"
#include "map_events.inc"
#include "strike.inc"
#include "house_actions.inc"
#include "mission.inc"
#include "build_limits.inc"
#include "placing_check.inc"
#include "placing_candidates.h"
#include "provider_rules_check.inc"
#include "banner.inc"
#include "drop_crate.inc"
#include "team_scripts.inc"
#include "team_flow.inc"
#include "team_combat.inc"
#include "team_raid.inc"
#include "tooltip_check.inc"
#include "selected_extra.inc"
#include "factory_bars.inc"
#include "unit_plans.inc"
#include "module_input.inc"
#include "simulation_rules.inc"
#include "scale_runtime.inc"
#include "health_display.inc"
#include "taunt_rules.inc"
#include "passenger_rules.inc"
#include "rule_views.inc"
#include "phase3_rules.inc"
#include "p07_speed.inc"
#include "straight_lead.inc"

int wmain(int argc, wchar_t** argv)
{
    Verify(argc == 2, "DLL argument");
    CheckP07SpeedGravity();
    CheckStraightLead();
    CheckPhysicalGeometry();
    CheckTrajectoryLinks();
    auto lib = LoadLibraryW(argv[1]);
    Verify(lib != nullptr, "LoadLibrary");
    auto query = reinterpret_cast<YR_ExtensionQuery>(GetProcAddress(lib, YR_EXTENSION_QUERY_EXPORT));
    Verify(query && !query(1), "ABI");
    auto api = reinterpret_cast<const YR_ExtensionApiV2Display*>(query(2));
    Verify(api && api->prefix.base.struct_size >= sizeof(*api), "V2 display");
    char debugLog[512]{};
    YR_ExtensionHostV1 host{sizeof(host), 2,debugLog,[](void* ctx,const char* msg) {
        std::snprintf(static_cast<char*>(ctx),512,"%s",msg);
    }};
    void* state{};
    Verify(!api->prefix.base.start(&host, &state), "start");
    auto services = reinterpret_cast<YR_ExtensionServicesQuery>(GetProcAddress(lib, YR_SERVICES_QUERY_EXPORT));
    Verify(services && !services(2) && services(1), "versioned services");
    auto hooks = services(1);
    struct Tables {
        RuleViewTables rules{};
        unsigned teamVersions{},fieldVersions{};
        const YR_GroupOrderV1* group{};
    const YR_UnitOverrideV1* unit{};
        Phase3RuleTables extra{};
        const YR_PowerEnhancerV1* enhancer{};
        const YR_AttachEffectV1* attach{};
        const YR_InterceptorV1* interceptor{};
        const YR_ShieldPolicyV1* shield{};
        const PhobosAircraftEntryV1* entry{};
        const PhobosTechnoPolicyV1* policy{};
        const PhobosMapVariablesV1* variables{};
        const PhobosTeamOrdersV1* orders{};
        const PhobosTeamLoadV1* load{};
        const PhobosTeamRaidV1* raid{};
        const PhobosTeamCombatV1* combat{};
        const PhobosTeamFlowV1* flow{};
        const PhobosTeamRepairV1* repair{};
        const PhobosTeamChronoV1* chrono{};
        const PhobosMapActionsV1* actions{};
        const PhobosMapEventsV1* events{};
        const PhobosMapStrikeV1* strike{};
        const PhobosHouseActionsV1* house{};
        const PhobosMissionV1* mission{};
        const PhobosPlacingV1* placing{};
        const YR_DisguiseViewV1* blink{};
        const PhobosAdjacencyV1* adjacency{};
        const PhobosBuildLimitsV1* limits{};
        const PhobosBannerV1* banners{};
        const PhobosDropCrateV1* drops{};
        const PhobosSelectedV1* selected{};
        const YR_FactoryBarsV1* factory{};
        const PhobosSWBarV1* sw{};
        const PhobosHudV1* hud{};
        const YR_LocalSessionV1* debug{};
        const PhobosTooltipV1* tips{};
        const PhobosCameoOrderV1* order{};
        KaleidoscopeHudV1 peer{sizeof(KaleidoscopeHudV1)};
    } tables;
    YR_ServicesV1 registry{sizeof(registry), 1, &tables,
        [](void* ctx, const char* name, uint32_t version, const void* table, uint32_t bytes) -> int32_t {
            auto& t = *static_cast<Tables*>(ctx);
            if (!name || !table) return 1;
            if (!strcmp(name,PH_TEAM_DECISIONS_SERVICE) || !strcmp(name,PH_AI_FIELD_SERVICE)) {
                const bool field=!strcmp(name,PH_AI_FIELD_SERVICE);
                auto& versions=field ? t.fieldVersions : t.teamVersions;
                if ((version!=1 && version!=2) || (versions&(1u<<version)) ||
                    bytes<(field ? sizeof(PhobosAIFieldV1) : sizeof(PhobosTeamDecisionsV1))) return 1;
                versions|=1u<<version;
                return 0;
            }
            if (version!=1) return 1;
            t.rules.Store(name,table,bytes);
            if (!strcmp(name,YR_LOCAL_SESSION_SERVICE) && bytes>=sizeof(YR_LocalSessionV1))
                t.debug=static_cast<const YR_LocalSessionV1*>(table);
            if (!strcmp(name,YR_GROUP_ORDER_SERVICE) && bytes>=sizeof(YR_GroupOrderV1))
        t.group=static_cast<const YR_GroupOrderV1*>(table);
    if (!strcmp(name,YR_UNIT_OVERRIDE_SERVICE) && bytes>=sizeof(YR_UnitOverrideV1))
                t.unit=static_cast<const YR_UnitOverrideV1*>(table);
            t.extra.Store(name,table,bytes);
            if (!strcmp(name,YR_ATTACH_EFFECT_SERVICE) && bytes>=sizeof(YR_AttachDecisionsV1)) t.attach=static_cast<const YR_AttachEffectV1*>(table);
            if (!strcmp(name,YR_INTERCEPTOR_SERVICE) && bytes>=sizeof(*t.interceptor)) t.interceptor=static_cast<const YR_InterceptorV1*>(table);
            if (!strcmp(name,PH_AIRPORT_EXIT_SERVICE) && bytes>=sizeof(*t.entry)) t.entry=static_cast<const PhobosAircraftEntryV1*>(table);
            if (!strcmp(name,YR_SHIELD_POLICY_SERVICE) && bytes>=sizeof(*t.shield)) t.shield=static_cast<const YR_ShieldPolicyV1*>(table);
            if (!strcmp(name,YR_POWER_ENHANCER_SERVICE) && bytes==sizeof(*t.enhancer)) t.enhancer=static_cast<const YR_PowerEnhancerV1*>(table);
            if (!strcmp(name,PH_TEAM_ORDERS_SERVICE) && bytes == sizeof(*t.orders))
                t.orders = static_cast<const PhobosTeamOrdersV1*>(table);
            if (!strcmp(name,PH_TEAM_RAID_SERVICE) && bytes == sizeof(*t.raid))
                t.raid = static_cast<const PhobosTeamRaidV1*>(table);
            if (!strcmp(name,PH_TEAM_COMBAT_SERVICE) && bytes == sizeof(*t.combat))
                t.combat = static_cast<const PhobosTeamCombatV1*>(table);
            if (!strcmp(name,PH_TEAM_FLOW_SERVICE) && bytes == sizeof(*t.flow))
                t.flow = static_cast<const PhobosTeamFlowV1*>(table);
            if (!strcmp(name,PH_TEAM_REPAIR_SERVICE) && bytes == sizeof(*t.repair))
                t.repair = static_cast<const PhobosTeamRepairV1*>(table);
            if (!strcmp(name,PH_TEAM_CHRONO_SERVICE) && bytes == sizeof(*t.chrono))
                t.chrono = static_cast<const PhobosTeamChronoV1*>(table);
            if (!strcmp(name,PH_TEAM_LOAD_SERVICE) && bytes == sizeof(*t.load))
                t.load = static_cast<const PhobosTeamLoadV1*>(table);
            if (!strcmp(name,PH_PLACING_SERVICE) && bytes >= sizeof(*t.placing))
                t.placing = static_cast<const PhobosPlacingV1*>(table);
            if (!strcmp(name,YR_DISGUISE_VIEW_SERVICE) && bytes==sizeof(YR_DisguiseViewV1))
                t.blink=static_cast<const YR_DisguiseViewV1*>(table);
            if (!strcmp(name,PH_ADJACENCY_SERVICE) && bytes >= sizeof(*t.adjacency))
                t.adjacency = static_cast<const PhobosAdjacencyV1*>(table);
            if (!strcmp(name,PH_BUILD_LIMITS_SERVICE) && bytes == sizeof(*t.limits))
                t.limits = static_cast<const PhobosBuildLimitsV1*>(table);
            if (!strcmp(name,PH_BANNER_SERVICE) && bytes == sizeof(*t.banners))
                t.banners = static_cast<const PhobosBannerV1*>(table);
            if (!strcmp(name,PH_DROP_CRATE_SERVICE) && bytes == sizeof(*t.drops))
                t.drops = static_cast<const PhobosDropCrateV1*>(table);
            if (!strcmp(name,PH_MISSION_SERVICE) && bytes == sizeof(*t.mission))
                t.mission = static_cast<const PhobosMissionV1*>(table);
            if (!strcmp(name,PH_HOUSE_ACTIONS_SERVICE) && bytes == sizeof(*t.house))
                t.house = static_cast<const PhobosHouseActionsV1*>(table);
            if (!strcmp(name,PH_STRIKE_SERVICE) && bytes == sizeof(*t.strike))
                t.strike = static_cast<const PhobosMapStrikeV1*>(table);
            if (!strcmp(name,PH_MAP_EVENTS_SERVICE) && bytes == sizeof(*t.events))
                t.events = static_cast<const PhobosMapEventsV1*>(table);
            if (!strcmp(name,PH_MAP_ACTIONS_SERVICE) && bytes == sizeof(*t.actions))
                t.actions = static_cast<const PhobosMapActionsV1*>(table);
            if (!strcmp(name,PH_MAP_VARIABLES_SERVICE) && bytes == sizeof(*t.variables))
                t.variables = static_cast<const PhobosMapVariablesV1*>(table);
            if (!strcmp(name,PH_TECHNO_POLICY_SERVICE) && bytes >= sizeof(*t.policy))
                t.policy = static_cast<const PhobosTechnoPolicyV1*>(table);
            if (!strcmp(name,"Phobos.SelectedDisplay") && bytes >= sizeof(*t.selected))
                t.selected = static_cast<const PhobosSelectedV1*>(table);
            if (!strcmp(name,YR_FACTORY_BARS_SERVICE) && bytes >= sizeof(YR_ProgressBarsV1))
                t.factory = static_cast<const YR_FactoryBarsV1*>(table);
            if (!strcmp(name,"Phobos.SWSidebar") && bytes == sizeof(*t.sw))
                t.sw = static_cast<const PhobosSWBarV1*>(table);
            if (!strcmp(name,"Phobos.Tooltips") && bytes >= sizeof(PhobosCargoTipsV1) &&
                static_cast<const PhobosTooltipV1*>(table)->struct_size<=bytes)
                t.tips = static_cast<const PhobosTooltipV1*>(table);
            if (!strcmp(name,"Phobos.CameoOrder") && bytes == sizeof(*t.order))
                t.order = static_cast<const PhobosCameoOrderV1*>(table);
            if (!strcmp(name,"Phobos.HUD") && bytes >= sizeof(PhobosFactoryHudV1))
                t.hud = static_cast<const PhobosHudV1*>(table);
            return 0;
        },
        [](void* ctx, const char* name, uint32_t version, uint32_t bytes) -> const void* {
            auto& peer = static_cast<Tables*>(ctx)->peer;
            return !strcmp(name,"Kaleidoscope.HUD") && version == 1 && bytes <= sizeof(peer) ? &peer : nullptr;
        }};
    Verify(!hooks->publish(state,&registry),"publish extension services");
    Verify(tables.teamVersions==6 && tables.fieldVersions==6,"legacy and current AI service contracts");
    Verify(tables.hud!=nullptr,"HUD table");
    Verify(tables.sw!=nullptr,"superweapon sidebar table");
    Verify(tables.selected!=nullptr,"selected display table");
    Verify(tables.factory!=nullptr,"factory bar table");
    Verify(tables.group && tables.group->enter(YR_GROUP_HOVER,2,0,0,0)==1 &&
        tables.group->enter(YR_GROUP_CLICK,3,1,1,0)==1 && !tables.group->enter(0,2,0,0,0) &&
        !tables.group->enter(YR_GROUP_HOVER,1,0,1,0) && !tables.group->enter(YR_GROUP_CLICK,2,-1,0,0),
        "allied/own mixed boarding requires valid group");
    CheckPassengerRules();
    CheckScaleRuntime();
    CheckHealthDisplay();
    CheckTaunts();
    CheckUnitOverride(tables.unit);
    CheckRuleViews(tables.rules,Verify);
    CheckPhase3Rules(tables.extra,Verify);
    VerifyAttach(tables.attach,tables.interceptor);
    Verify(tables.hud->struct_size >= sizeof(PhobosFactoryHudV1), "factory tab tail");
    #include "save_shot.inc"
    const auto page = reinterpret_cast<const PhobosFactoryHudV1*>(tables.hud)->factory_page;
    Verify(page && page(PH_TAB_NONE,-1,0,1) == -1 && page(PH_TAB_NONE,2,0,1) == 2,
           "explicit override works on non-factories");
    Verify(page(PH_TAB_BUILDING,-1,0,1) == 1 && page(PH_TAB_BUILDING,-1,1,1) == 0 &&
           page(PH_TAB_BUILDING,-1,3,0) == 0, "building alternation");
    Verify(page(PH_TAB_INFANTRY,-1,0,1) == 2 && page(PH_TAB_UNIT,-1,0,1) == 3 &&
           page(PH_TAB_NAVAL,-1,0,1) == 4 && page(PH_TAB_AIRCRAFT,-1,0,1) == 5,
           "six categories");
    Verify(page(PH_TAB_NAVAL,-1,0,0) == 3 && page(PH_TAB_AIRCRAFT,-1,0,0) == 3 &&
           page(PH_TAB_NAVAL,4,0,0) == -1 && page(PH_TAB_AIRCRAFT,5,0,0) == -1,
           "only automatic choices fall back to the mixed tab");
    Verify(page(PH_TAB_NAVAL,0,0,0) == 0 && page(PH_TAB_INFANTRY,5,0,1) == 5 &&
           page(PH_TAB_AIRCRAFT,6,0,1) == -1, "factory tab bounds");
    Verify(tables.order && tables.tips, "ordering and tooltip services");
    Verify(tables.policy != nullptr, "techno policy published");
    {
        YR_SidebarConfigV2 cfg{"",nullptr,[](void*,uint32_t,const char* id,const char*,char* dst,uint32_t n)->int32_t {
            if (!strcmp(id,"Truncated")) {
                std::snprintf(dst,n,"1");
                return int(n)-1;
            }
            return std::snprintf(dst,n,"%s",id);
        },nullptr};
        auto has=[](void*,uint32_t,const char*,const char*)->int32_t{return 1;};
        int32_t value{};
        auto* entry=tables.entry;
        Verify(entry && entry->distance && entry->distance(&cfg,has,"-1.5",&value) && value==-384 &&
            entry->distance(&cfg,has,"0",&value) && !value && !entry->distance(&cfg,has,"nan",&value),
            "signed fixed aircraft spawn distance");
        Verify(entry->distance(&cfg,has," 2.503 ",&value) && value==641 &&
            entry->distance(&cfg,has,"-2.503",&value) && value==-641 &&
            !entry->distance(&cfg,has,"Truncated",&value) && value==-641,"signed lepton rounding and truncation");
        Verify(entry->base.struct_size>=sizeof(YR_AirportPlansV1),"proxy tail");
        auto* plan=reinterpret_cast<const YR_AirportPlansV1*>(entry);
        YR_AirportProxyV1 proxy{sizeof(proxy)};
        Verify(plan->proxy && plan->proxy(&cfg,has," JUMP ",&proxy) && !strcmp(proxy.type,"JUMP"),"proxy type");
        Verify(plan->proxy(&cfg,has,"<none>",&proxy) && !*proxy.type,"explicit proxy clear");
        Verify(!plan->proxy(&cfg,has,"Truncated",&proxy) && !*proxy.type,"no partial proxy ID");
        #include "p02_airport.inc"
        proxy.struct_size=4;
        Verify(!plan->proxy(&cfg,has,"JET",&proxy) && proxy.struct_size==4,"reject short proxy");
    }
    {
        auto* s=tables.shield;
        Verify(s && s->struct_size>=sizeof(*s) && s->begin && s->bind,"shield policy table");
        YR_SidebarConfigV2 config{"",nullptr,[](void*,uint32_t src,const char* id,const char* key,char* out,uint32_t n)->int32_t {
            const char* value="";
            if (src==YR_INI_MAP && !strcmp(key,"Strength")) value="120";
            if (src==YR_INI_RULES && !strcmp(key,"InheritArmor.Allowed") && !strcmp(id,"Energy")) value="TANK, Jeep";
            if (src==YR_INI_MAP && !strcmp(key,"InheritArmor.Disallowed")) value="jeep";
            if (src==YR_INI_RULES && !strcmp(id,"Energy") && !strcmp(key,"BreakWeapon")) value="Default";
            if (src==YR_INI_RULES && !strcmp(id,"Override") && !strcmp(key,"Shield.BreakWeapon")) value="OverrideGun";
            if (src==YR_INI_MAP && !strcmp(id,"Split") && !strcmp(key,"Shield.BreakWeapon")) value="Zap";
            if (src==YR_INI_MAP && !strcmp(id,"Split") && !strcmp(key,"Shield.Break.Types")) value="OTHER";
            if (src==YR_INI_RULES && !strcmp(id,"Split")) {
                if (!strcmp(key,"Shield.AffectTypes")) value="ENERGY, Second";
                if (!strcmp(key,"Shield.Penetrate") || !strcmp(key,"Shield.Break")) value="yes";
            }
            if (src==YR_INI_RULES && !strcmp(id,"Both") &&
                (!strcmp(key,"Shield.Penetrate") || !strcmp(key,"Shield.Break"))) value="yes";
            if (src==YR_INI_RULES && !strcmp(id,"Energy") && !strcmp(key,"ImmuneToBerserk")) value="yes";
            if (src==YR_INI_RULES && !strcmp(id,"Gas") && !strcmp(key,"Psychedelic")) value="yes";
            if (src==YR_INI_RULES) {
                if (!strcmp(key,"ShieldType")) value=!strcmp(id,"Tank") ? "Energy" : "Unknown";
                if (!strcmp(key,"Strength")) value="100";
                if (!strcmp(key,"Respawn")) value="50%";
                if (!strcmp(key,"SelfHealing")) value="8";
                if (!strcmp(key,"Respawn.Rate")) value=".1";
            }
            return *value && !strcpy_s(out,n,value) ? int32_t(strlen(value)) : 0;
        },nullptr};
        auto values=[](void*,uint32_t source,const char*,YR_EntryVisitV1 visit,void* ctx) {
            if (source==YR_INI_RULES) {visit(ctx,"Energy");visit(ctx,"Other");}
        };
        YR_ShieldRuleV1 r{};
        Verify(s->begin(&config,values) && s->bind(&config,"Tank",&r) && r.maximum==120 &&
            r.initial==120 && r.respawn==60 && r.delay==90 && r.heal==8,"shield map override and rates");
#include "shield_mix.inc"
#include "b2_shield.inc"
        Verify(s->struct_size>=sizeof(PH_ShieldCarrierV1),"shield inheritance tail");
        const auto inherit=reinterpret_cast<const PH_ShieldCarrierV1*>(s)->inherit;
        Verify(inherit && inherit(nullptr,"Tank",1)<0 && inherit("Energy","",1)<0 &&
            inherit("Other","Jeep",0)==0,"invalid armor keys and disabled carrier inheritance");
        Verify(inherit && inherit("Energy","tank",1)==1 && inherit("Energy","TANK",0)==0 &&
            inherit("energy","Jeep",1)==0 && inherit("Energy","Drone",1)==0 &&
            inherit("Other","Jeep",1)==1 && inherit("bad","tank",1)<0 && inherit("Energy",nullptr,1)<0 &&
            inherit("Energy","Tank",3)<0,"per-carrier inheritance and empty allowed list precedence");
#include "p04_armor.inc"
        const auto* p=reinterpret_cast<const PH_ShieldPlansV1*>(s);
        int32_t a=-1,b=-1,c=-1,d=-1;
        Verify(p->warhead && p->impact && p->warhead(&config,"Split",&a) &&
            p->warhead(&config,"Both",&b) && p->warhead(&config,"Gas",&c) &&
            p->warhead(&config,"Split",&d) && d==a && !p->warhead(&config,"Unused",&d) && d==a &&
            !p->warhead(&config,"Split",nullptr),"shield rule binding, replacement and fallback");
        Verify(p->impact(a,"energy")==PH_SHIELD_PIERCE && p->impact(a,"Second")==PH_SHIELD_PIERCE &&
            p->impact(a,"Other")==PH_SHIELD_BREAK && p->impact(a,"Unknown")==PH_SHIELD_COVER &&
            p->impact(b,"Energy")==PH_SHIELD_BREAK && p->impact(c,"ENERGY")==PH_SHIELD_COVER &&
            p->impact(c,"Other")==PH_SHIELD_PIERCE && p->impact(-1,"Energy")<0 &&
            p->impact(b,nullptr)<0,"common and specific lists, berserk and active break");
        static_assert(sizeof(PH_ShieldCarrierV1)==56 && sizeof(PH_ShieldBreakPlansV1)==64);
        Verify(s->struct_size>=sizeof(PH_ShieldBreakPlansV1),"fracture tail");
        const auto fracture=reinterpret_cast<const PH_ShieldBreakPlansV1*>(s)->fracture;
        PH_ShieldBreakV1 out{};
        int32_t extra=-1;
        Verify(fracture && p->warhead(&config,"Override",&extra) &&
            fracture(PH_SHIELD_PROBE,"Split",nullptr,nullptr,0)==1 &&
            fracture(PH_SHIELD_PROBE,"Override",nullptr,nullptr,0)==0 &&
            fracture(PH_SHIELD_PROBE,"Unknown",nullptr,nullptr,0)==0 &&
            fracture(PH_SHIELD_PROBE,nullptr,nullptr,nullptr,0)<0 &&
            fracture(PH_SHIELD_PROBE,"Both","Energy",&out,sizeof(out))<0,"break probe only");
        out.weapon[0]='?';
        Verify(!fracture(PH_SHIELD_DETONATE,"Split","Energy",&out,sizeof(out)) &&
            fracture(PH_SHIELD_DETONATE,nullptr,"Energy",&out,sizeof(out))<0 &&
            fracture(PH_SHIELD_DETONATE,"Split","Other",&out,sizeof(out)-1)<0 && out.weapon[0]=='?' &&
            fracture(PH_SHIELD_DETONATE,"split","Other",&out,sizeof(out))==1 && !strcmp(out.weapon,"Zap") &&
            fracture(PH_SHIELD_DETONATE,"Both","Other",&out,sizeof(out))==1 && !*out.weapon,
            "active break type filter, short buffer and no followup");
        Verify(fracture(PH_SHIELD_BROKEN,"Override","Energy",&out,sizeof(out))==1 &&
            !strcmp(out.weapon,"OverrideGun") &&
            fracture(PH_SHIELD_BROKEN,"","Energy",&out,sizeof(out))<0 &&
            fracture(PH_SHIELD_BROKEN,nullptr,"Energy",&out,sizeof(out))==1 && !strcmp(out.weapon,"Default") &&
            !fracture(PH_SHIELD_BROKEN,"Unknown","Other",&out,sizeof(out)),
            "ordinary depletion also applies override, fallback and no weapon");
#include "b2_shield_art.inc"
        Verify(!s->bind(&config,"Missing",&r) && !s->begin(nullptr,nullptr) && p->impact(a,"Energy")<0 &&
            !fracture(PH_SHIELD_PROBE,"Split",nullptr,nullptr,0) && inherit("Energy","Tank",1)<0 && !s->bind(&config,"Tank",&r),"unregistered shield and reset");
    }
    {
        const auto* a=static_cast<const YR_DirectionalArmorV1*>(
            tables.rules.FindService(YR_DIRECTIONAL_ARMOR_SERVICE,1,sizeof(YR_DirectionalArmorV1)));
        const auto* factors=static_cast<const YR_DirectionalFactorV1*>(
            tables.rules.FindService(YR_DIRECTIONAL_ARMOR_SERVICE,1,sizeof(YR_DirectionalFactorV1)));
        Verify(a && factors && factors->factor && a==&factors->base && a->struct_size>=sizeof(*factors),
            "directional armor table and optional factor");
        auto truncated=tables.rules;
        truncated.directional.bytes=sizeof(*a);
        Verify(truncated.FindService(YR_DIRECTIONAL_ARMOR_SERVICE,1,sizeof(*a))==a &&
            !truncated.FindService(YR_DIRECTIONAL_ARMOR_SERVICE,1,sizeof(*factors)) &&
            !truncated.FindService(YR_DIRECTIONAL_ARMOR_SERVICE,2,sizeof(*a)),
            "directional damage remains available without the multiplier suffix");
        YR_SidebarConfigV2 cfg{"",nullptr,[](void*,uint32_t src,const char* id,const char* key,char* out,uint32_t n)->int32_t {
            const char* s="";
            if (src==YR_INI_MAP && !strcmp(id,"LIGHT") && !strcmp(key,"DirectionalArmor")) s="no";
            if (src==YR_INI_RULES && !strcmp(id,"CombatDamage")) {
                if (!strcmp(key,"DirectionalArmor")) s="yes";
                if (!strcmp(key,"DirectionalArmor.FrontMultiplier")) s="50%";
                if (!strcmp(key,"DirectionalArmor.BackMultiplier")) s="2";
            }
            if (src==YR_INI_RULES && !strcmp(id,"TANK") && !strcmp(key,"DirectionalArmor.FrontField")) s=".25";
            if (src==YR_INI_RULES && !strcmp(id,"QLTK")) {
                if (!strcmp(key,"DirectionalArmor.FrontMultiplier")) s=".75";
                if (!strcmp(key,"DirectionalArmor.SideMultiplier")) s="1.05";
                if (!strcmp(key,"DirectionalArmor.BackMultiplier")) s="1.15";
            }
            if (src==YR_INI_RULES && !strcmp(id,"120mmAP") && !strcmp(key,"Directional")) s="yes";
            if (src==YR_INI_RULES && !strcmp(id,"AP")) {
                if (!strcmp(key,"Directional")) s="true";
                if (!strcmp(key,"Directional.Multiplier")) s="1.5";
            }
            if (src==YR_INI_MAP && !strcmp(id,"AP")) {
                if (!strcmp(key,"Directional")) s="bad";
                if (!strcmp(key,"Directional.Multiplier")) s="9e999";
            }
            if (!strcmp(id,"LAYER")) {
                if (!strcmp(key,"DirectionalArmor.FrontMultiplier")) {
                    if (src==YR_INI_MAP) {strcpy_s(out,n,"4");return int32_t(n)-1;}
                    s="+25%";
                }
                if (!strcmp(key,"DirectionalArmor.BackField")) s=src==YR_INI_MAP ? "bad":".25";
                if (!strcmp(key,"DirectionalArmor.BackMultiplier")) s=src==YR_INI_MAP ? "300%":"4";
            }
            return *s && !strcpy_s(out,n,s) ? int32_t(std::strlen(s)):0;
        },nullptr};
        a->begin(&cfg); a->vehicle(&cfg,"LIGHT"); a->vehicle(&cfg,"TANK"); a->warhead(&cfg,"AP");
        a->vehicle(&cfg,"QLTK"); a->warhead(&cfg,"120mmAP");
        Verify(a->damage("QLTK","120mmAP",0,0,80)==60 && a->damage("QLTK","120mmAP",0,16384,80)==83 &&
            a->damage("QLTK","120mmAP",0,32768,80)==91 && a->damage("QLTK","AP",0,16384,80)==125,
            "Mix promotes the stored float and multiplies by the warhead before truncating once");
        // Mix Hooks.ReceiveDamage.cpp multiplies by both factors before
        // truncating. The directional service must return the actual ratio.
        Verify(factors->factor("TANK","AP",0,4096)==.75 &&
            factors->factor("TANK","AP",0,4097)==1.5 &&
            factors->factor("TANK","AP",0,32768)==3. &&
            factors->factor("LIGHT","AP",0,0)==1. &&
            factors->factor("TANK","HE",0,0)==1. &&
            factors->factor("TANK","AP",-1,0)==1.,
            "Mix directional multiplier before the single integer conversion");
        Verify(a->directional("ap") && !a->directional("HE") &&
            a->damage("TANK","HE",0,0,40)==40 && a->damage("LIGHT","AP",0,0,40)==40,
            "directional warhead and vehicle opt-out");
        Verify(a->damage("TANK","AP",0,4096,40)==30 && a->damage("TANK","AP",0,61440,40)==30 &&
            a->damage("TANK","AP",0,4097,40)==60 && a->damage("TANK","AP",0,32768,40)==120 &&
            a->damage("TANK","AP",65535,0,40)==30,"directional fields and wrap");
        Verify(a->damage("OTHER","AP",0,8192,40)==30 && a->damage("TANK","AP",0,-1,40)==40 &&
            a->damage("TANK","AP",0,0,-1)==-1 && a->damage("TANK","AP",0,32768,INT_MAX)==INT_MAX,
            "inheritance, invalid direction, sign and bounds");
        a->vehicle(&cfg,"LAYER");
        Verify(a->damage("layer","AP",0,0,40)==15 && a->damage("LAYER","ap",0,32768,40)==180 &&
            a->damage("LAYER","AP",0,20480,40)==60 && a->damage("LAYER","AP",0,20481,40)==180 &&
            a->damage("LAYER","AP",0,28672,40)==180 && a->damage("LAYER","AP",0,28673,40)==180 &&
            a->damage("LAYER","AP",0,36864,40)==60 && a->damage("LAYER","AP",0,36863,40)==180,
            "truncated and malformed map layers preserve rules, valid map replaces, Mix asymmetric rear boundaries");
        a->vehicle(nullptr,"LAYER");
        Verify(a->damage("LAYER","AP",0,0,40)==30,"retired vehicle has no stale override");
        a->warhead(nullptr,"AP");
        Verify(!a->directional("AP") && a->damage("TANK","AP",0,0,40)==40,"retired warhead");
        a->warhead(&cfg,"AP");
        a->begin(nullptr);
        Verify(!a->directional("AP") && a->damage("TANK","AP",0,0,40)==40 &&
            factors->factor("TANK","AP",0,0)==1.,"reset direction table");
    }
    {
        const auto* e=tables.enhancer;
        Verify(e && e->struct_size>=sizeof(*e),"enhancer service published");
        YR_SidebarConfigV2 cfg{"",nullptr,[](void*,uint32_t src,const char*,const char* key,char* out,uint32_t n)->int32_t {
            if (src!=YR_INI_RULES) return 0;
            const char* result=!strcmp(key,"PowerPlantEnhancer.AffectTypes") ? "B, B" :
                !strcmp(key,"PowerPlantEnhancer.Range") ? "2.5" :
                !strcmp(key,"PowerPlantEnhancer.Amount") ? "7" :
                !strcmp(key,"PowerPlantEnhancer.MaxCount") ? "2" :
                !strcmp(key,"PowerPlantEnhancer.Factor") ? "150%" : "";
            return *result && !strcpy_s(out,n,result);
        },nullptr};
        e->configure(&cfg,[](const char* id)->int32_t {return !strcmp(id,"B") ? 2 : -1;},1,"E");
        double f=0; int64_t a=0;
        auto count=[](void*,int32_t id,int32_t r)->int32_t {return id==1 && r==640 ? 3 : 0;};
        Verify(e->source(1) && e->adjust(2,nullptr,count,&f,&a) && f==2.25 && a==14,"source caps and radius");
        Verify(!e->adjust(1,nullptr,count,&f,&a) && !e->adjust(2,nullptr,nullptr,&f,&a),"unrelated and absent caller");
        e->reset();
        Verify(!e->source(1) && !e->adjust(2,nullptr,count,&f,&a),"reset powers");
    }
    CheckTechnoPolicy(*tables.policy);
    {
        auto* plan=reinterpret_cast<const PH_TypePlanRulesV1*>(tables.policy);
        Verify(tables.policy->struct_size>=sizeof(*plan) && plan->layer,"type plan tail");
        YR_BindSourceV1 src{};
        src.number=[](void*,uint32_t layer,const char* section,const char* key,uint32_t kind,int32_t prev)->int32_t {
            if (layer!=YR_RULE_VALUE) return -9;
            const bool general=!strcmp(section,"General");
            if (!strcmp(section,"Rev")) {
                if (!strcmp(key,"IronCurtain.KeptOnDeploy")) return 0;
                if (!strcmp(key,"ForceShield.KeptOnDeploy")) return 1;
                if (!strcmp(key,"ParadropDelay")) return 0;
                if (!strcmp(key,"ParadropEndDelay")) return 14;
            }
            if (kind==YR_PRESENT) return !strcmp(section,"CUSTOM");
            if (!strcmp(key,"IsSimpleDeployer.DisallowOnBuildings")) return 1;
            if (kind==YR_INTEGER && general && !strcmp(key,"ParadropDelay")) return 8;
        if (kind==YR_INTEGER && !strcmp(section,"P") && !strcmp(key,"ParadropEndDelay")) return -10;
        if (kind==YR_INTEGER) return !strcmp(key,"Ammo.AddOnDeploy") ? 3 : prev;
            if (!strcmp(key,"StopPlanningOnEnter")) return 0;
            if (!strcmp(key,"Passengers.SyncOwner")) return general;
            if (!strcmp(key,"InfantryAutoDeploy")) return general ? 1 : prev;
            return !strcmp(key,"Deploy.NoTiberium") ? 1 : prev;
        };
        src.real=[](void*,const char* type,const char* key,double prev)->double{
            if (!strcmp(key,"HarvesterDumpAmount")) {
                if (!strcmp(type,"General")) return 2.5;
                if (!strcmp(type,"U")) return -1.;
            }
            if (!strcmp(type,"Rev") && !strcmp(key,"CrashSpin.Multiplier")) return -1.25;
            return !strcmp(type,"P") && !strcmp(key,"CrashSpin.Multiplier") ? 1.75 : prev;
        };
        PH_TypePlanV1 p{sizeof(p)};
        {
            int32_t reverse=77;
            YR_BindSourceV1 rules{};
            Verify(plan->research && !plan->research(nullptr,"R",&reverse) &&
                !plan->research(&rules,"R",&reverse) && reverse==77,"unavailable research view");
            rules.number=[](void* ctx,uint32_t layer,const char* id,const char* key,uint32_t type,int32_t fallback)->int32_t {
                if (layer!=YR_RULE_VALUE || type!=YR_BOOLEAN || strcmp(key,"ReverseEngineer")) return -1;
                return !strcmp(id,"R") ? *static_cast<int*>(ctx) : fallback;
            };
            int enabled=1;rules.context=&enabled;
            Verify(plan->research(&rules,"R",&reverse)==1 && reverse==PH_RESEARCH_ATTACKER_OR_HOUSE,
                "reverse engineer credits attacker with house fallback");
            Verify(plan->research(&rules,"Absent",&reverse)==1 && reverse==PH_RESEARCH_NONE,
                "no inherited research across warheads");
            enabled=0;
            Verify(plan->research(&rules,"R",&reverse)==1 && reverse==PH_RESEARCH_NONE,"explicit disable");
            enabled=-1;reverse=77;
            Verify(!plan->research(&rules,"R",&reverse) && !plan->research(&rules,nullptr,&reverse) &&
                !plan->research(&rules,"",&reverse) && !plan->research(&rules,"R",nullptr) &&
                reverse==77,"invalid research input preserves caller output");
        }
        int32_t stop=1;
        Verify(plan->type_plan && plan->stop_planning && plan->share &&
            plan->stop_planning(&src,&stop) && !stop && !plan->stop_planning(nullptr,&stop),"enter planning");
        Verify(plan->type_plan(&src,"Rev",YR_TECHNO_BUILDING,0,&p) &&
            (p.present&PH_PLAN_PROTECTION) && !p.keep_iron && p.keep_force,"reverse deployment protection");
        Verify(plan->type_plan(&src,"Rev",YR_TECHNO_AIRCRAFT,0,&p) && (p.present&PH_PLAN_DROP) &&
            p.drop==0 && p.drop_end==14 && (p.present&PH_PLAN_SPIN) && p.spin==-1.25f,
            "immediate drop with separate final delay and reversed crash rotation");
        Verify(plan->type_plan(&src,"P",YR_TECHNO_AIRCRAFT,0,&p) &&
            (p.present&PH_PLAN_DROP) && (p.present&PH_PLAN_SPIN) &&
            p.spin==1.75f && p.drop==8 && p.drop_end==-1,"paradrop waits and crash factor");
        Verify(plan->type_plan(&src,"U",YR_TECHNO_UNIT,0,&p) && (p.present&PH_PLAN_ORE) &&
            (p.present&PH_PLAN_DUMP) && !p.dump_limit &&
            p.empty_hold && !p.sync_owner && p.revert_owner && p.keep_iron && !p.keep_force &&
            p.auto_min==-1 && p.delta==3 && !(p.present&PH_PLAN_AUTO),"unit deployment plan");
        Verify(plan->type_plan(&src,"H",YR_TECHNO_UNIT,0,&p) && (p.present&PH_PLAN_DUMP) &&
            p.dump_limit==2.5f,"global dump cap inherited");
        Verify(!(p.present&PH_PLAN_LAND) && plan->type_plan(&src,"U",YR_TECHNO_UNIT,PH_FACT_SIMPLE,&p) &&
            (p.present&PH_PLAN_LAND) && p.block_buildings && !p.check_path && !p.custom_land &&
            plan->type_plan(&src,"CUSTOM",YR_TECHNO_UNIT,PH_FACT_SIMPLE,&p) && !(p.present&PH_PLAN_LAND),
            "custom lands require the native resolver");
        Verify(plan->type_plan(&src,"I",YR_TECHNO_INFANTRY,PH_FACT_CRAWLS,&p) &&
            p.auto_deploy && p.prone==0.67 && !(p.present&PH_PLAN_ORE) &&
            plan->type_plan(&src,"I",YR_TECHNO_INFANTRY,0,&p) && p.prone==1.5,"infantry defaults");
#include "p01_infantry.inc"
        Verify(plan->share(-1,7) && plan->share(2,2) && !plan->share(7,-1) && !plan->share(2,3),"carrier group");
        {
            struct Settings { int below,rate,weapon,delta; double cells; } sample{2,5,1,-3,-1.125};
            auto src2=src;
            src2.context=&sample;
            src2.number=[](void* data,uint32_t layer,const char* id,const char* key,uint32_t kind,int32_t prev)->int32_t {
                const auto& s=*static_cast<Settings*>(data);
                if (layer!=YR_RULE_VALUE || strcmp(id,"G")) return prev;
                if (kind==YR_BOOLEAN) {
                    if (!strcmp(key,"KeepTargetOnMove") || !strcmp(key,"Ammo.Shared")) return 1;
                    if (!strcmp(key,"KeepTargetOnMove.NoMorePursuit")) return 0;
                }
                if (kind!=YR_INTEGER) return prev;
                if (!strcmp(key,"Ammo.Shared.Group")) return 7;
                if (!strcmp(key,"RateDown.Delay")) return -1;
                if (!strcmp(key,"RateDown.Cover.AmmoBelow")) return s.below;
                if (!strcmp(key,"RateDown.Cover.Value")) return s.rate;
                if (!strcmp(key,"KeepTargetOnMove.Weapon")) return s.weapon;
                if (!strcmp(key,"Ammo.AddOnDeploy")) return s.delta;
                if (!strcmp(key,"Ammo.AutoDeployMinimumAmount") || !strcmp(key,"Ammo.AutoDeployMaximumAmount")) return 2;
                if (!strcmp(key,"Ammo.DeployUnlockMinimumAmount")) return 0;
                if (!strcmp(key,"Ammo.DeployUnlockMaximumAmount")) return 4;
                return prev;
            };
            src2.real=[](void* data,const char* id,const char* key,double prev) {
                return !strcmp(id,"G") && !strcmp(key,"KeepTargetOnMove.ExtraDistance")
                    ? static_cast<Settings*>(data)->cells : prev;
            };
            PH_TypePlanV1 q{sizeof(q)};
            auto bind=[&] {return plan->type_plan(&src2,"G",YR_TECHNO_UNIT,PH_FACT_GATTLING,&q);};
            Verify(plan->decay && bind() && (q.present&PH_PLAN_DECAY) && q.delay==-1 &&
                (q.present&PH_PLAN_TARGET) && q.keep_target && !q.no_pursuit && q.weapon==1 &&
                q.distance==-288,"F162 N090 signed range and delay");
            Verify((q.present&PH_PLAN_AMMO) && q.delta==-3 && q.auto_min==2 && q.auto_max==2 &&
                q.unlock_min==0 && q.unlock_max==4 && (q.present&PH_PLAN_SHARE) && q.shared &&
                q.group==7 && plan->share(q.group,7) && !plan->share(q.group,-1),"F168 N122 N114 ammo groups");
            const auto key=q.decay_key;
            int rate=9;
            Verify(!plan->decay(key,3,9,&rate) && rate==9 && plan->decay(key,2,9,&rate) && rate==5 &&
                !plan->decay(key,1,9,nullptr),"N090 inclusive threshold, declined output untouched");
            sample={-1,-32768,-1,INT32_MAX,65536.};
            Verify(bind() && q.distance==16777216 && q.delta==INT32_MAX && q.weapon==-1 &&
                plan->decay(q.decay_key,-1,9,&rate) && rate==-32768 && !plan->decay(q.decay_key,0,9,&rate) &&
                plan->decay(key,1,9,&rate) && rate==5,"N090 independent type keys and F162 upper bound");
            sample={32768,0,-2,0,1.};
            Verify(bind() && !(q.present&(PH_PLAN_DECAY|PH_PLAN_TARGET)) && (q.present&PH_PLAN_AMMO),
                "wide cover and invalid weapon fall back independently of ammo");
            sample={0,32768,0,2,-65536.5};
            Verify(bind() && !(q.present&(PH_PLAN_DECAY|PH_PLAN_TARGET)),"do not truncate rate or range");
            Verify(plan->type_plan(&src2,"D",YR_TECHNO_UNIT,0,&q) && !(q.present&PH_PLAN_DECAY) &&
                (q.present&PH_PLAN_TARGET) && !q.keep_target && q.no_pursuit && q.weapon==-1 && !q.distance &&
                !q.delta && q.auto_min==-1 && q.unlock_max==-1,"movement and ammo defaults");
            src2.real=nullptr;
            Verify(bind() && !(q.present&PH_PLAN_TARGET),"no partial target group without distance reader");
            Verify(plan->type_plan(&src2,"G",YR_TECHNO_INFANTRY,0,&q) &&
                !(q.present&(PH_PLAN_TARGET|PH_PLAN_AMMO|PH_PLAN_DECAY)),"vehicle-only fields");
        }
        #include "p02_plans.inc"
        --p.struct_size;
        Verify(!plan->type_plan(&src,"U",YR_TECHNO_UNIT,0,&p) && p.prone==1.5,"short plan unchanged");
        PH_LayerInputV1 in{sizeof(in),PH_LAYER_TRAFFIC,0,nullptr,
            [](void*,const char* s,const char* k,int32_t prev,int32_t boolean)->int32_t {
                return !strcmp(s,"General") && !strcmp(k,"ExtendedScatterAction") && boolean ? 1-prev : -1;
            },nullptr};
        int32_t result=-1;
        Verify(plan->layer(&in,&result)==1 && result==1,"scatter option");
        auto traffic=in;
        traffic.previous=1;
        Verify(plan->layer(&traffic,&result)==1 && !result,"X045 explicit map disable");
        traffic.previous=2;
        Verify(!plan->layer(&traffic,&result) && !result,"X045 invalid inherited state");
        traffic.previous=1;
        traffic.read=[](void*,const char*,const char*,int32_t prev,int32_t)->int32_t{return prev;};
        Verify(plan->layer(&traffic,&result)==1 && result==1,"X045 map omission inherits rules");
        in.operation=PH_LAYER_SIGHT;
        {
            auto sight=in;
            sight.previous=6;
            sight.read=[](void* ctx,const char* section,const char* key,int32_t previous,int32_t boolean)->int32_t {
                Verify(!strcmp(section,"General") && !strcmp(key,"ExtraSight") && !boolean,"signed extra sight key");
                return ctx ? *static_cast<int32_t*>(ctx) : previous;
            };
            int32_t delta=0,overrideValue=3;
            Verify(plan->layer(&sight,&delta) && delta==6,"missing sight layer retains delta");
            sight.context=&overrideValue;
            Verify(plan->layer(&sight,&delta) && delta==3 && plan->layer(&sight,&delta) && delta==3,
                "map replaces, never compounds, base sight delta");
            overrideValue=-2;
            Verify(plan->layer(&sight,&delta) && delta==-2,"negative value retained for native effective sight");
            overrideValue=INT32_MAX;
            Verify(plan->layer(&sight,&delta) && delta==INT32_MAX,"let host clamp before addition");
            --sight.struct_size;
            Verify(!plan->layer(&sight,&delta) && delta==INT32_MAX,"short sight layer leaves output untouched");
        }
        in.operation=PH_LAYER_TRAFFIC;
        --in.struct_size;
        Verify(!plan->layer(&in,&result) && result==1,"short traffic input");
        in.struct_size=sizeof(in);
        in.operation=PH_LAYER_UPDATES;
        Verify(!plan->layer(&in,&result) && result==1,"invalid update layer atomic");
        in.previous=3;
        in.read=[](void*,const char* s,const char* key,int32_t prev,int32_t boolean)->int32_t {
            if (strcmp(s,"General") || boolean!=1) return -1;
            if (!strcmp(key,"UpdateInLimbo.NormalPassenger")) return 0;
            if (!strcmp(key,"UpdateInLimbo.Parasite")) return 1;
            return !strcmp(key,"UpdateInLimbo.Occupier") ? prev:-1;
        };
        Verify(plan->layer(&in,&result) && result==5,"carry occupier, drop passenger, retain parasite ticks");
        in.previous=8;
        Verify(!plan->layer(&in,&result) && result==5,"unknown role bit");
        in.previous=0;
        in.operation=PH_LAYER_ROTATION;
        in.read=[](void*,const char* section,const char* key,int32_t prev,int32_t)->int32_t {
            if (!strcmp(section,"JumpjetControls") && !strcmp(key,"RotateOnCrash")) return 1;
            return !strcmp(section,"Explicit") && !strcmp(key,"JumpjetRotateOnCrash") ? 0 : !!prev;
        };
        in.section="Explicit";
        Verify(plan->layer(&in,&result) && result==2,"explicit rotation false");
        in.previous=result;
        in.section="Inherited";
        Verify(plan->layer(&in,&result) && result==2,"type precedes later defaults");
        in.previous=0;
        Verify(plan->layer(&in,&result) && result==1,"rotation inherits global");
        in.operation=PH_LAYER_UPDATES;
        in.read=[](void*,const char*,const char*,int32_t prev,int32_t)->int32_t {return prev;};
        for (int mask=0;mask<8;++mask) {
            in.previous=mask;
            Verify(plan->layer(&in,&result) && result==mask,"absent keys preserve each limbo role independently");
        }
    }
    CheckStrike(tables.strike,Verify);
    CheckHouseActions(tables.house,Verify);
    CheckMission(tables.mission,Verify);
#ifdef YRPP_S2_PLACEMENT
    Verify(tables.placing && tables.placing->struct_size == sizeof(PhobosSiteSelectionV1), "selection published size");
    const auto select = reinterpret_cast<const PhobosSiteSelectionV1*>(tables.placing)->select;
    PH_SiteOccupantV1 rows[32]{};
    uint32_t mask = 123;
    Verify(select && !select(0, rows, &mask) && mask == 123, "selection zero unchanged");
    Verify(!select(33, rows, &mask) && !select(1, nullptr, &mask) && !select(1, rows, nullptr), "selection bounds");
    for (uint32_t i = 0; i < 32; ++i) rows[i] = {YR_TECHNO_UNIT, 0, 0};
    Verify(select(32, rows, &mask) && mask == 0xffffffffu, "selection bit31 and duplicates");
    rows[0].motion = YR_FOOT_HAS_DESTINATION | YR_FOOT_MOVING;
    rows[1].kind = YR_TECHNO_AIRCRAFT;
    rows[2].kind = YR_TECHNO_BUILDING;
    rows[3].excluded = 1;
    rows[4].motion = YR_FOOT_MOVING;
    rows[5].motion = YR_FOOT_HAS_DESTINATION;
    Verify(select(6, rows, &mask) && mask == 48u, "selection motion and exclusion");
    for (int mode = 0; mode < 4; ++mode) {
        rows[31] = {YR_TECHNO_UNIT, 0, 0};
        if (mode == 0) rows[31].kind = -1;
        if (mode == 1) rows[31].kind = 4;
        if (mode == 2) rows[31].motion = 0x80000000u;
        if (mode == 3) rows[31].excluded = 2;
        mask = 123;
        Verify(!select(32, rows, &mask) && mask == 123, "selection malformed leaves mask");
    }
#else
    Verify(tables.placing && tables.placing->struct_size == sizeof(PhobosSiteRulesV1), "legacy published size");
#endif
    CheckPlacing(tables.placing,Verify);
    CheckAutoPlace(reinterpret_cast<const PhobosPlacingAutoV1*>(tables.placing),Verify);
    CheckProviderRules(Verify);
    Verify(tables.adjacency && tables.adjacency->struct_size>=sizeof(PhobosAdjacencyV1) &&
        tables.adjacency->flags && !tables.adjacency->flags(1),"standalone adjacency service");
    CheckBuildLimits(tables.limits,Verify);
    CheckBanner(tables.banners,Verify);
    CheckDropCrate(tables.drops,Verify);
    CheckMapEvents(tables.events,Verify);
    CheckMapVariables(tables.variables,Verify);
    CheckTeamScripts(tables.orders,tables.load,tables.actions,Verify);
    CheckRaidService(tables.raid,Verify);
    CheckCombatService(tables.combat,Verify);
    CheckFlowServices(tables.flow,tables.repair,tables.chrono,Verify);
    CheckCameoOrder(*tables.order);
    CheckTooltips(*tables.tips);
    CheckSelectedExtra(*tables.selected);
    CheckFactoryBars(*tables.factory);
    {
        auto& bars=*reinterpret_cast<const YR_ProgressBarsV1*>(tables.factory);
        Verify(bars.base.struct_size>=sizeof(bars) && bars.style,"progress service");
        YR_SidebarConfigV2 cfg{"",nullptr,[](void*,uint32_t layer,const char* section,const char* key,char* dst,uint32_t n)->int32_t {
            if (strcmp(section,"AudioVisual")) return 0;
            const char* value="";
            if (layer==YR_INI_RULES) {
                if (!strcmp(key,"MainSWProgressDisplay") || !strcmp(key,"InvulnerableDisplay") ||
                    !strcmp(key,"TemporalLifeDisplay")) value="yes";
                else if (!strcmp(key,"InvulnerableDisplay.Others.Pips")) value="6,9";
                else if (!strcmp(key,"TemporalLifeDisplay.Buildings.Offset")) value="-2,3";
            } else if (layer==YR_INI_MAP && !strcmp(key,"MainSWProgressDisplay.Pips")) value="21";
            return std::snprintf(dst,n,"%s",value);
        },nullptr};
        YR_FactoryStyleV1 style{};
        constexpr int defaults[]={0,5,17,18,5,4,17,5}, configured[]={0,21,6,9,5,4,17,5};
        for (int k=1;k<=7;++k) {
            bars.style(nullptr,k,&style);
            Verify(!style.enabled && style.frame==defaults[k],"progress defaults");
            bars.style(&cfg,k,&style);
            Verify(style.enabled && style.frame==configured[k] && style.visibility==7,"progress layer");
        }
        Verify(style.x==-2 && style.y==3,"temporal offset");
        bars.style(&cfg,8,&style);
        Verify(!style.enabled,"unknown bar");
    }
    CheckModuleInput();
    CheckSimulationRules(state,hooks,api->prefix,*reinterpret_cast<const PhobosHudRulesV1*>(tables.hud),tables.attach,tables.blink);
    tables.peer.struct_size = 1;
    Verify(!hooks->connect(state,&registry) && !tables.hud->companion, "short companion rejected");
    #include "debug_session.inc"
    hooks->disconnect(state);
    Verify(!tables.debug->key(66,0,0) && tables.debug->delay(1,2,1)==-1 &&
        !tables.debug->inspect(YR_LOCAL_INSPECT,nullptr),"disconnected debug state");
    tables.peer.struct_size = sizeof(tables.peer);
    Verify(!hooks->connect(state,&registry) && tables.hud->companion == &tables.peer, "companion bound");
    PhobosSelectedView view{1920,1080,32,5,0,0,354,1,1,1,60,18};
    PhobosSelectedOptions selected{1,0,10};
    PhobosSelectedLayout layout{};
    tables.selected->layout(&selected,&view,&layout);
    Verify(layout.bottom == 1052 && layout.visible == 5 && layout.footer == 390 && layout.protocolX == 388 &&
        tables.selected->hit(&view,&layout,5,1000) == PH_CAMEO && tables.selected->pick(5,7,0) == 2, "selection hit and grouping");
    PhobosSWOptionsV1 options{1,1,0,1,20,5,50,14,3};
    PhobosSWItemV1 items[40]{};
    for (int i=0; i<40; ++i) items[i].index = 39-i;
    Verify(tables.sw->layout(&options,1920,1080,items,40) == 39 && items[0].index == 0 &&
        items[0].x == 5 && items[0].y == 191 && items[14].x == 85 && items[14].y == 216, "pyramid layout");
    Verify(!tables.sw->layout(&options,1920,300,items,40), "no room");
    Settings settings{};
    YR_SidebarConfigV2 cfg{"GDI", &settings, Read, Localize};
    auto configure = [&]() { return api->prefix.configure_sidebar(state, &cfg); };
    Verify(configure() == (YR_UI_CREDITS|YR_UI_HARVEST|YR_UI_PROGRESS) && api->prefix.credit_step(state, 5000) == 60, "initial flags");
    const auto& x = api->extras;
    Verify(!x.counted(state, &cfg, "A", 1) && x.counted(state, &cfg, "B", 0) && x.counted(state, &cfg, "C", 1), "type override");
    YR_SidebarLabelV2 h{};
    x.harvester(state, 0, 0, &h);
    Verify(!wcscmp(h.text, L"M%0/0") && h.rgb == 0x010203 && h.x == 52 && h.y == 6, "empty and color");
    x.harvester(state, 99, 100, &h);
    Verify(h.rgb == 0xffff00, "99% boundary");
    x.harvester(state, 1, 2, &h);
    Verify(h.rgb == 0xff0000, "50% boundary");
    settings.only = true;
    configure();
    x.harvester(state, 1, 2, &h);
    Verify(!wcscmp(h.text, L"M%2"), "only max");
    settings.hide = true;
    configure();
    x.harvester(state, 1, 2, &h);
    Verify(!wcscmp(h.text, L"M%1"), "hide wins");
    YR_TabV2 tabs[4]{{55,0},{11,27},{0,4},{8,54}};
    x.progress(state, 1, tabs);
    Verify(tabs[0].frame == 0 && tabs[1].frame == 5 && tabs[2].frame == -1 && tabs[3].frame == 7 &&
        tabs[3].x == 115 && tabs[3].y == 196, "frames and offsets");
    settings.gdiMap="no";
    configure();
    x.progress(state,0,tabs);
    Verify(tabs[0].x==22 && tabs[3].x==118,"U052 explicit side override on first side");
    settings.gdiMap="invalid";
    configure();
    x.progress(state,1,tabs);
    Verify(tabs[0].x==28 && tabs[3].x==115,"U052 invalid map inherits configured side");
    settings.gdiMap=nullptr;
    settings.disable = true;
    cfg.side = "Nod";
    Verify(!(configure() & YR_UI_HARVEST), "opt out");
    tabs[0].stage = -1;
    x.progress(state, 1, tabs);
    Verify(tabs[0].frame == -1 && tabs[3].x == 116 && tabs[3].y == 197, "cancel and new side");
    YR_TimerStyleV2 style{};
    x.timer_style(state, &cfg, "A", &style);
    Verify(style.priority == -9 && style.percentage, "timer inherit");
    x.timer_style(state, &cfg, "B", &style);
    Verify(!style.priority && !style.percentage, "timer override");
    wchar_t text[24]{};
    x.timer_text(state, 1, 3, text, 24);
    Verify(!wcscmp(text, L"66.67%"), "precise time");
    x.timer_text(state, 1, 0, text, 24);
    Verify(!wcscmp(text, L"100.00%"), "instant");
    x.timer_text(state, 5, 3, text, 24);
    Verify(!wcscmp(text, L"0.00%"), "clamp");
    Verify(tables.hud->companion == &tables.peer, "configuration preserves peer");
    hooks->disconnect(state);
    Verify(!tables.hud->companion, "disconnect");
    api->prefix.base.stop(state);
    FreeLibrary(lib);
    std::puts("PASS standalone Phobos-x64 P01/P02/P03");
}
