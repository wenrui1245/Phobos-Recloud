// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "map_events_api.h"
#include <cstring>

static void CheckMapEvents(const PhobosMapEventsV1* api,
                           void (*verify)(bool, const char*))
{
    if (!verify) return;
    verify(api != nullptr, "API table is non-null");
    if (!api) return;
    verify(api->struct_size == sizeof(PhobosMapEventsV1) && api->semantics == 1 && api->evaluate, "ABI fields");
    if (!api->evaluate) return;
    const auto eval = api->evaluate;

    struct Fixture {
        int32_t owns_result, owns_calls, owns_house, house_result, house_calls, house_arg;
        int32_t type_result, type_calls, list_result, list_calls, list_index;
        const char *owns_type, *type_arg;
    } f{};
    PH_MapEventOps ops{&f,
        [](void* c, int32_t h, const char* t) -> int32_t { auto& x = *static_cast<Fixture*>(c); ++x.owns_calls; x.owns_house = h; x.owns_type = t; return x.owns_result; },
        [](void* c, int32_t h) -> int32_t { auto& x = *static_cast<Fixture*>(c); ++x.house_calls; x.house_arg = h; return x.house_result; },
        [](void* c, const char* t) -> int32_t { auto& x = *static_cast<Fixture*>(c); ++x.type_calls; x.type_arg = t; return x.type_result; },
        [](void* c, int32_t i) -> int32_t { auto& x = *static_cast<Fixture*>(c); ++x.list_calls; x.list_index = i; return x.list_result; }};

    // 601/602: exact owns result, string forwarding, and invalid results.
    f = {}; f.owns_result = 1;
    verify(eval(&ops, 601, 3, "TANK") == 1 && f.owns_calls == 1 && f.owns_house == 3
               && f.owns_type && std::strcmp(f.owns_type, "TANK") == 0, "601 forwards house/type and owns == 1");
    f = {}; f.owns_result = 0;
    verify(eval(&ops, 601, 3, "TANK") == 0 && eval(&ops, 602, 3, "TANK") == 1, "601 requires 1; 602 accepts 0");
    f.owns_result = 1;
    verify(eval(&ops, 602, 3, "TANK") == 0, "602 rejects owns == 1");
    const int32_t invalid_owns[] = {-1, 2};
    for (int32_t bad : invalid_owns) {
        f = {}; f.owns_result = bad;
        verify(eval(&ops, 601, 0, "TANK") == 0 && eval(&ops, 602, 0, "TANK") == 0, "601/602 fail closed on invalid owns");
    }

    // Invalid ops/callbacks and null/empty text fail closed without callbacks.
    verify(eval(nullptr, 601, 0, "TANK") == 0 && eval(nullptr, 605, -1, "0") == 0, "null ops fails closed");
    f = {}; f.owns_result = f.house_result = f.type_result = f.list_result = 1;
    verify(eval(&ops, 601, 0, nullptr) == 0 && eval(&ops, 602, 0, "") == 0
               && eval(&ops, 604, -1, nullptr) == 0 && eval(&ops, 604, -1, "") == 0
               && eval(&ops, 605, -1, nullptr) == 0 && eval(&ops, 605, -1, "") == 0
               && !f.owns_calls && !f.house_calls && !f.type_calls && !f.list_calls, "null/empty text fails closed");
    PH_MapEventOps missing = ops;
    missing.owns = nullptr; f = {};
    verify(eval(&missing, 601, 0, "TANK") == 0 && eval(&missing, 602, 0, "TANK") == 0
               && !f.owns_calls, "missing owns fails closed");
    missing = ops; missing.matches_type = nullptr; f = {};
    verify(eval(&missing, 604, -1, "TANK") == 0 && !f.type_calls, "missing matches_type fails closed");
    missing = ops; missing.matches_list = nullptr; f = {};
    verify(eval(&missing, 605, -1, "0") == 0 && !f.list_calls, "missing matches_list fails closed");
    missing = ops; missing.matches_house = nullptr; f = {}; f.type_result = f.list_result = 1;
    verify(eval(&missing, 604, -1, "TANK") == 1 && eval(&missing, 605, -1, "3") == 1
               && eval(&missing, 604, 0, "TANK") == 0 && eval(&missing, 605, -2, "3") == 0
               && !f.house_calls && f.type_calls == 1 && f.list_calls == 1, "wildcard skips matches_house; specific/trigger owner requires it");

    // 604: wildcard, trigger owner normalization, specific house, exact results.
    f = {}; f.type_result = 1;
    verify(eval(&ops, 604, -1, "TANK") == 1 && !f.house_calls && f.type_calls == 1
               && f.type_arg && std::strcmp(f.type_arg, "TANK") == 0, "604 wildcard skips house and forwards type");
    f = {}; f.house_result = f.type_result = 1;
    verify(eval(&ops, 604, -2, "TANK") == 1 && f.house_arg == -2 && f.house_calls == 1, "604 trigger owner forwards -2");
    verify(eval(&ops, 604, -7, "TANK") == 1 && f.house_arg == -2 && f.house_calls == 2, "604 below -2 normalizes to -2");
    verify(eval(&ops, 604, 4, "TANK") == 1 && f.house_arg == 4 && f.house_calls == 3, "604 specific house forwarded");
    const int32_t not_one[] = {0, -1, 2};
    for (int32_t bad : not_one) {
        f = {}; f.house_result = bad; f.type_result = 1;
        verify(eval(&ops, 604, 4, "TANK") == 0, "604 requires house result exactly 1");
        f = {}; f.house_result = 1; f.type_result = bad;
        verify(eval(&ops, 604, 4, "TANK") == 0, "604 requires type result exactly 1");
    }

    // 605: strict unsigned decimal index in [0, INT32_MAX], owner semantics.
    f = {}; f.list_result = 1;
    verify(eval(&ops, 605, -1, "0") == 1 && f.list_calls == 1 && f.list_index == 0 && !f.house_calls, "605 wildcard accepts index 0");
    verify(eval(&ops, 605, -1, "2147483647") == 1 && f.list_index == 2147483647, "605 accepts INT32_MAX");
    verify(eval(&ops, 605, -1, "007") == 1 && f.list_index == 7, "605 accepts leading zeros");
    const char* bad_indices[] = {
        "-1", "+1", " 1", "1 ", "1x", "x1", "1.0", "0x10",
        "--1", "2147483648", "999999999999999999999999999999"
    };
    for (const char* text : bad_indices) {
        f = {}; f.house_result = f.list_result = 1;
        verify(eval(&ops, 605, 0, text) == 0 && !f.list_calls && !f.house_calls,
               "605 rejects invalid, trailing, or out-of-range index");
    }
    f = {}; f.house_result = f.list_result = 1;
    verify(eval(&ops, 605, -2, "3") == 1 && f.house_calls == 1 && f.house_arg == -2 && f.list_index == 3, "605 trigger owner forwards -2 and index");
    verify(eval(&ops, 605, -9, "3") == 1 && f.house_arg == -2 && f.house_calls == 2, "605 below -2 normalizes to -2");
    verify(eval(&ops, 605, 2, "3") == 1 && f.house_arg == 2 && f.house_calls == 3, "605 specific house forwarded");
    for (int32_t bad : not_one) {
        f = {}; f.house_result = bad; f.list_result = 1;
        verify(eval(&ops, 605, 2, "3") == 0, "605 requires house result exactly 1");
        f = {}; f.house_result = 1; f.list_result = bad;
        verify(eval(&ops, 605, 2, "3") == 0, "605 requires list result exactly 1");
    }

    f={}; f.type_result=1;
    verify(eval(&ops,606,0,"FX")==1 && !f.house_calls && f.type_calls==1 &&
           f.type_arg && !std::strcmp(f.type_arg,"FX"),"606 tests the attached effect by name, ignoring the house");
    f.type_result=-1;
    verify(!eval(&ops,606,0,"FX") && !eval(&ops,606,0,"") && !eval(&ops,606,0,nullptr) &&
           f.type_calls==2,"606 rejects invalid and empty effects");
    missing=ops; missing.matches_type=nullptr;
    verify(!eval(&missing,606,0,"FX"),"606 requires effect callback");
    f={};f.type_result=1;
    verify(eval(&ops,606,-1,"FX")==1,"fresh activation");
    f.type_result=0;
    verify(eval(&ops,606,-1,"FX")==0,"removal cannot reuse positive match");
    f.type_result=1;
    verify(eval(&ops,606,-1,"FX")==1 && f.type_calls==3 && !f.house_calls,
        "reactivation asks host again without a cached event");

    // Unsupported event IDs return 0 without invoking callbacks.
    f = {}; f.owns_result = f.house_result = f.type_result = f.list_result = 1;
    const int32_t other_ids[] = {-1, 0, 500, 600, 603, 607, 611, 9999};
    for (int32_t id : other_ids)
        verify(eval(&ops, id, 0, "TANK") == 0, "unsupported event id returns 0");
    verify(!f.owns_calls && !f.house_calls && !f.type_calls && !f.list_calls, "unsupported event id invokes no callbacks");
}
