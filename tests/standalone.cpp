// SPDX-License-Identifier: GPL-3.0-or-later
#include <windows.h>
#include "extension.h"
#include <cstdio>
#include <cwchar>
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
    api->prefix.base.stop(state);
    FreeLibrary(lib);
    std::puts("PASS standalone Phobos-x64 P01/P02");
}
