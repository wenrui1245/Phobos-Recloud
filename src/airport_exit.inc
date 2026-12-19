// SPDX-License-Identifier: GPL-3.0-or-later
#include "airport_exit.h"
#include <charconv>
#include <cmath>
namespace {
int32_t __cdecl AirportOffset(const YR_SidebarConfigV2* cfg,YR_EntryExistsV1 has,
    const char* id,int32_t building,int32_t* xyz) {
    if (!cfg || !cfg->read || !has || !id || !xyz) return 0;
    auto read=[&](const char* key) {
        const auto layer=has(cfg->context,YR_INI_MAP,id,key) ? YR_INI_MAP : YR_INI_RULES;
        char text[128]{};
        if (!has(cfg->context,layer,id,key)) return false;
        cfg->read(cfg->context,layer,id,key,text,sizeof(text));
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
    if (!has(cfg->context,src,id,key) || !cfg->read(cfg->context,src,id,key,s,sizeof s)) return 0;
    s[63]=0;
    const auto end=s+strlen(s);
    double distance{};
    auto result=std::from_chars(s,end,distance);
    if (result.ec!=std::errc{} || result.ptr!=end || !std::isfinite(distance) || std::abs(distance)>1024.) return 0;
    *out=int32_t(std::round(distance*256.));
    return 1;
}
const PhobosAircraftEntryV1 AirportExitAPI{{sizeof(AirportExitAPI),1,AirportOffset},AircraftDistance};
}
