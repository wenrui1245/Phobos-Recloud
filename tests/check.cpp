// SPDX-License-Identifier: GPL-3.0-or-later
#include "extension_host.h"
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
#include "rule_views.inc"
#include "phase3_rules.inc"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

namespace {
void Check(bool condition, const char* reason)
{
    if (condition) return;
    std::fprintf(stderr, "Phobos-x64: %s\n", reason);
    std::exit(EXIT_FAILURE);
}
struct Settings {
    const char* limit = "";
    const char* smooth = "";
    bool show = false;
    bool overrideOff = false;
    int reads = 0;
};

int32_t __cdecl Read(void* ctx, uint32_t source, const char* section, const char* key, char* dst, uint32_t n)
{
    auto& options = *static_cast<Settings*>(ctx);
    ++options.reads;
    const char* value = "";
    if (source == YR_INI_UI && !strcmp(section, "Sidebar")) {
        if (!strcmp(key, "CreditsIndicator.MaxStep")) value = options.limit;
        if (!strcmp(key, "CreditsIndicator.Smooth")) value = options.smooth;
        if (!strcmp(key, "PowerDelta.Show") || !strcmp(key, "WeedsCounter.Show")) value = options.show ? "yes" : "no";
        if (!strcmp(key, "PowerDelta.ConditionYellow")) value = "80%";
        if (!strcmp(key, "PowerDelta.ConditionRed")) value = "1.05";
    } else if (source == YR_INI_PLAYER && !strcmp(section, "Phobos") && options.overrideOff) {
        if (!strcmp(key, "ShowPowerDelta") || !strcmp(key, "ShowWeedsCounter")) value = "false";
    } else if (source == YR_INI_RULES && !strcmp(section, "Nod")) {
        if (!strcmp(key, "Sidebar.PowerDelta.Offset")) value = "4, -1";
        if (!strcmp(key, "Sidebar.PowerDelta.ColorGreen")) value = "8, 9,10";
        if (!strcmp(key, "Sidebar.PowerDelta.ColorRed")) value = "300,0,1";
        if (!strcmp(key, "Sidebar.PowerDelta.Align")) value = "centre";
        if (!strcmp(key, "Sidebar.WeedsCounter.Offset")) value = "-10,2";
        if (!strcmp(key, "Sidebar.WeedsCounter.Color")) value = "128,0,255";
    } else if (source == YR_INI_UI && !strcmp(section, "ToolTips")) {
        if (!strcmp(key, "PowerLabel")) value = "TXT_GRID";
    }
    return std::snprintf(dst, n, "%s", value);
}

const wchar_t* __cdecl Localize(void*, const char* key)
{
    return !strcmp(key, "TXT_GRID") ? L"Grid%" : nullptr;
}
}

