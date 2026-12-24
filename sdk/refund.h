// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"

#define YR_REFUND_SERVICE "yr.refund"
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
enum { YR_REFUND_SELL = 0, YR_REFUND_GRIND = 1 };
enum { YR_REFUND_EARLY = 1, YR_REFUND_DISPLAY = 2 };
typedef struct YR_RefundV1 {
    uint32_t struct_size;
    void* state;
    void (__cdecl *configure)(void*, const YR_SidebarConfigV2*);
    void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type);
    uint32_t (__cdecl *sale_flags)(void*, const char* type);
    // Pure calculation at an existing payment site. Never posts credits.
    int32_t (__cdecl *amount)(void*, const char* type, uint32_t kind, int32_t native_amount,
        int32_t soylent, int32_t health, int32_t strength);
} YR_RefundV1;
#pragma pack(pop)
#ifdef __cplusplus
}
#endif
