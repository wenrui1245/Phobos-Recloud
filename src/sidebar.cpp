// SPDX-License-Identifier: GPL-3.0-or-later
// Native implementation of Phobos-Mix sidebar options (Phobos.INI.cpp,
// Ext/Side/Body.cpp and Misc/Hooks.UI.cpp). No engine C++ objects cross the ABI.
#include "extension.h"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <new>

namespace {
struct Sidebar {
    bool hideTotal = false, onlyTotal = false, percentage = false;
    double harvestYellow = 0.99, harvestRed = 0.50;
    uint32_t harvestGood = YR_TOOLTIP_RGB, harvestWarn = 0xffff00, harvestBad = 0xff0000;
    int hx = 50, hy = 2, offsetX = 0, offsetY = 0, gdi = -1;
    wchar_t harvestLabel[64] = L"\u26cf";
    int limit = 143;
    bool smooth = true, power = false, weeds = false;
    double yellow = 0.75, red = 1.0;
    int px = -70, py = 2, wx = 50, wy = 2;
    uint32_t green = 0x00ff00, warning = 0xffff00, danger = 0xff0000, grey = 0x808080;
    uint32_t weedColor = YR_TOOLTIP_RGB, align = YR_ALIGN_LEFT;
    wchar_t label[64] = L"\u26a1", blackout[64] = L"\u26a1\u274c";
};

int Boolean(const char* v, int fallback) {
    if (!_stricmp(v, "true") || !_stricmp(v, "yes") || !strcmp(v, "1")) return 1;
    if (!_stricmp(v, "false") || !_stricmp(v, "no") || !strcmp(v, "0")) return 0;
    return fallback;
}

struct Options {
    const YR_SidebarConfigV2& config;
    char value[256]{};