int wmain(int argc, wchar_t** argv)
{
    Check(argc == 2, "DLL required");
    GameExtensions::Module game(nullptr);
    Check(_wputenv_s(L"YR_X64_EXTENSION", argv[1]) == 0, "configuration");
    game.Load_Configured();
    CheckRuleViews(game,Check);
    CheckPhase3Rules(game,Check);
    CheckRaidService(static_cast<const PhobosTeamRaidV1*>(game.FindService(PH_TEAM_RAID_SERVICE,1,sizeof(PhobosTeamRaidV1))),Check);
    CheckCombatService(static_cast<const PhobosTeamCombatV1*>(game.FindService(PH_TEAM_COMBAT_SERVICE,1,sizeof(PhobosTeamCombatV1))),Check);
    CheckFlowServices(
        static_cast<const PhobosTeamFlowV1*>(game.FindService(PH_TEAM_FLOW_SERVICE,1,sizeof(PhobosTeamFlowV1))),
        static_cast<const PhobosTeamRepairV1*>(game.FindService(PH_TEAM_REPAIR_SERVICE,1,sizeof(PhobosTeamRepairV1))),
        static_cast<const PhobosTeamChronoV1*>(game.FindService(PH_TEAM_CHRONO_SERVICE,1,sizeof(PhobosTeamChronoV1))),Check);
    CheckTeamScripts(
        static_cast<const PhobosTeamOrdersV1*>(game.FindService(PH_TEAM_ORDERS_SERVICE,1,sizeof(PhobosTeamOrdersV1))),
        static_cast<const PhobosTeamLoadV1*>(game.FindService(PH_TEAM_LOAD_SERVICE,1,sizeof(PhobosTeamLoadV1))),
        static_cast<const PhobosMapActionsV1*>(game.FindService(PH_MAP_ACTIONS_SERVICE,1,sizeof(PhobosMapActionsV1))),Check);
    const auto* placing=static_cast<const PhobosPlacingV1*>(game.FindService(
        PH_PLACING_SERVICE,1,sizeof(PhobosPlacingV1)));
    CheckPlacing(placing,Check);
    CheckProviderRules(Check);
    CheckAutoPlace(static_cast<const PhobosPlacingAutoV1*>(game.FindService(
        PH_PLACING_SERVICE,1,sizeof(PhobosPlacingAutoV1))),Check);
    Check(placing && !game.FindService(PH_PLACING_SERVICE,2,sizeof(PhobosPlacingV1)) &&
        !game.FindService(PH_PLACING_SERVICE,1,placing->struct_size+1),"evacuation ABI fallback");
    const auto* adjacency=static_cast<const PhobosAdjacencyV1*>(
        game.FindService(PH_ADJACENCY_SERVICE,1,sizeof(PhobosAdjacencyV1)));
    Check(adjacency && adjacency->flags && !adjacency->flags(0) &&
        !game.FindService(PH_ADJACENCY_SERVICE,2,sizeof(PhobosAdjacencyV1)) &&
        !game.FindService(PH_ADJACENCY_SERVICE,1,sizeof(PhobosAdjacencyV1)+1),"adjacency ABI and fallback");
    CheckBuildLimits(static_cast<const PhobosBuildLimitsV1*>(game.FindService(
        PH_BUILD_LIMITS_SERVICE,1,sizeof(PhobosBuildLimitsV1))),Check);
    CheckBanner(static_cast<const PhobosBannerV1*>(game.FindService(
        PH_BANNER_SERVICE,1,sizeof(PhobosBannerV1))),Check);
    CheckDropCrate(static_cast<const PhobosDropCrateV1*>(game.FindService(
        PH_DROP_CRATE_SERVICE,1,sizeof(PhobosDropCrateV1))),Check);
    CheckMission(static_cast<const PhobosMissionV1*>(game.FindService(
        PH_MISSION_SERVICE,1,sizeof(PhobosMissionV1))),Check);
    CheckHouseActions(static_cast<const PhobosHouseActionsV1*>(game.FindService(
        PH_HOUSE_ACTIONS_SERVICE,1,sizeof(PhobosHouseActionsV1))),Check);
    CheckStrike(static_cast<const PhobosMapStrikeV1*>(game.FindService(
        PH_STRIKE_SERVICE,1,sizeof(PhobosMapStrikeV1))),Check);
    CheckMapEvents(static_cast<const PhobosMapEventsV1*>(game.FindService(
        PH_MAP_EVENTS_SERVICE,1,sizeof(PhobosMapEventsV1))),Check);
    CheckMapVariables(static_cast<const PhobosMapVariablesV1*>(game.FindService(
        PH_MAP_VARIABLES_SERVICE,1,sizeof(PhobosMapVariablesV1))),Check);
    Check(game.HasSidebar() && game.NeedsSidebar(1, 1), "V2 activation");
    Settings opts;
    const YR_SidebarConfigV2 config{"Nod", &opts, Read, Localize};
    game.ConfigureSidebar(1, 1, config);
    Check(!game.Inputs() && game.CreditStep(5000, 143) == 143, "unconfigured native fallback");
    opts = {"60", "yes", true};
    game.ConfigureSidebar(1, 1, config);
    const int reads = opts.reads;
    Check(game.CreditStep(5000, 143) == 60 && game.CreditStep(80, 10) == 10 &&
        game.CreditStep(1, 1) == 1, "credit cap and minimum");
    bool dirty;
    auto label = [&] (int output, int drain, int blackout = 0, int present = 1, bool hidden = false) {
        return game.Labels({output, drain, blackout, present, 42}, hidden, dirty);
    };
    auto first = label(100, 79);
    Check(dirty && first.power.rgb == 0x08090a && !wcscmp(first.power.text, L"Grid%+21") &&
        first.power.x == -66 && first.power.y == 1 && first.power.alignment == YR_ALIGN_CENTER, "power label");
    Check(first.weeds.x == 40 && first.weeds.y == 4 && first.weeds.rgb == 0x8000ff &&
        !wcscmp(first.weeds.text, L"42"), "weed label");
    label(100, 79);
    Check(!dirty && opts.reads == reads, "no reformatting or INI reads");
    Check(label(100, 80).power.rgb == 0xffff00 && label(100, 105).power.rgb == 0xffff00 &&
        label(100, 106).power.rgb == 0xff0000, "threshold equality and malformed color");
    Check(label(0, 0).power.rgb == 0xffff00 && label(0, 1).power.rgb == 0xff0000 &&
        !wcscmp(label(0, 1).power.text, L"Grid%-1"), "zero output");
    Check(label(1, 1, 1).power.rgb == 0x808080 && !wcscmp(label(1, 1, 1).power.text, L"\u26a1\u274c"), "blackout");
    Check(!label(1, 1, 0, 0).power.text[0] && !label(1, 1, 0, 1, true).weeds.text[0] &&
        label(1, 1).power.text[0] && dirty, "no buildings / defeat / return");
    Check(!game.NeedsSidebar(1, 1) && game.NeedsSidebar(2, 1) && game.NeedsSidebar(1, 0), "reload boundaries");
    game.ConfigureSidebar(2, 0, {"GDI", &opts, Read, nullptr});
    Check(label(100, 79).power.x == -70 && label(100, 79).weeds.rgb == YR_TOOLTIP_RGB &&
        !wcscmp(label(100, 79).power.text, L"\u26a1+21"), "clear side overrides");
    opts = {"60", "false", true, true};
    game.ConfigureSidebar(2, 1, config);
    Check(game.Inputs() == YR_UI_CREDITS && game.CreditStep(80, 10) == 60 &&
        game.CreditStep(7, 1) == 7 && !label(0, 0).power.text[0], "user opt-out and fixed step");
    opts.limit = "0";
    game.ConfigureSidebar(2, 1, config);
    Check(game.CreditStep(2000, 143) == 2000, "immediate");
    opts = {"-1", "true"};
    game.ConfigureSidebar(2, 1, config);
    Check(game.CreditStep(2000, 143) == 250, "uncapped smooth");
    game.Stop();
    Check(!game.HasSidebar() && !game.Inputs() && game.CreditStep(2000, 143) == 143, "unload");
    Check(!game.Load(argv[1]) && game.NeedsSidebar(2, 1), "fresh instance");
    game.Stop();
    std::puts("PASS Phobos-x64 native sidebar ABI and display options");
}
