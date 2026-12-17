// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "house_actions_api.h"

static void CheckHouseActions(const PhobosHouseActionsV1* api,
                              void (*verify)(bool, const char*))
{
    verify(api != nullptr, "api non-null"); if (!api) return;
    verify(api->struct_size == sizeof(PhobosHouseActionsV1), "struct_size");
    verify(api->semantics == 1, "semantics=1");
    verify(api->plan && api->edit, "function pointers");
    if (!api->plan || !api->edit) return;
    PH_HouseOrder o{123, 456, 789};
    verify(api->plan(606, 5, 1, 7, &o) == 1 && o.selector == 5 &&
           o.operation == 1 && o.operand == 7, "606 basic");
    verify(api->plan(606, -1, 11, -9, &o) == 1 && o.selector == -1 &&
           o.operation == 11 && o.operand == -9, "606 edge selector/op");
    o = {123, 456, 789};
    verify(api->plan(606, -2, 0, 0, &o) == 0 && o.selector == 123 &&
           o.operation == 456 && o.operand == 789, "606 selector<-1 unchanged");
    verify(api->plan(606, 0, 12, 1, &o) == 0 && o.selector == 123, "606 op>11");
    verify(api->plan(606, 0, -1, 1, &o) == 0, "606 op<0");
    verify(api->plan(606, 0, 6, 31, &o) == 1 && o.operation == 6 &&
           o.operand == 31, "606 shl 31 ok");
    verify(api->plan(606, 0, 6, 32, &o) == 0, "606 shl 32 invalid");
    verify(api->plan(606, 0, 7, -1, &o) == 0, "606 shr -1 invalid");
    verify(api->plan(606, 0, 7, 0, &o) == 1, "606 shr 0 ok");
    verify(api->plan(606, 0, 4, 0, &o) == 0, "606 div 0 invalid");
    verify(api->plan(606, 0, 5, 0, &o) == 0, "606 mod 0 invalid");
    verify(api->plan(606, 0, 4, -1, &o) == 1, "606 div -1 ok");
    o = {123, 456, 789};
    verify(api->plan(607, 4, 9, 8, &o) == 1 && o.selector == 4 &&
           o.operation == 0 && o.operand == 0, "607 zeros unused fields");
    verify(api->plan(607, -1, 9, 8, &o) == 1 && o.selector == -1, "607 -1");
    o = {123, 456, 789};
    verify(api->plan(607, -2, 0, 0, &o) == 0 && o.selector == 123,
           "607 invalid unchanged");
    verify(api->plan(608, 0, -2, 0, &o) == 1 && o.selector == -2 &&
           o.operation == 0 && o.operand == 0, "608 -2");
    verify(api->plan(608, 99, 7, 99, &o) == 1 && o.selector == 7 &&
           o.operation == 0 && o.operand == 0, "608 positive");
    o = {123, 456, 789};
    verify(api->plan(608, 0, -3, 0, &o) == 0 && o.selector == 123,
           "608 <-2 invalid unchanged");
    for (int32_t p = -1; p <= 5; ++p) {
        const int32_t want = (p >= 1 && p <= 3) ? p : 0;
        verify(api->plan(609, 0, p, 55, &o) == 1 && o.selector == want &&
               o.operation == 0 && o.operand == 0, "609 mapping");
    }
    verify(api->plan(610, 0, -5, 55, &o) == 1 && o.selector == -1 &&
           o.operation == 0 && o.operand == 0, "610 negative -> -1");
    verify(api->plan(610, 0, 0, 0, &o) == 1 && o.selector == 0, "610 zero");
    verify(api->plan(610, 0, 8, 0, &o) == 1 && o.selector == 8, "610 positive");
    o = {123, 456, 789};
    verify(api->plan(605, 0, 0, 0, &o) == 0 && o.selector == 123,
           "unknown id invalid unchanged");
    verify(api->plan(611, 0, 0, 0, &o) == 0, "id 611 invalid");
    verify(api->plan(606, 0, 0, 0, nullptr) == 0, "null out rejected");
    int32_t r = 777;
    verify(api->edit(10, 0, 5, &r) == 1 && r == 5, "edit 0 set");
    verify(api->edit(10, 1, -25, &r) == 1 && r == -15, "edit 1 add");
    verify(api->edit(10, 2, 25, &r) == 1 && r == -15, "edit 2 sub");
    verify(api->edit(7, 3, -3, &r) == 1 && r == -21, "edit 3 mul");
    verify(api->edit(INT32_MAX, 1, 1, &r) == 1 && r == INT32_MIN, "add wrap");
    verify(api->edit(INT32_MIN, 2, 1, &r) == 1 && r == INT32_MAX, "sub wrap");
    verify(api->edit(0x40000000, 3, 4, &r) == 1 && r == 0, "mul wrap");
    verify(api->edit(7, 4, -2, &r) == 1 && r == -3, "edit 4 div trunc");
    verify(api->edit(INT32_MIN, 4, -1, &r) == 1 && r == INT32_MIN,
           "INT_MIN/-1 wraps");
    verify(api->edit(-7, 5, 2, &r) == 1 && r == -1, "edit 5 mod sign");
    verify(api->edit(INT32_MIN, 5, -1, &r) == 1 && r == 0,
           "INT_MIN%-1 is 0");
    verify(api->edit(1, 6, 31, &r) == 1 && r == INT32_MIN, "edit 6 shl 31");
    verify(api->edit(-8, 7, 1, &r) == 1 && r == -4, "edit 7 shr arithmetic");
    verify(api->edit(INT32_MIN, 7, 31, &r) == 1 && r == -1, "edit 7 sign fill");
    verify(api->edit(0, 8, 123, &r) == 1 && r == -1, "edit 8 not");
    verify(api->edit(0x0F, 9, 0x33, &r) == 1 && r == 0x3C, "edit 9 xor");
    verify(api->edit(0x0F, 10, 0x30, &r) == 1 && r == 0x3F, "edit 10 or");
    verify(api->edit(0x3F, 11, 0x0F, &r) == 1 && r == 0x0F, "edit 11 and");
    r = 777;
    verify(api->edit(10, 4, 0, &r) == 0 && r == 777, "div 0 unchanged");
    verify(api->edit(10, 5, 0, &r) == 0 && r == 777, "mod 0 unchanged");
    verify(api->edit(10, 6, 32, &r) == 0 && r == 777, "shl 32 unchanged");
    verify(api->edit(10, 6, -1, &r) == 0 && r == 777, "shl -1 unchanged");
    verify(api->edit(10, 7, 32, &r) == 0 && r == 777, "shr 32 unchanged");
    verify(api->edit(10, -1, 1, &r) == 0 && r == 777, "op -1 unchanged");
    verify(api->edit(10, 12, 1, &r) == 0 && r == 777, "op 12 unchanged");
    verify(api->edit(10, 0, 1, nullptr) == 0, "null result rejected");
}
