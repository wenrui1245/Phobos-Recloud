// SPDX-License-Identifier: GPL-3.0-or-later
#include "airport_exit.h"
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
const PhobosAirportExitV1 AirportExitAPI{sizeof(AirportExitAPI),1,AirportOffset};
}
