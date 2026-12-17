// SPDX-License-Identifier: GPL-3.0-or-later
// Native counterpart of Phobos-Mix Ext/Sidebar/SWSidebar.
// Configuration and geometry only. The host owns the player, art and commands.
#include "../sdk/sw_sidebar.h"
#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <cwchar>

namespace {
struct Read {
    const YR_SidebarConfigV2& cfg;
    char text[1024]{};

    const char* value(uint32_t src, const char* section, const char* key)
    {
        text[0] = 0;
        if (cfg.read && section && *section)
            cfg.read(cfg.context, src, section, key, text, sizeof(text));
        text[sizeof(text) - 1] = 0;
        return text;
    }
    int number(uint32_t src, const char* section, const char* key, int fallback)
    {
        auto* start = value(src, section, key);
        char* end{};
        errno = 0;
        const long n = std::strtol(start, &end, 10);
        if (errno == ERANGE || start == end || end[std::strspn(end, " \t")]) return fallback;
        return int(n);
    }
    bool flag(uint32_t src, const char* section, const char* key, bool fallback)
    {
        const char* v = value(src, section, key);
        if (!_stricmp(v,"true") || !_stricmp(v,"yes") || !strcmp(v,"1")) return true;
        if (!_stricmp(v,"false") || !_stricmp(v,"no") || !strcmp(v,"0")) return false;
        return fallback;
    }
    bool member(const char* type, const char* key, const char* country, bool fallback)
    {
        const char* p = value(YR_INI_RULES, type, key);
        if (!*p) return fallback;
        if (!country || !*country) return false;
        const auto n = std::strlen(country);
        constexpr const char delimiters[] = ", \t";
        while (*(p += std::strspn(p, delimiters))) {
            const auto len = std::strcspn(p, delimiters);
            if (len == n && !_strnicmp(p, country, n)) return true;
            p += len;
        }
        return false;
    }
    void file(const char* key, char (&out)[128])
    {
        const char* v = value(YR_INI_RULES, cfg.side, key);
        const size_t len = std::strlen(v);
        if (len > 4 && len < sizeof(out) && !_stricmp(v + len - 4, ".pcx") &&
            !std::strstr(v, "..") && !std::strchr(v, ':') && *v != '\\' && *v != '/')
            std::memcpy(out, v, len+1);
    }
};

void __cdecl Configure(const YR_SidebarConfigV2* cfg, PhobosSWOptionsV1* out)
{
    *out = {};
    Read read{*cfg};
    out->fire_keys = read.flag(YR_INI_RULES, "GlobalControls", "SuperWeaponSidebarKeysEnabled", false);
    if (!read.flag(YR_INI_UI, "Sidebar", "SuperWeaponSidebar", false)) return;
    out->enabled = 1;
    out->toggle_key = read.flag(YR_INI_RULES, "GlobalControls", "ToggleSuperWeaponSidebarKeyEnabled", true);
    out->allow_by_default = read.flag(YR_INI_RULES, "AudioVisual", "SuperWeaponSidebar.AllowByDefault", false);
    out->threshold = read.number(YR_INI_PLAYER, "Phobos", "SuperWeaponSidebar.RequiredSignificance", 0);
    out->pyramid = read.flag(YR_INI_UI, "Sidebar", "SuperWeaponSidebar.Pyramid", true);
    out->interval = std::clamp(read.number(YR_INI_UI, "Sidebar", "SuperWeaponSidebar.Interval", 0), 0, 32767);
    out->offset = std::clamp(read.number(YR_INI_UI, "Sidebar", "SuperWeaponSidebar.LeftOffset", 0), 0, out->interval);
    out->height = std::clamp(read.number(YR_INI_UI, "Sidebar", "SuperWeaponSidebar.CameoHeight", 48), 48, 32767);
    out->rows = read.number(YR_INI_UI, "Sidebar", "SuperWeaponSidebar.Max", 0);
    out->columns = read.number(YR_INI_UI, "Sidebar", "SuperWeaponSidebar.MaxColumns", INT_MAX);
}

void __cdecl Skin(const YR_SidebarConfigV2* cfg, PhobosSWArtV1* out)
{
    *out = {};
    Read read{*cfg};
    read.file("SuperWeaponSidebar.TopPCX", out->top);
    read.file("SuperWeaponSidebar.CenterPCX", out->center);
    read.file("SuperWeaponSidebar.BottomPCX", out->bottom);
    read.file("SuperWeaponSidebar.OnPCX", out->on);
    read.file("SuperWeaponSidebar.OffPCX", out->off);
}

int32_t __cdecl Eligible(const YR_SidebarConfigV2* cfg, const PhobosSWOptionsV1* opts,
    const char* country, const char* type, int32_t* priority)
{
    Read read{*cfg};
    *priority = 0;
    if (!opts->enabled || !type || !*type ||
        !read.flag(YR_INI_RULES, type, "SW.ShowCameo", true) ||
        !read.flag(YR_INI_RULES, type, "SuperWeaponSidebar.Allow", opts->allow_by_default != 0) ||
        !read.member(type, "SuperWeaponSidebar.RequiredHouses", country, true) ||
        read.number(YR_INI_RULES, type, "SuperWeaponSidebar.Significance", 0) < opts->threshold)
        return 0;
    *priority = read.member(type, "SuperWeaponSidebar.PriorityHouses", country, false);
    return 1;
}

int32_t __cdecl Layout(const PhobosSWOptionsV1* opts, int32_t width, int32_t height,
    PhobosSWItemV1* items, int32_t count)
{
    if (!items || count < 1 || !opts->enabled || height <= 300 || opts->height < 48 ||
        opts->interval < 0 || opts->interval > 32767 || opts->offset < 0 || opts->offset > opts->interval) return 0;
    const int columnWidth = 60 + opts->interval;
    const int columns = std::min(opts->columns, width / columnWidth);
    const int fit = (height - 300) / opts->height;
    const int rows = opts->rows > 0 ? std::min(opts->rows, fit) : fit;
    if (rows < 1 || columns < 1) return 0;
    // The original native comparator uses <=, so ties need a strict index fallback.
    std::sort(items, items + count, [](const PhobosSWItemV1& a, const PhobosSWItemV1& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        if (a.recharge != b.recharge) return a.recharge < b.recharge;
        const int cmp = std::wcscmp(a.name ? a.name : L"", b.name ? b.name : L"");
        return cmp ? cmp < 0 : a.index < b.index;
    });
    int top = (height - std::min(rows, count) * opts->height) / 2 + (opts->height - 48) / 2;
    int visible = 0;
    for (int col = 0; col < columns && visible < count; ++col) {
        const int capacity = opts->pyramid ? rows - col : rows;
        if (capacity <= 0) break;
        for (int row = 0; row < capacity && visible < count; ++row) {
            auto& slot = items[visible++];
            slot.column = col;
            slot.row = row;
            slot.x = col * columnWidth + opts->offset;
            slot.y = top + row * opts->height;
        }
        if (opts->pyramid) top += opts->height / 2;
    }
    return visible;
}
} // namespace

extern "C" const void* PhobosSWBarAPI()
{
    static constexpr PhobosSWBarV1 api{Configure, Skin, Eligible, Layout};
    return &api;
}
extern "C" uint32_t PhobosSWBarAPISize() { return sizeof(PhobosSWBarV1); }
