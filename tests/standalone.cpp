// SPDX-License-Identifier: GPL-3.0-or-later
#include <windows.h>
#include "extension.h"
#include "selected_display.h"
#include "factory_bars.h"
#include "sw_sidebar.h"
#include "companion_ui.h"
#include "tooltip_api.h"
#include "cameo_order.h"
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
}
struct Settings {
    bool hide, only, disable;
};
int32_t __cdecl Read(void* context, uint32_t source, const char* section, const char* key, char* dest, uint32_t n)
{
    const auto& opts = *static_cast<Settings*>(context);
    const char* result = "";
    if (source == YR_INI_UI && !strcmp(section, "Sidebar")) {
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
#include "techno_policy.inc"
#include "map_variables.inc"
#include "map_events.inc"
#include "strike.inc"
#include "house_actions.inc"
#include "mission.inc"
#include "build_limits.inc"
#include "placing_check.inc"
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

int wmain(int argc, wchar_t** argv)
{
    Verify(argc == 2, "DLL argument");
    auto lib = LoadLibraryW(argv[1]);
    Verify(lib != nullptr, "LoadLibrary");
    auto query = reinterpret_cast<YR_ExtensionQuery>(GetProcAddress(lib, YR_EXTENSION_QUERY_EXPORT));
    Verify(query && !query(1), "ABI");
    auto api = reinterpret_cast<const YR_ExtensionApiV2Display*>(query(2));
    Verify(api && api->prefix.base.struct_size >= sizeof(*api), "V2 display");
    YR_ExtensionHostV1 host{sizeof(host), 2};
    void* state{};
    Verify(!api->prefix.base.start(&host, &state), "start");
    auto services = reinterpret_cast<YR_ExtensionServicesQuery>(GetProcAddress(lib, YR_SERVICES_QUERY_EXPORT));
    Verify(services && !services(2) && services(1), "versioned services");
    auto hooks = services(1);
    struct Tables {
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
        const PhobosAdjacencyV1* adjacency{};
        const PhobosBuildLimitsV1* limits{};
        const PhobosBannerV1* banners{};
        const PhobosDropCrateV1* drops{};
        const PhobosSelectedV1* selected{};
        const YR_FactoryBarsV1* factory{};
        const PhobosSWBarV1* sw{};
        const PhobosHudV1* hud{};
        const PhobosTooltipV1* tips{};
        const PhobosCameoOrderV1* order{};
        KaleidoscopeHudV1 peer{sizeof(KaleidoscopeHudV1)};
    } tables;
    YR_ServicesV1 registry{sizeof(registry), 1, &tables,
        [](void* ctx, const char* name, uint32_t version, const void* table, uint32_t bytes) -> int32_t {
            auto& t = *static_cast<Tables*>(ctx);
            if (!table || version != 1) return 1;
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
            if (!strcmp(name,PH_TECHNO_POLICY_SERVICE) && bytes == sizeof(*t.policy))
                t.policy = static_cast<const PhobosTechnoPolicyV1*>(table);
            if (!strcmp(name,"Phobos.SelectedDisplay") && bytes == sizeof(*t.selected))
                t.selected = static_cast<const PhobosSelectedV1*>(table);
            if (!strcmp(name,YR_FACTORY_BARS_SERVICE) && bytes == sizeof(*t.factory))
                t.factory = static_cast<const YR_FactoryBarsV1*>(table);
            if (!strcmp(name,"Phobos.SWSidebar") && bytes == sizeof(*t.sw))
                t.sw = static_cast<const PhobosSWBarV1*>(table);
            if (!strcmp(name,"Phobos.Tooltips") && bytes == sizeof(*t.tips))
                t.tips = static_cast<const PhobosTooltipV1*>(table);
            if (!strcmp(name,"Phobos.CameoOrder") && bytes == sizeof(*t.order))
                t.order = static_cast<const PhobosCameoOrderV1*>(table);
            if (!strcmp(name,"Phobos.HUD") && bytes == sizeof(*t.hud))
                t.hud = static_cast<const PhobosHudV1*>(table);
            return 0;
        },
        [](void* ctx, const char* name, uint32_t version, uint32_t bytes) -> const void* {
            auto& peer = static_cast<Tables*>(ctx)->peer;
            return !strcmp(name,"Kaleidoscope.HUD") && version == 1 && bytes <= sizeof(peer) ? &peer : nullptr;
        }};
    Verify(!hooks->publish(state,&registry) && tables.hud && tables.sw && tables.selected && tables.factory,
        "HUD tables");
    Verify(tables.order && tables.tips, "ordering and tooltip services");
    Verify(tables.policy != nullptr, "techno policy published");
    CheckTechnoPolicy(*tables.policy);
    CheckStrike(tables.strike,Verify);
    CheckHouseActions(tables.house,Verify);
    CheckMission(tables.mission,Verify);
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
    tables.peer.struct_size = 1;
    Verify(!hooks->connect(state,&registry) && !tables.hud->companion, "short companion rejected");
    hooks->disconnect(state);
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
