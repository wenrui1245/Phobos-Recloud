// SPDX-License-Identifier: GPL-3.0-or-later
#include "rule_views.h"
// Local-only policy for Phobos-Mix SelectedButton/SelectedInfoClass.
#include "../sdk/selected_display.h"
#include "../sdk/factory_bars.h"
#include <string_view>
#include <algorithm>
#include <cerrno>
#include <cctype>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <cstdio>

namespace {
struct Reader {
    const YR_SidebarConfigV2* cfg;
    char tmp[128]{};
    const char* Get(uint32_t source, const char* section, const char* key) {
        tmp[0] = 0;
        if (cfg && cfg->read && section && *section)
            cfg->read(cfg->context, source, section, key, tmp, sizeof tmp);
        tmp[sizeof tmp - 1] = 0;
        return !_stricmp(tmp, "<none>") || !_stricmp(tmp, "none") ? "" : tmp;
    }
    void Art(const char* key, char (&out)[128], bool ui = false) {
        strcpy_s(out, ui ? Get(YR_INI_UI, "Sidebar", key) : Get(YR_INI_RULES, cfg ? cfg->side : "", key));
    }
};

int Yes(const char* value)
{
    return !_stricmp(value, "true") || !_stricmp(value, "yes") || !strcmp(value, "1");
}
int Number(const char* value, int fallback)
{
    char* end{};
    long parsed = strtol(value, &end, 10);
    return end != value && !*end ? int(parsed) : fallback;
}
int FactoryNumber(const char* value, int fallback)
{
    char* end{};
    errno = 0;
    const size_t length = strlen(value);
    const bool hex = *value != '$' && length && (value[length - 1] == 'h' || value[length - 1] == 'H');
    const char* digits = *value == '$' ? value + 1 : value;
    const long parsed = strtol(digits, &end, hex ? 16 : 10);
    return end != digits && errno != ERANGE && parsed >= INT_MIN && parsed <= INT_MAX ?
        int(parsed) : fallback;
}
int FactoryBool(const char* value)
{
    switch (std::toupper(static_cast<unsigned char>(*value))) {
        case '1': case 'T': case 'Y': return 1;
        case '0': case 'F': case 'N': return 0;
        default: return -1;
    }
}
bool FactoryPoint(const char* value, int& x, int& y)
{
    char* end{};
    errno = 0;
    const long first = strtol(value,&end,10);
    if (end == value || errno == ERANGE || first < INT_MIN || first > INT_MAX) return false;
    while (*end == ' ' || *end == '\t') ++end;
    if (*end != ',') return false;
    char* second = end + 1;
    end = second;
    errno = 0;
    const long tail = strtol(second,&end,10);
    if (end == second || errno == ERANGE || tail < INT_MIN || tail > INT_MAX) return false;
    x = int(first);
    y = int(tail);
    return true;
}

// Phobos-Mix Rules/Body.cpp. Observers bypass the mask at draw time.
int FactoryVisibility(std::string_view s, int fallback) noexcept
{
    int mask = 0;
    if (s.empty()) return fallback;
    for (;;) {
        const auto comma = s.find(',');
        auto t = s.substr(0,comma);
        const auto first = t.find_first_not_of(" \t\r\n");
        if (first == t.npos) return fallback;
        t = t.substr(first,t.find_last_not_of(" \t\r\n")-first+1);
        const auto is = [t](const char* name) {
            return t.size() == strlen(name) && !_strnicmp(t.data(),name,t.size());
        };
        if (is("all")) mask |= 7;
        else if (is("team") || is("allies")) mask |= 3;
        else if (is("owner") || is("self")) mask |= 1;
        else if (is("enemies") || is("enemy")) mask |= 4;
        else if (!is("observer") && !is("observers") && !is("none")) return fallback;
        if (comma == s.npos) return mask;
        s.remove_prefix(comma+1);
    }
}

void __cdecl FactoryStyle(const YR_SidebarConfigV2* cfg, YR_FactoryStyleV1* out) noexcept
{
    if (!out) return;
    *out = {};
    out->visibility = 7; // v1 exposes owner, ally and enemy. Observers bypass this mask.
    out->frame = 3;
    strcpy_s(out->shape, "pips.shp");
    if (!cfg || !cfg->read) return;
    for (const auto layer : {YR_INI_RULES,YR_INI_MAP}) {
        char buf[512]{};
        auto get = [&](const char* key) {
            buf[0] = 0;
            cfg->read(cfg->context,layer,"AudioVisual",key,buf,sizeof buf);
            buf[sizeof(buf)-1] = 0;
            return *buf != 0;
        };
        if (get("FactoryProgressDisplay")) {
            const int enabled = FactoryBool(buf);
            if (enabled >= 0) out->enabled = enabled;
        }
        if (get("FactoryProgressDisplay.VisibleToHouses")) out->visibility = FactoryVisibility(buf,out->visibility);
        if (get("FactoryProgressDisplay.Pips")) out->frame = FactoryNumber(buf,out->frame);
        int x{},y{};
        if (get("FactoryProgressDisplay.Offset") && FactoryPoint(buf,x,y)) {
            out->x = x;
            out->y = y;
        }
        if (get("ProgressDisplay.Buildings.PipsShape")) {
            const bool native = !*buf || !_stricmp(buf,"none") || !_stricmp(buf,"<none>");
            const size_t length = strlen(buf);
            const bool suffix = length >= 4 && !_stricmp(buf+length-4,".shp");
            const size_t needed = length + (suffix ? 0 : 4);
            if (native) strcpy_s(out->shape, "pips.shp");
            else if (needed < sizeof out->shape) {
                strcpy_s(out->shape, buf);
                if (!suffix) strcat_s(out->shape, ".shp");
            }
        }
    }
}

void __cdecl Configure(const YR_SidebarConfigV2* cfg, PhobosSelectedOptions* out)
{
    Reader r{cfg};
    *out = {};
    out->enabled = Yes(r.Get(YR_INI_PLAYER, "Phobos", "SelectedDisplay.Enable"));
    out->expand = Yes(r.Get(YR_INI_PLAYER, "Phobos", "SelectedDisplay.Expand"));
    out->maxCameos = std::clamp(Number(r.Get(YR_INI_PLAYER, "Phobos", "SelectedDisplay.MaxCameo"), 10), 5, 20);
    out->ingameTimer = Yes(r.Get(YR_INI_RULES, "AudioVisual", "SelectedIngameTimer"));
    r.Art("SelectedInfo.PanelPCX", out->panel);
    r.Art("SelectedInfo.EmblemPCX", out->emblem);
    r.Art("SelectedInfo.Bottom", out->bottom);
    r.Art("SelectedInfo.Main", out->main);
    r.Art("SelectedInfo.Toggle", out->toggle);
    r.Art("SelectedInfo.Palette", out->palette);
    r.Art("SelectedDisplay.ProtocolButton", out->protocol, true);
    r.Art("SelectedDisplay.ProtocolButtonPalette", out->protocolPalette, true);
}

int ValueKind(const char* key, int fallback)
{
    if (!*key) return fallback;
    if (!_stricmp(key,"Health")) return PH_VALUE_HP;
    if (!_stricmp(key,"Ammo")) return PH_VALUE_AMMO;
    if (!_stricmp(key,"Passengers")) return PH_VALUE_PASSENGERS;
    if (!_stricmp(key,"Tiberium") || !_stricmp(key,"Storage")) return PH_VALUE_STORAGE;
    if (!_stricmp(key,"MindControl")) return PH_VALUE_MIND_CONTROL;
    if (!_stricmp(key,"Spawns")) return PH_VALUE_SPAWNS;
    if (!_stricmp(key,"Experience")) return PH_VALUE_EXPERIENCE;
    if (!_stricmp(key,"Occupants")) return PH_VALUE_OCCUPANTS;
    if (!_stricmp(key,"GattlingStage")) return PH_VALUE_GATTLING_STAGE;
    if (!_stricmp(key,"ROF")) return PH_VALUE_ROF;
    if (!_stricmp(key,"Reload")) return PH_VALUE_RELOAD;
    if (!_stricmp(key,"SpawnTimer")) return PH_VALUE_SPAWN_TIMER;
    if (!_stricmp(key,"GattlingTimer")) return PH_VALUE_GATTLING_TIMER;
    if (!_stricmp(key,"ProduceCash")) return PH_VALUE_CASH;
    if (!_stricmp(key,"SuperWeapon")) return PH_VALUE_SUPER;
    if (!_stricmp(key,"IronCurtain")) return PH_VALUE_IRON;
    if (!_stricmp(key,"TemporalLife")) return PH_VALUE_TEMPORAL;
    if (!_stricmp(key,"FactoryProcess")) return PH_VALUE_FACTORY;
    return PH_VALUE_NONE;
}

void __cdecl Type(const YR_SidebarConfigV2* cfg, const char* section, PhobosSelectedType* out)
{
    Reader r{cfg};
    *out = {};
    if (!section || !*section) return;
    const char* group = r.Get(YR_INI_RULES, section, "GroupAs");
    strncpy_s(out->group, *group ? group : section, _TRUNCATE);
    for (char* p = out->group; *p; ++p)
        if (*p >= 'a' && *p <= 'z') *p -= 'a' - 'A';
    auto line = [&](PhobosSelectedLine& item, bool top) {
        const char* type = r.Get(YR_INI_RULES, section, top ? "SelectedInfo.UpperType" : "SelectedInfo.BelowType");
        item.value = ValueKind(type,top ? PH_VALUE_NONE : PH_VALUE_HP);
        if (top) item.color = 0x9999ff;
        item.divisor = std::max(1, Number(r.Get(YR_INI_RULES, section,
            top ? "SelectedInfo.UpperDivisor" : "SelectedInfo.BelowDivisor"), 1));
        int red, green, blue;
        const char* color = r.Get(YR_INI_RULES, section, top ? "SelectedInfo.UpperColor" : "SelectedInfo.BelowColor");
        if (sscanf_s(color, "%d ,%d ,%d", &red, &green, &blue) == 3 &&
            unsigned(red) <= 255 && unsigned(green) <= 255 && unsigned(blue) <= 255)
            item.color = (red << 16) | (green << 8) | blue;
    };
    line(out->upper, true);
    line(out->below, false);
}

void __cdecl Details(const YR_SidebarConfigV2* cfg, const char* section, const char* image, PhobosSelectedDetails* out)
{
    *out = {};
    Type(cfg,section,&out->fields);
    Reader r{cfg};
    auto index = [&](const char* key) { return std::max(0,Number(r.Get(YR_INI_RULES,section,key),0)); };
    out->upperIndex = index("SelectedInfo.UpperIndex");
    out->belowIndex = index("SelectedInfo.BelowIndex");
    out->cameoIndex = index("SelectedInfo.CameoIndex");
    out->cameoValue = ValueKind(r.Get(YR_INI_RULES,section,"SelectedInfo.CameoType"),PH_VALUE_AMMO);
    const char* art = r.Get(PH_SELECTED_ART,image,"CameoPCX.SelectedInfo");
    const auto len = strlen(art);
    if (len > 4 && !_stricmp(art+len-4,".pcx") && !strstr(art,"..") && !strchr(art,':')
        && *art != '/' && *art != '\\') strcpy_s(out->selectedPCX,art);
}

void __cdecl Layout(const PhobosSelectedOptions* opt, const PhobosSelectedView* v, PhobosSelectedLayout* result)
{
    auto& l = *result;
    l = {};
    l.protocolX = -1;
    const int available = v->width - 150;
    if (available < 253 || v->height < 132) return;
    const bool enabled = opt->enabled != 0;
    l.multi = enabled && v->selected > 1;
    const int controls = l.multi ? 36 : 0;
    if (253 + controls > available) return;
    const bool skin = v->panelWidth >= 253 && v->panelWidth <= 440 && v->panelWidth <= available - controls;
    l.bottom = v->height - (skin ? 28 : 32);
    l.extra = skin ? v->panelWidth - 253 : 0;
    l.footer = enabled ? 253 + l.extra + controls : 17;
    l.toggleX = enabled ? 238 + l.extra : 2;
    l.panel = enabled && !l.multi && (v->selected || !v->observer) &&
        (skin || v->hasEmblem || (v->selected && v->hasMain));
    l.grouped = l.multi && v->groups > 1 && v->groups <= v->selected && !opt->expand;
    if (l.multi) {
        const int count = l.grouped ? v->groups : v->selected;
        l.visible = std::min({count, std::clamp(opt->maxCameos,5,20), available / 60});
        l.lastStart = count - l.visible;
        l.first = std::clamp(v->start, 0, l.lastStart);
    }
    l.width = std::max(l.footer, l.visible * 60);
    l.height = l.panel ? 100 : l.multi ? 69 : 21;
    if (enabled && !v->observer && v->protocolWidth >= 24 && v->protocolWidth <= 80 &&
        v->protocolHeight >= 13 && v->protocolHeight <= 21 && l.footer - 2 + v->protocolWidth <= available) {
        l.protocolX = l.footer - 2;
        l.protocolY = l.bottom - 21 + (21 - v->protocolHeight) / 2;
        l.width = std::max(l.width, l.protocolX + v->protocolWidth);
    }
}

int32_t __cdecl Hit(const PhobosSelectedView* v, const PhobosSelectedLayout* pos, int32_t x, int32_t y)
{
    const auto& l = *pos;
    if (x < 0 || x >= l.width || y < l.bottom - l.height || y >= l.bottom) return PH_OUTSIDE;
    if (y < l.bottom - 21) {
        if (l.panel) return x < l.footer ? PH_BACKGROUND : PH_OUTSIDE;
        return x < l.visible * 60 ? PH_CAMEO + x / 60 : PH_OUTSIDE;
    }
    if (l.protocolX >= 0 && x >= l.protocolX && x < l.protocolX + v->protocolWidth &&
        y >= l.protocolY && y < l.protocolY + v->protocolHeight) return PH_PROTOCOL;
    const int dx = x - l.toggleX;
    if (v->hasToggle && dx >= 0 && dx < (l.multi ? 48 : 10) && dx % 12 < 10 &&
        y >= l.bottom - 17 && y < l.bottom - 3) return PH_TOGGLE + dx / 12;
    return x < l.footer ? PH_BACKGROUND : PH_OUTSIDE;
}

int32_t __cdecl Pick(int32_t count, uint32_t frame, int32_t shift)
{
    return shift || count <= 0 ? -1 : int32_t(frame % uint32_t(count));
}
}
extern "C" const void* PhobosSelectedAPI()
{
    static const PhobosEntryRulesV1 api{{Configure, Type, Layout, Hit, Pick, Details}, PhobosRules::entry_style};
    return &api;
}
extern "C" uint32_t PhobosSelectedAPISize() { return sizeof(PhobosEntryRulesV1); }
extern "C" const YR_FactoryBarsV1* PhobosFactoryBarsAPI()
{
    static const YR_FactoryBarsV1 api{sizeof(api), FactoryStyle};
    return &api;
}
