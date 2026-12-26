// SPDX-License-Identifier: GPL-3.0-or-later
// Phobos-Mix Misc/PhobosToolTip.cpp. The host supplies actual build/recharge
// ticks and localized descriptions. No synthetic engine objects are needed.
#include "../sdk/tooltip_api.h"
#include "phase3_rule_text.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

namespace {
struct Reader {
    const YR_SidebarConfigV2& cfg;
    char text[256]{};
    const char* get(uint32_t src, const char* section, const char* key) {
        text[0] = 0;
        if (section && *section && cfg.read) {
            const auto n=cfg.read(cfg.context,src,section,key,text,sizeof(text));
            if (n<=0 || size_t(n)>=sizeof(text)-1 || text[n] || std::memchr(text,0,n)) text[0]=0;
        }
        return text;
    }
    bool flag(const char* key, bool player = false, bool fallback = false) {
        const auto* v = get(player ? YR_INI_PLAYER : YR_INI_UI,player ? "Phobos" : "ToolTips",key);
        if (!_stricmp(v,"yes") || !_stricmp(v,"true") || !strcmp(v,"1")) return true;
        if (!_stricmp(v,"no") || !_stricmp(v,"false") || !strcmp(v,"0")) return false;
        return fallback;
    }
    int number(int src, const char* section, const char* key, int fallback) {
        const auto* v = get(src,section,key);
        int32_t n{};
        return PhobosRules::Text::ParseInt(v,n) ? n : fallback;
    }
    static bool valid(const char* v) {
        return *v && _stricmp(v,"<none>") && _stricmp(v,"none");
    }
    void label(const char* key, wchar_t (&out)[64], const wchar_t* fallback) {
        const auto* v = get(YR_INI_UI,"ToolTips",key);
        auto* s = valid(v) && cfg.localize ? cfg.localize(cfg.context,v) : nullptr;
        wcsncpy_s(out,s && *s ? s : fallback,_TRUNCATE);
    }
    void background(const char* section, PhobosTipOptions& out) {
        out.opacity = std::clamp(number(YR_INI_RULES,section,"ToolTip.Background.Opacity",out.opacity),0,100);
        const auto* v = get(YR_INI_RULES,section,"ToolTip.Background.Color");
        int r,g,b;
        char over;
        if (sscanf_s(v,"%3d , %3d , %3d %c",&r,&g,&b,&over,1u)==3 &&
            unsigned(r)<=255 && unsigned(g)<=255 && unsigned(b)<=255)
            out.rgb = (r<<16) | (g<<8) | b;
    }
};

// Mix Ext/Surface/Body.cpp approximates a Gaussian with three box filters.
// Bound even malformed mod settings and keep only the outgoing edge in RAM.
constexpr int MaxRadius = 64;
float __cdecl BlurSize(const YR_SidebarConfigV2* cfg)
{
    if (!cfg || !cfg->read) return 0;
    Reader read{*cfg};
    if (!read.flag("ToolTipBlur",true)) return 0;
    const auto setting = [&](const char* section, float fallback) {
        const auto* s = read.get(YR_INI_RULES,section,"ToolTip.Background.BlurSize");
        char* end{};
        const auto v = std::strtof(s,&end);
        if (s == end || *end || !std::isfinite(v) || v < 0) return fallback;
        return std::min(v,float(MaxRadius));
    };
    return setting(cfg->side,setting("AudioVisual",0));
}

// Only on a visible translucent tooltip, after tint and before border/text.
// The scene behind it may change on every draw. Each nonzero pass must read
// each local pixel; sliding sums avoid repeated neighbor scans and two image
// allocations. Clamp the edges even when the box exceeds a whole dimension.
void BlurLines(uint16_t* pixels, int lines, int length, int jump, int step, int radius)
{
    if (length <= 1) return;
    const unsigned span = 2 * radius + 1;
    // Rounded division for sums <= 63*129. At 20 bits reciprocal error
    // cannot move a biased integer sum past the next quotient.
    const unsigned scale = ((1u << 20) + span - 1) / span;
    const auto average = [=](unsigned sum) { return ((sum + radius) * scale) >> 20; };
    uint16_t delay[MaxRadius];
    for (int j = 0; j < lines; ++j) {
        auto* line = pixels + size_t(j)*jump;
        const auto first = line[0];
        const auto last = line[size_t(length-1)*step];
        int red = 0, green = 0, blue = 0;
        const auto add = [&](unsigned c, int count) {
            red += int(c >> 11) * count;
            green += int((c >> 5) & 63) * count;
            blue += int(c & 31) * count;
        };
        add(first,radius+1);
        const int head = std::min(length-1,radius);
        for (int i = 1; i <= head; ++i) add(line[size_t(i)*step],1);
        add(last,radius-head);
        for (int i = 0; i < length; ++i) {
            const auto drop = i <= radius ? first : delay[(i-radius) % MaxRadius];
            auto& value = line[size_t(i)*step];
            delay[i % MaxRadius] = value;
            value = uint16_t((average(red)<<11) | (average(green)<<5) | average(blue));
            add(drop,-1);
            add(i >= length-radius-1 ? last : line[size_t(i+radius+1)*step],1);
        }
    }
}
void __cdecl BlurRGB565(uint16_t* pixels, int width, int height, int pitch, float size)
{
    if (!pixels || width <= 0 || height <= 0 || pitch < width || !std::isfinite(size) || size <= 0) return;
    size = std::min(size,float(MaxRadius));
    const float variance = size*size;
    int lower = int(std::sqrt(4*variance+1));
    if (!(lower & 1)) --lower;
    const int narrow = int(std::round((12*variance-3*lower*lower-12*lower-9)/(-4*lower-4)));
    for (int pass = 0; pass < 3; ++pass) {
        const int radius = lower/2 + int(pass >= narrow);
        if (!radius) continue;
        BlurLines(pixels,height,width,pitch,1,radius);
        BlurLines(pixels,width,height,1,pitch,radius);
    }
}

void __cdecl Configure(const YR_SidebarConfigV2* cfg, PhobosTipOptions* out)
{
    if (!out) return;
    *out = {};
    const YR_SidebarConfigV2 empty{};
    if (!cfg) cfg=&empty;
    Reader read{*cfg};
    out->enabled = read.flag("ExtendedToolTips");
    out->descriptions = read.flag("ToolTipDescriptions",true,true);
    out->anchored = read.flag("AnchoredToolTips") && out->enabled && out->descriptions;
    out->max_width = std::max(0,read.number(YR_INI_UI,"ToolTips","MaxWidth",0));
    out->realtime = read.flag("RealTimeTimers",true);
    out->adaptive = read.flag("RealTimeTimers.Adaptive",true);
    out->opacity = 100;
    read.background("AudioVisual",*out);
    read.background(cfg->side,*out);
    read.label("CostLabel",out->cost,L"$");
    read.label("PowerLabel",out->power,L"\u26a1");
    read.label("TimeLabel",out->time,L"\u231a");
}
uint32_t __cdecl Cargo(const YR_SidebarConfigV2* cfg,const char* type) noexcept {
    if (!cfg || !cfg->read) return 0;
    Reader read{*cfg};
    if (!type) return read.flag("ToolTip.Cargo",true,true) ? PH_TIP_CARGO_ON : 0;
    if (!*type) return 0;
    const auto hidden=[&](const char* key) {
        for (const auto layer:{YR_INI_MAP,YR_INI_RULES}) {
            const char* v=read.get(layer,type,key);
            if (!_stricmp(v,"yes") || !_stricmp(v,"true") || !strcmp(v,"1")) return true;
            if (!_stricmp(v,"no") || !_stricmp(v,"false") || !strcmp(v,"0")) return false;
        }
        return false;
    };
    return (hidden("HideCargoToolTip.Transport") ? PH_TIP_HIDE_TRANSPORT : 0) |
           (hidden("HideCargoToolTip.Passenger") ? PH_TIP_HIDE_PASSENGER : 0);
}
void __cdecl Keys(const YR_SidebarConfigV2* cfg, uint32_t source, const char* section, PhobosTipKeys* out)
{
    if (!out) return;
    if (source!=YR_INI_MAP) *out={};
    if (!cfg || !cfg->read || (source!=YR_INI_RULES && source!=YR_INI_MAP)) return;
    Reader read{*cfg};
    auto set = [&](const char* key, char (&buf)[128]) {
        const auto* v = read.get(source,section,key);
        if (source == YR_INI_MAP) {
            if (!*v || std::strlen(v)>=sizeof(buf)) return;
            if (!Reader::valid(v)) { strcpy_s(buf,"<none>"); return; }
        }
        strcpy_s(buf,Reader::valid(v) && std::strlen(v) < sizeof(buf) ? v : "");
    };
    set("UIDescription",out->normal);
    set("UIDescription.Unbuildable",out->unbuildable);
}
void __cdecl Format(const PhobosTipOptions* o, const PhobosTipValues* v, wchar_t* out, uint32_t n)
{
    if (!out || !n) return;
    out[0] = 0;
    if (!o || !v || !v->name || !*v->name) return;
    size_t used = 0;
    auto append = [&](const wchar_t* fmt, auto... args) {
        if (used >= n-1) return;
        const auto written = _snwprintf_s(out+used,n-used,_TRUNCATE,fmt,args...);
        used = written < 0 ? n-1 : used+written;
    };
    append(L"%ls",v->name);
    if (o->enabled) {
        const int fps = !o->realtime ? 15 : o->adaptive || v->speed <= 0 ?
            std::max(1,v->fps) : std::max(1,60/v->speed);
        const int seconds = std::max(v->special ? 0 : 54,v->ticks) / fps;
        const bool money = !v->special || v->price != 0;
        if (money) {
            const bool income = v->special ? v->price > 0 : v->price < 0;
            append(L"\n%ls%ls%lld",income ? L"+" : L"",o->cost,std::abs((long long)v->price));
        }
        if (seconds || !v->special)
            append(L"%lc%ls%02d:%02d",money ? L' ' : L'\n',o->time,seconds/60,seconds%60);
        if (!v->special && v->power) append(L" %ls%+d",o->power,v->power);
        if (o->descriptions) {
            if (v->description && *v->description) append(L"\n%ls",v->description);
            if (v->locked && v->disabled && *v->disabled) append(L"\n%ls",v->disabled);
        }
    }
    if (used && out[used-1] >= 0xd800 && out[used-1] < 0xdc00) out[used-1] = 0;
}
// Accept only the two integer substitutions used by SWShotsFormat. This
// treats mod text as data and cannot interpret arbitrary printf directives.
void __cdecl FormatShots(const YR_SidebarConfigV2* cfg,const PhobosTipOptions* o,
    const PhobosTipValues* v,int32_t remaining,int32_t total,wchar_t* out,uint32_t n)
{
    if (!o || !v || !v->special || !o->enabled || total<=0) {Format(o,v,out,n);return;}
    auto copy=*v;
    copy.description=nullptr;copy.disabled=nullptr;
    Format(o,&copy,out,n);
    if (!out || !n) return;
    const wchar_t* pattern=L"Shots: %d";
    if (cfg) {
        Reader read{*cfg};
        const auto* key=read.get(YR_INI_UI,"ToolTips","SWShotsFormat");
        if (Reader::valid(key) && cfg->localize) {
            const auto* text=cfg->localize(cfg->context,key);
            if (text && *text) pattern=text;
        }
    }
    wchar_t label[256]{};size_t used=0;int arg=0;
    for (size_t i=0;pattern[i] && used<255;++i) {
        if (pattern[i]!=L'%') {label[used++]=pattern[i];continue;}
        const auto token=pattern[++i];
        if (token==L'%') {label[used++]=L'%';continue;}
        if ((token!=L'd' && token!=L'i') || arg>=2) {used=0;break;}
        wchar_t number[32]{};
        swprintf_s(number,L"%d",arg++ ? total:remaining);
        for (size_t k=0;number[k] && used<255;++k) label[used++]=number[k];
    }
    label[used]=0;
    if (!used || arg<1) swprintf_s(label,L"Shots: %d",remaining);
    auto append=[&](const wchar_t* text) {
        const auto length=wcsnlen_s(out,n);
        if (length<n-1) _snwprintf_s(out+length,n-length,_TRUNCATE,L"\n%ls",text);
    };
    append(label);
    if (o->descriptions) {
        if (v->description && *v->description) append(v->description);
        if (v->locked && v->disabled && *v->disabled) append(v->disabled);
    }
}
}
extern "C" const PhobosTooltipV1* PhobosTooltipAPI()
{
    static const PhobosShotsTipsV1 api{{{sizeof(api),Configure,Keys,Format,BlurSize,BlurRGB565},Cargo},FormatShots};
    return &api.base.base;
}
