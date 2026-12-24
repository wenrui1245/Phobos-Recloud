// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_gate.h"
#define PH_AIRPORT_EXIT_SERVICE "Phobos.AirportExit"
#ifndef __cplusplus
typedef struct PhobosAirportExitV1 PhobosAirportExitV1;
typedef struct PhobosAircraftEntryV1 PhobosAircraftEntryV1;
typedef struct YR_AirportProxyV1 YR_AirportProxyV1;
typedef struct YR_AirportPlansV1 YR_AirportPlansV1;
#endif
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
// Phobos.AirportExit ABI 1, semantics 1. Offline synchronous calls only.
// Check struct_size. Return 1 and a terminated type ID (empty disables),
// otherwise retain the prior mapping. Host resolves and checks locomotion.
struct YR_AirportProxyV1 { uint32_t struct_size; char type[128]; };
struct YR_AirportPlansV1 {
    PhobosAircraftEntryV1 base;
    int32_t (__cdecl *proxy)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_AirportProxyV1*);
};
#pragma pack(pop)
