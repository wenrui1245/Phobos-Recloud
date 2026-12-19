// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
typedef int32_t (__cdecl *YR_EntryExistsV1)(void*,uint32_t,const char*,const char*);
#define PH_AIRPORT_EXIT_SERVICE "Phobos.AirportExit"
#pragma pack(push,8)
struct PhobosAirportExitV1 {
    uint32_t struct_size, semantics;
    // Building: JumpjetExitCoord then ExitCoord; product: ExitCoord.
    // Explicit map empties clear that tag. No engine pointers cross the ABI.
    int32_t (__cdecl *configure)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,int32_t,int32_t* xyz);
};
struct PhobosAircraftEntryV1 {
    PhobosAirportExitV1 base;
    // Optional fixed spawn distance in signed leptons. Zero is explicit.
    int32_t (__cdecl *distance)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,int32_t*);
};
#pragma pack(pop)
