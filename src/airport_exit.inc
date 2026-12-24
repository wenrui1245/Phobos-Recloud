// SPDX-License-Identifier: GPL-3.0-or-later
#include "airport_exit.h"
#include <charconv>
#include <cmath>
#include <cstring>
namespace {
int32_t __cdecl AirportOffset(const YR_SidebarConfigV2* cfg,YR_EntryExistsV1 has,
    const char* id,int32_t building,int32_t* xyz) {
    if (!cfg || !cfg->read || !has || !id || !xyz) return 0;
    auto read=[&](const char* key) {
        const auto layer=has(cfg->context,YR_INI_MAP,id,key) ? YR_INI_MAP : YR_INI_RULES;
        char text[128]{};
        if (!has(cfg->context,layer,id,key)) return false;
        const int len=cfg->read(cfg->context,layer,id,key,text,sizeof(text));
        if (len<=0 || len>=int(sizeof(text))-1 || text[len] || std::memchr(text,0,len)) return false;
        const char* p=text;
        int x,y,z;
        if (!Number(p,x,true) || !Number(p,y,true) || !Number(p,z)) return false;
        xyz[0]=x; xyz[1]=y; xyz[2]=z;
        return true;
    };
    return (building && read("JumpjetExitCoord")) || read("ExitCoord");
}
int32_t __cdecl AircraftDistance(const YR_SidebarConfigV2* cfg,YR_EntryExistsV1 has,
    const char* id,int32_t* out) {
    if (!cfg || !cfg->read || !has || !id || !out) return 0;
    const char* key="SpawnDistanceFromTarget";
    auto src=has(cfg->context,YR_INI_MAP,id,key) ? YR_INI_MAP : YR_INI_RULES;
    char s[64]{};
    if (!has(cfg->context,src,id,key)) return 0;
    const int n=cfg->read(cfg->context,src,id,key,s,sizeof s);
    if (n<=0 || n>=int(sizeof(s))-1 || s[n] || std::memchr(s,0,n)) return 0;
    auto end=s+n;
    while (end>s && std::strchr(" \t\r\n",end[-1])) --end;
    auto first=s;
    while (first<end && std::strchr(" \t\r\n",*first)) ++first;
    double distance{};
    auto result=std::from_chars(first,end,distance);
    if (result.ec!=std::errc{} || result.ptr!=end || !std::isfinite(distance) || std::abs(distance)>1024.) return 0;
    *out=int32_t(std::round(distance*256.));
    return 1;
}
// Only aircraft definitions reach this callback. The host validates
// the destination type, locomotor and legal spawn location.
int32_t __cdecl AirportProxy(const YR_SidebarConfigV2* cfg,YR_EntryExistsV1 has,
    const char* id,YR_AirportProxyV1* out) noexcept {
    if (!cfg || !cfg->read || !has || !id || !*id || !out || out->struct_size<sizeof(*out)) return 0;
    constexpr auto tag="ThisIsAJumpjet";
    const auto layer=has(cfg->context,YR_INI_MAP,id,tag) ? YR_INI_MAP : YR_INI_RULES;
    YR_AirportProxyV1 result{sizeof(result)};
    if (has(cfg->context,layer,id,tag)) {
        char text[256]{};
        const int n=cfg->read(cfg->context,layer,id,tag,text,sizeof text);
        if (n<0 || n>=int(sizeof text)-1 || text[n] || std::memchr(text,0,n)) return 0;
        const auto first=text+std::strspn(text," \t\r\n");
        auto len=std::strlen(first);
        while (len && std::strchr(" \t\r\n",first[len-1])) --len;
        if (len>=sizeof result.type) return 0;
        if (len && (len!=6 || _strnicmp(first,"<none>",6))) std::memcpy(result.type,first,len);
    }
    *out=result;
    return 1;
}
const YR_AirportPlansV1 AirportExitAPI{{{sizeof(AirportExitAPI),1,AirportOffset},AircraftDistance},AirportProxy};
}
