// SPDX-License-Identifier: GPL-3.0-or-later
#include "drop_crate_api.h"

namespace {
constexpr int32_t kPowerupCount = 19;
constexpr int32_t kMaxRadius = 9;

const char* const kPowerupNames[kPowerupCount] = {
    "Money", "Unit", "HealBase", "Cloak", "Explosion", "Napalm", "Squad",
    "Darkness", "Reveal", "Armor", "Speed", "Firepower", "ICBM",
    "Invulnerability", "Veteran", "IonStorm", "Gas", "Tiberium", "Pod"};

bool IsAsciiSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' ||
           c == '\r';
}

char AsciiLower(char c)
{
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

int32_t __cdecl Parse(const char* name)
{
    if (!name) return -1;
    const char* first = name;
    while (*first && IsAsciiSpace(*first)) ++first;
    const char* last = first;
    while (*last) ++last;
    while (last > first && IsAsciiSpace(last[-1])) --last;
    if (first == last) return -1;

    for (int32_t i = 0; i < kPowerupCount; ++i) {
        const char* p = first;
        const char* q = kPowerupNames[i];
        while (p != last && *q != '\0' && AsciiLower(*p) == AsciiLower(*q)) {
            ++p;
            ++q;
        }
        if (p == last && *q == '\0') return i;
    }
    return -1;
}

int32_t __cdecl OverrideValue(int32_t behavior, int32_t index, int32_t* out)
{
    if (!out) return 0;
    int32_t value = 0;
    if (behavior == -1) {
        value = -2; // Inherit rules default.
    } else if (behavior == 0) {
        value = -1; // Disable.
    } else if (behavior == 1) {
        if (index < 0 || index >= kPowerupCount) return 0;
        value = index; // Fixed powerup.
    } else {
        return 0;
    }
    *out = value;
    return 1;
}

// Returns 1 to stop with success, 0 to stop with failure, -1 to continue.
int32_t Step(void* context, PH_TryDrop try_drop, int32_t powerup, int32_t dx,
             int32_t dy)
{
    const int32_t result = try_drop(context, dx, dy, powerup);
    if (result == 1) return 1;
    if (result < 0) return 0;
    return -1;
}

int32_t __cdecl Place(void* context, int32_t powerup, PH_TryDrop try_drop)
{
    if (!try_drop || powerup < 0 || powerup >= kPowerupCount) return 0;

    for (int32_t radius = 0; radius <= kMaxRadius; ++radius) {
        if (radius == 0) {
            const int32_t status = Step(context, try_drop, powerup, 0, 0);
            if (status >= 0) return status;
            continue;
        }

        // Top line: y = -radius, x = -radius..radius.
        for (int32_t x = -radius; x <= radius; ++x) {
            const int32_t status = Step(context, try_drop, powerup, x, -radius);
            if (status >= 0) return status;
        }

        // Bottom line: y = radius, x = -radius..radius.
        for (int32_t x = -radius; x <= radius; ++x) {
            const int32_t status = Step(context, try_drop, powerup, x, radius);
            if (status >= 0) return status;
        }

        // Left line: corners excluded, y = -radius+1..radius-1.
        for (int32_t y = -radius + 1; y < radius; ++y) {
            const int32_t status = Step(context, try_drop, powerup, -radius, y);
            if (status >= 0) return status;
        }

        // Right line: corners excluded, y = -radius+1..radius-1.
        for (int32_t y = -radius + 1; y < radius; ++y) {
            const int32_t status = Step(context, try_drop, powerup, radius, y);
            if (status >= 0) return status;
        }
    }
    return 0;
}
} // namespace

extern "C" const PhobosDropCrateV1* PhobosDropCrateAPI()
{
    static const PhobosDropCrateV1 table{sizeof(PhobosDropCrateV1), 1, Parse,
                                          OverrideValue, Place};
    return &table;
}
