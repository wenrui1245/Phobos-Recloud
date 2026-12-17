// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drop_crate_api.h"

struct DropCrateTestCall {
    int32_t dx, dy, powerup;
};

struct DropCrateTestState {
    DropCrateTestCall calls[361];
    int32_t count;
    int32_t stop_at;   // 1-based callback call index, 0 = never stop.
    int32_t stop_code; // Returned at stop_at: 1 success, negative failure.
};

static int32_t __cdecl DropCrateTestCallback(void* context, int32_t dx,
                                             int32_t dy, int32_t powerup)
{
    DropCrateTestState* state = static_cast<DropCrateTestState*>(context);
    if (state->count >= 0 && state->count < 361) {
        state->calls[state->count] = DropCrateTestCall{dx, dy, powerup};
    }
    ++state->count;
    if (state->stop_at > 0 && state->count == state->stop_at) {
        return state->stop_code;
    }
    return 0;
}

static int32_t __cdecl DropCrateTestCenterOnly(void* context, int32_t dx,
                                                int32_t dy, int32_t powerup)
{
    return (context == nullptr && dx == 0 && dy == 0 && powerup == 18) ? 1 : 0;
}

static void CheckDropCrate(const PhobosDropCrateV1* api,
                           void (*verify)(bool, const char*))
{
    verify(api != nullptr, "drop crate api table");
    if (!api) return;
    verify(api->struct_size == sizeof(PhobosDropCrateV1), "drop crate struct size");
    verify(api->semantics == 1, "drop crate semantics");
    verify(api->parse && api->override_value && api->place,
           "drop crate callbacks present");

    static const char* const names[19] = {
        "Money", "Unit", "HealBase", "Cloak", "Explosion", "Napalm", "Squad",
        "Darkness", "Reveal", "Armor", "Speed", "Firepower", "ICBM",
        "Invulnerability", "Veteran", "IonStorm", "Gas", "Tiberium", "Pod"};
    bool exact_ok = true;
    bool folded_ok = true;
    for (int32_t i = 0; i < 19; ++i) {
        if (api->parse(names[i]) != i) exact_ok = false;
        char buffer[32];
        int32_t length = 0;
        buffer[0] = ' ';
        while (names[i][length] && length < 29) {
            const char c = names[i][length];
            buffer[1 + length] = (c >= 'A' && c <= 'Z')
                                     ? static_cast<char>(c - 'A' + 'a')
                                     : c;
            ++length;
        }
        buffer[1 + length] = '\t';
        buffer[2 + length] = '\0';
        if (api->parse(buffer) != i) folded_ok = false;
    }
    verify(exact_ok, "drop crate parse exact names");
    verify(folded_ok, "drop crate parse ascii case and trim");
    verify(api->parse(nullptr) == -1 && api->parse("") == -1 &&
               api->parse(" \t\r\n\v\f") == -1,
           "drop crate parse null or blank");
    verify(api->parse("0") == -1 && api->parse("18") == -1 &&
               api->parse("-1") == -1,
           "drop crate parse rejects numeric");
    verify(api->parse("Moneyx") == -1 && api->parse("Heal Base") == -1 &&
               api->parse("M oney") == -1 && api->parse("Pod!") == -1,
           "drop crate parse rejects non-exact names");

    int32_t out = 123;
    verify(api->override_value(-1, 5, &out) == 1 && out == -2,
           "drop crate override inherit");
    out = 123;
    verify(api->override_value(0, 5, &out) == 1 && out == -1,
           "drop crate override disable");
    out = 123;
    verify(api->override_value(1, 0, &out) == 1 && out == 0,
           "drop crate override fixed 0");
    out = 123;
    verify(api->override_value(1, 18, &out) == 1 && out == 18,
           "drop crate override fixed 18");
    out = 123;
    verify(api->override_value(-1, 99, &out) == 1 && out == -2,
           "drop crate override inherit ignores index");
    out = 123;
    verify(api->override_value(0, -5, &out) == 1 && out == -1,
           "drop crate override disable ignores index");
    out = 123;
    verify(api->override_value(1, -1, &out) == 0 && out == 123 &&
               api->override_value(1, 19, &out) == 0 && out == 123,
           "drop crate override rejects fixed index");
    out = 123;
    verify(api->override_value(-2, 0, &out) == 0 && out == 123 &&
               api->override_value(2, 0, &out) == 0 && out == 123,
           "drop crate override rejects behavior");
    verify(api->override_value(1, 0, nullptr) == 0 &&
               api->override_value(-1, 0, nullptr) == 0,
           "drop crate override rejects null out");

    DropCrateTestState low{};
    DropCrateTestState high{};
    DropCrateTestState missing{};
    verify(api->place(&low, -1, DropCrateTestCallback) == 0 && low.count == 0,
           "drop crate place rejects powerup -1");
    verify(api->place(&high, 19, DropCrateTestCallback) == 0 && high.count == 0,
           "drop crate place rejects powerup 19");
    verify(api->place(&missing, 0, nullptr) == 0,
           "drop crate place rejects null callback");

    DropCrateTestState center{};
    center.stop_at = 1;
    center.stop_code = 1;
    verify(api->place(&center, 0, DropCrateTestCallback) == 1 &&
               center.count == 1 && center.calls[0].dx == 0 &&
               center.calls[0].dy == 0 && center.calls[0].powerup == 0,
           "drop crate place center first with powerup");
    verify(api->place(nullptr, 18, DropCrateTestCenterOnly) == 1,
           "drop crate place accepts null context");

    static const int32_t expected[][2] = {
        {0, 0},   {-1, -1}, {0, -1}, {1, -1}, {-1, 1}, {0, 1},  {1, 1},
        {-1, 0},  {1, 0},   {-2, -2}, {-1, -2}, {0, -2}, {1, -2}, {2, -2},
        {-2, 2},  {-1, 2},  {0, 2},  {1, 2},  {2, 2},  {-2, -1}, {-2, 0},
        {-2, 1},  {2, -1},  {2, 0},  {2, 1}};
    const int32_t expected_count =
        static_cast<int32_t>(sizeof(expected) / sizeof(expected[0]));

    DropCrateTestState full{};
    verify(api->place(&full, 11, DropCrateTestCallback) == 0,
           "drop crate place fails after full scan");
    verify(full.count == 361, "drop crate place scans 361 cells");
    if (full.count == 361) {
        bool order_ok = true;
        for (int32_t i = 0; i < expected_count; ++i) {
            if (full.calls[i].dx != expected[i][0] ||
                full.calls[i].dy != expected[i][1]) {
                order_ok = false;
            }
        }
        verify(order_ok, "drop crate place mix order");
        bool cells_ok = true;
        bool seen[19][19]{};
        for (int32_t i = 0; i < 361; ++i) {
            const int32_t x = full.calls[i].dx;
            const int32_t y = full.calls[i].dy;
            if (x < -9 || x > 9 || y < -9 || y > 9 || full.calls[i].powerup != 11) {
                cells_ok = false;
            }
            else {
                if (seen[y+9][x+9]) cells_ok = false;
                seen[y+9][x+9] = true;
            }
        }
        verify(cells_ok, "drop crate place unique cells in radius 9");
        verify(full.calls[360].dx == 9 && full.calls[360].dy == 8,
               "drop crate place last cell at radius 9");
    }

    DropCrateTestState success{};
    success.stop_at = 9;
    success.stop_code = 1;
    verify(api->place(&success, 3, DropCrateTestCallback) == 1 &&
               success.count == 9,
           "drop crate place stops on callback 1");
    verify(success.calls[8].dx == 1 && success.calls[8].dy == 0,
           "drop crate place stopped at ring 1 last cell");

    DropCrateTestState failure{};
    failure.stop_at = 3;
    failure.stop_code = -1;
    verify(api->place(&failure, 7, DropCrateTestCallback) == 0 &&
               failure.count == 3,
           "drop crate place terminates on negative callback");
}
