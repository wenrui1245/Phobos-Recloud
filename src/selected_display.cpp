// SPDX-License-Identifier: GPL-3.0-or-later
#include "rule_views.h"
#include "phase3_rule_text.h"
// Local-only policy for Phobos-Mix SelectedButton/SelectedInfoClass.
#include "p11_metric.h"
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
    char tmp[129]{};
    const char* Get(uint32_t source, const char* section, const char* key) {
        tmp[0] = 0;
        if (cfg && cfg->read && section && *section) {
            const int n=cfg->read(cfg->context,source,section,key,tmp,sizeof tmp);
            if (n<=0 || size_t(n)>=sizeof(tmp)-1 || tmp[n] || std::memchr(tmp,0,n)) tmp[0]=0;
        }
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
    int32_t parsed{};
    return PhobosRules::Text::ParseInt(value,parsed) ? parsed : fallback;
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
            const auto n=cfg->read(cfg->context,layer,"AudioVisual",key,buf,sizeof buf);
            return n>0 && size_t(n)<sizeof(buf)-1 && !buf[n] && !std::memchr(buf,0,n);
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

// Configuration only. The renderer supplies eligibility, current counters
// and denominators. Never advance timers or retain the borrowed INI.
void __cdecl ProgressStyle(const YR_SidebarConfigV2* cfg,int32_t kind,YR_FactoryStyleV1* out) noexcept
{
    if (!out) return;
    *out={};
    if (kind<YR_PROGRESS_SUPER || kind>YR_PROGRESS_BUILDING_TEMPORAL) return;
    const bool sw=kind==YR_PROGRESS_SUPER;
    const bool building=sw || kind==YR_PROGRESS_BUILDING_FORCE ||
        kind==YR_PROGRESS_BUILDING_IRON || kind==YR_PROGRESS_BUILDING_TEMPORAL;
    const bool pair=!sw && kind<=YR_PROGRESS_BUILDING_IRON;
    const bool iron=kind==YR_PROGRESS_UNIT_IRON || kind==YR_PROGRESS_BUILDING_IRON;
    const auto key=sw ? "MainSWProgressDisplay" : pair ? "InvulnerableDisplay" : "TemporalLifeDisplay";
    const auto part=sw ? "" : building ? ".Buildings" : ".Others";
    char offset[80],pips[80];
    sprintf_s(offset,"%s%s.Offset",key,part);
    sprintf_s(pips,"%s%s.Pips",key,part);
    out->frame=building ? (iron ? 4 : 5) : (iron ? 18 : 17);
    out->visibility=7;
    strcpy_s(out->shape,"pips.shp");
    if (!cfg || !cfg->read) return;
    for (auto layer : {YR_INI_RULES,YR_INI_MAP}) {
        char text[512]{};
        const auto read=[&](const char* tag) {
            text[0]=0;
            int n=cfg->read(cfg->context,layer,"AudioVisual",tag,text,sizeof(text));
            return n>0 && size_t(n)<sizeof(text)-1 && !text[n] && !std::memchr(text,0,n);
        };
        if (read(key)) {
            int value=FactoryBool(text);
            if (value>=0) out->enabled=value;
        }
        int x{},y{};
        if (read(offset) && FactoryPoint(text,x,y)) {out->x=x;out->y=y;}
        if (read(pips)) {
            if (!pair) out->frame=FactoryNumber(text,out->frame);
            else if (FactoryPoint(text,x,y)) out->frame=iron ? y : x;
        }
        if (read(building ? "ProgressDisplay.Buildings.PipsShape" : "ProgressDisplay.Others.PipsShape")) {
            const size_t n=std::strlen(text);
            const bool suffix=n>=4 && !_stricmp(text+n-4,".shp");
            if (!_stricmp(text,"none") || !_stricmp(text,"<none>")) strcpy_s(out->shape,"pips.shp");
            else if (n+(suffix ? 0 : 4)<sizeof(out->shape)) {
                strcpy_s(out->shape,text);
                if (!suffix) strcat_s(out->shape,".shp");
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

using PhobosDisplay::ValueKind;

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
    if (!result) return;
    auto& l = *result;
    l = {};
    l.protocolX = -1;
    if (!opt || !v || v->width<403 || v->height<132 || v->selected<0) return;
    const int available = v->width - 150;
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
    if (!v || !pos) return PH_OUTSIDE;
    const auto& l = *pos;
    if (x < 0 || x >= l.width || y < l.bottom - l.height || y >= l.bottom) return PH_OUTSIDE;
    if (y < l.bottom - 21) {
        if (l.panel) return x < l.footer ? PH_BACKGROUND : PH_OUTSIDE;
        return x < l.visible * 60 ? PH_CAMEO + x / 60 : PH_OUTSIDE;
    }
    if (l.protocolX>=0 && !v->observer && v->protocolWidth>=24 && v->protocolWidth<=80 &&
        v->protocolHeight>=13 && v->protocolHeight<=21 &&
        x>=l.protocolX && x-l.protocolX<v->protocolWidth &&
        y>=l.protocolY && y-l.protocolY<v->protocolHeight) return PH_PROTOCOL;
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
    static const YR_ProgressBarsV1 api{{sizeof(api),FactoryStyle},ProgressStyle};
    return &api.base;
}