    const char* Read(uint32_t source, const char* section, const char* key) {
        value[0] = 0;
        if (section && *section) config.read(config.context, source, section, key, value, sizeof(value));
        value[sizeof(value) - 1] = 0;
        return value;
    }
    bool Enabled(const char* key, bool player = false) {
        const char* v = player ? Read(YR_INI_PLAYER, "Phobos", key) : Read(YR_INI_UI, "Sidebar", key);
        return Boolean(v, player) != 0;
    }
    double Ratio(const char* key, double fallback) {
        const char* v = Read(YR_INI_UI, "Sidebar", key);
        char* end = nullptr;
        const double result = std::strtod(v, &end);
        if (v == end || !std::isfinite(result)) return fallback;
        if (!strcmp(end, "%")) return result / 100.0;
        return *end ? fallback : result;
    }
    const char* Side(const char* key) { return Read(YR_INI_RULES, config.side, key); }
    void Label(const char* key, wchar_t (&out)[64], const char* section = "ToolTips") {
        const char* v = Read(YR_INI_UI, section, key);
        if (!*v || !_stricmp(v, "<none>") || !_stricmp(v, "none") || !config.localize) return;
        const auto* text = config.localize(config.context, v);
        if (text && *text) wcsncpy_s(out, text, _TRUNCATE);
    }
};

bool Number(const char*& p, int& out, bool comma = false)
{
    errno = 0;
    char* end = nullptr;
    const long result = std::strtol(p, &end, 10);
    if (p == end || errno == ERANGE) return false;
    end += std::strspn(end, " \t");
    if (*end != (comma ? ',' : '\0')) return false;
    p = end + (comma ? 1 : 0);
    out = int(result);
    return true;
}

void Offset(const char* v, int& x, int& y)
{
    int dx, dy;
    if (Number(v, dx, true) && Number(v, dy) && dx >= -32000 && dx <= 32000 && dy >= -32000 && dy <= 32000) {
        x += dx;
        y += dy;
    }
}

void Color(const char* v, uint32_t& rgb)
{
    int r, g, b;
    if (Number(v, r, true) && Number(v, g, true) && Number(v, b) &&
        unsigned(r) <= 255 && unsigned(g) <= 255 && unsigned(b) <= 255)
        rgb = (r << 16) | (g << 8) | b;
}

int32_t __cdecl Start(const YR_ExtensionHostV1* host, void** state)
{
    if (!host || host->struct_size < sizeof(*host) || host->abi_version != YR_EXTENSION_ABI_V2 || !state) return 1;
    *state = new (std::nothrow) Sidebar;
    if (!*state) return 1;
    if (host->log) host->log(host->log_context, "Phobos-x64 P01: sidebar extension ready (ABI 2)");
    return 0;
}

void __cdecl Stop(void* state) { delete static_cast<Sidebar*>(state); }

uint32_t __cdecl Configure(void* state, const YR_SidebarConfigV2* config)
{
    auto& s = *static_cast<Sidebar*>(state);
    s = Sidebar{};
    if (!config || !config->read) return 0;
    Options ini{*config};
    const char* step = ini.Read(YR_INI_UI, "Sidebar", "CreditsIndicator.MaxStep");
    Number(step, s.limit);
    const char* smooth = ini.Read(YR_INI_UI, "Sidebar", "CreditsIndicator.Smooth");
    s.smooth = _stricmp(smooth, "no") && _stricmp(smooth, "false") && strcmp(smooth, "0");
    uint32_t inputs = (!s.smooth || s.limit != 143) ? YR_UI_CREDITS : 0;
    s.power = ini.Enabled("PowerDelta.Show") && ini.Enabled("ShowPowerDelta", true);
    s.weeds = ini.Enabled("WeedsCounter.Show") && ini.Enabled("ShowWeedsCounter", true);
    if (s.power) {
        inputs |= YR_UI_POWER;
        s.yellow = ini.Ratio("PowerDelta.ConditionYellow", s.yellow);
        s.red = ini.Ratio("PowerDelta.ConditionRed", s.red);
        ini.Label("PowerLabel", s.label);
        ini.Label("PowerBlackoutLabel", s.blackout);
        Offset(ini.Side("Sidebar.PowerDelta.Offset"), s.px, s.py);
        Color(ini.Side("Sidebar.PowerDelta.ColorGreen"), s.green);
        Color(ini.Side("Sidebar.PowerDelta.ColorYellow"), s.warning);
        Color(ini.Side("Sidebar.PowerDelta.ColorRed"), s.danger);
        Color(ini.Side("Sidebar.PowerDelta.ColorGrey"), s.grey);
        const char* align = ini.Side("Sidebar.PowerDelta.Align");
        if (!_stricmp(align, "right")) s.align = YR_ALIGN_RIGHT;
        if (!_stricmp(align, "center") || !_stricmp(align, "centre")) s.align = YR_ALIGN_CENTER;
    }
    if (s.weeds) {
        inputs |= YR_UI_WEEDS;
        Offset(ini.Side("Sidebar.WeedsCounter.Offset"), s.wx, s.wy);
        Color(ini.Side("Sidebar.WeedsCounter.Color"), s.weedColor);
    }
    s.percentage = Boolean(ini.Read(YR_INI_RULES, "AudioVisual", "SuperWeaponTimer.Percentage"), 0) != 0;
    if (ini.Enabled("HarvesterCounter.Show") && ini.Enabled("ShowHarvesterCounter", true)) {
        inputs |= YR_UI_HARVEST;
        s.harvestYellow = ini.Ratio("HarvesterCounter.ConditionYellow", s.harvestYellow);
        s.harvestRed = ini.Ratio("HarvesterCounter.ConditionRed", s.harvestRed);
        ini.Label("HarvesterCounter.Label", s.harvestLabel, "Sidebar");
        Offset(ini.Side("Sidebar.HarvesterCounter.Offset"), s.hx, s.hy);
        s.hideTotal = Boolean(ini.Side("Sidebar.HarvesterCounter.HideMaxValue"), 0) != 0;
        s.onlyTotal = Boolean(ini.Side("Sidebar.HarvesterCounter.OnlyMaxValue"), 0) != 0;
        Color(ini.Side("Sidebar.HarvesterCounter.ColorGreen"), s.harvestGood);
        Color(ini.Side("Sidebar.HarvesterCounter.ColorYellow"), s.harvestWarn);
        Color(ini.Side("Sidebar.HarvesterCounter.ColorRed"), s.harvestBad);
    }
    if (ini.Enabled("ProducingProgress.Show")) {
        inputs |= YR_UI_PROGRESS;
        s.gdi = Boolean(ini.Side("Sidebar.GDIPositions"), -1);
        Offset(ini.Side("Sidebar.ProducingProgress.Offset"), s.offsetX, s.offsetY);
    }
    return inputs;
}

int32_t __cdecl Step(void* state, int32_t distance)
{
    const auto& s = *static_cast<const Sidebar*>(state);
    const int step = s.smooth ? std::max(1, distance / 8) : distance;
    return s.limit > 0 ? std::min(s.limit, step) : step;
}

void __cdecl Labels(void* state, const YR_SidebarValuesV2* v, YR_SidebarLabelsV2* out)
{
    const auto& s = *static_cast<const Sidebar*>(state);
    if (s.power && v->has_buildings) {
        auto& p = out->power;
        p.x = s.px;
        p.y = s.py;
        p.alignment = s.align;
        if (v->blackout) {
            p.rgb = s.grey;
            wcscpy_s(p.text, s.blackout);
        } else {
            const double ratio = v->output ? double(v->drain) / v->output : v->drain ? s.red * 2 : s.yellow;
            p.rgb = ratio < s.yellow ? s.green : ratio <= s.red ? s.warning : s.danger;
            swprintf_s(p.text, L"%ls%+lld", s.label, int64_t(v->output) - v->drain);
        }
    }
    if (s.weeds) {
        auto& w = out->weeds;
        w.x = s.wx;
        w.y = s.wy;
        w.rgb = s.weedColor;
        w.alignment = YR_ALIGN_CENTER;
        swprintf_s(w.text, L"%d", v->weeds);
    }
}
int32_t __cdecl Counted(void*, const YR_SidebarConfigV2* config, const char* type, int32_t normal)
{
    Options ini{*config};
    return Boolean(ini.Read(YR_INI_RULES, type, "Harvester.Counted"), normal);
}

void __cdecl Harvest(void* state, int32_t active, int32_t total, YR_SidebarLabelV2* out)
{
    const auto& s = *static_cast<Sidebar*>(state);
    const double ratio = total > 0 ? double(active) / total : 1.0;
    out->rgb = ratio > s.harvestYellow ? s.harvestGood : ratio > s.harvestRed ? s.harvestWarn : s.harvestBad;
    out->x = s.hx;
    out->y = s.hy;
    out->alignment = YR_ALIGN_CENTER;
    if (s.hideTotal || s.onlyTotal)
        swprintf_s(out->text, L"%ls%d", s.harvestLabel, s.hideTotal ? active : total);
    else
        swprintf_s(out->text, L"%ls%d/%d", s.harvestLabel, active, total);
}

void __cdecl Progress(void* state, int32_t side, YR_TabV2* tabs)
{
    const auto& s = *static_cast<Sidebar*>(state);
    const bool allied = s.gdi < 0 ? side == 0 : s.gdi != 0;
    for (int i = 0; i < 4; ++i) {
        auto& t = tabs[i];
        t.x = s.offsetX + (allied ? 26 + i * 29 : 20 + i * 32);
        t.y = s.offsetY + 197;
        t.frame = t.frames > 0 && t.stage >= 0
            ? int(int64_t(std::min(54, t.stage)) * (t.frames - 1) / 54) : -1;
    }
}

void __cdecl TimerStyle(void* state, const YR_SidebarConfigV2* config, const char* type, YR_TimerStyleV2* style)
{
    Options ini{*config};
    const char* priority = ini.Read(YR_INI_RULES, type, "ShowTimer.Priority");
    style->priority = 0;
    Number(priority, style->priority);
    style->percentage = Boolean(ini.Read(YR_INI_RULES, type, "ShowTimer.Percentage"), static_cast<Sidebar*>(state)->percentage);
}

void __cdecl TimerText(void*, int32_t remaining, int32_t duration, wchar_t* text, uint32_t capacity)
{
    const double fraction = duration > 0 ? std::clamp(1.0 - double(remaining) / duration, 0.0, 1.0) : 1.0;
    if (text && capacity) _snwprintf_s(text, capacity, _TRUNCATE, L"%.2f%%", fraction * 100.0);
}
} // namespace

extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t version)
{
    static const YR_ExtensionApiV2Display api = {
        {{sizeof(YR_ExtensionApiV2Display), YR_EXTENSION_ABI_V2, Start, Stop, nullptr}, Configure, Step, Labels},
        {Counted, Harvest, Progress, TimerStyle, TimerText}
    };
    return version == YR_EXTENSION_ABI_V2 ? &api.prefix.base : nullptr;
}
