// SPDX-License-Identifier: GPL-3.0-or-later
#include "strike_api.h"

#include <algorithm>
#include <cstdint>

namespace {
constexpr int64_t kHostMin = -65535;
constexpr int64_t kHostMax = 65535;
constexpr int64_t kMapMin = 0;
constexpr int64_t kMapMax = 32767;
constexpr int32_t kKnownTraits = PH_STRIKE_VALID | PH_STRIKE_NEUTRAL |
                                 PH_STRIKE_HUMAN | PH_STRIKE_DEFEATED |
                                 PH_STRIKE_OBSERVER;

bool ValidGeometry(const PH_StrikeOps* ops)
{
    const int64_t smin = ops->sum_min, smax = ops->sum_max;
    const int64_t dmin = ops->diff_min, dmax = ops->diff_max;
    return smin >= kHostMin && smin <= kHostMax &&
           smax >= kHostMin && smax <= kHostMax &&
           dmin >= kHostMin && dmin <= kHostMax &&
           dmax >= kHostMin && dmax <= kHostMax &&
           smin <= smax && (smax - smin) % 2 == 1 &&
           dmin <= dmax;
}

bool AllowedPoint(const PH_StrikeOps* ops, int64_t x, int64_t y)
{
    if (x < kMapMin || x > kMapMax || y < kMapMin || y > kMapMax) return false;
    const int64_t sum = x + y, diff = x - y;
    return sum >= ops->sum_min && sum <= ops->sum_max &&
           diff >= ops->diff_min && diff <= ops->diff_max;
}

bool Draw(const PH_StrikeOps* ops, int32_t low, int32_t high, int32_t& out)
{
    if (low == high) {
        out = low;
        return true;
    }
    if (low > high || !ops->random) return false;
    int32_t value = 0;
    if (ops->random(ops->context, low, high, &value) != 1 ||
        value < low || value > high)
        return false;
    out = value;
    return true;
}

bool ReadTraits(const PH_StrikeOps* ops, int32_t slot, int32_t& flags)
{
    if (slot < 0 || slot >= ops->house_count) return false;
    flags = ops->traits(ops->context, slot);
    return (flags & ~kKnownTraits) == 0;
}

bool Eligible(int32_t selector, int32_t flags)
{
    if ((flags & PH_STRIKE_VALID) == 0) return false;
    if (flags & (PH_STRIKE_DEFEATED | PH_STRIKE_OBSERVER)) return false;
    if (selector == -1) return (flags & PH_STRIKE_NEUTRAL) == 0;
    return (flags & PH_STRIKE_HUMAN) != 0;
}

int32_t FindEligible(const PH_StrikeOps* ops, int32_t selector, int32_t index)
{
    int32_t seen = 0;
    for (int32_t slot = 0; slot < ops->house_count; ++slot) {
        int32_t flags = 0;
        if (!ReadTraits(ops, slot, flags)) return -1;
        if (!Eligible(selector, flags)) continue;
        if (seen == index) return slot;
        ++seen;
    }
    return -1;
}

struct Target {
    enum Kind { Fixed, OneAxis, Both } kind = Fixed;
    int32_t x = 0, y = 0;
    bool random_x = false;
    int32_t low = 0, high = 0;
    bool needs_draw = false;
};

struct HouseChoice {
    enum Mode { Fixed, FirstNeutral, Random } mode = Fixed;
    int32_t slot = -1;
    int32_t selector = 0;
    int32_t count = 0;
};

bool PrepareHouse(const PH_StrikeOps* ops, int32_t house, HouseChoice& choice)
{
    if (house >= 0) {
        const int32_t slot = ops->resolve(ops->context, house);
        if (slot < 0 || slot >= ops->house_count) return false;
        int32_t flags = 0;
        if (!ReadTraits(ops, slot, flags) || (flags & PH_STRIKE_VALID) == 0)
            return false;
        choice.mode = HouseChoice::Fixed;
        choice.slot = slot;
        return true;
    }
    if (house == -2) {
        for (int32_t slot = 0; slot < ops->house_count; ++slot) {
            int32_t flags = 0;
            if (!ReadTraits(ops, slot, flags)) return false;
            if ((flags & PH_STRIKE_VALID) && (flags & PH_STRIKE_NEUTRAL)) {
                choice.mode = HouseChoice::FirstNeutral;
                choice.slot = slot;
                return true;
            }
        }
        return false;
    }

    int32_t count = 0;
    for (int32_t slot = 0; slot < ops->house_count; ++slot) {
        int32_t flags = 0;
        if (!ReadTraits(ops, slot, flags)) return false;
        if (Eligible(house, flags)) ++count;
    }
    if (count == 0) return false;
    choice.mode = HouseChoice::Random;
    choice.selector = house;
    choice.count = count;
    return true;
}

int32_t __cdecl Plan(const PH_StrikeOps* ops, int32_t id, int32_t weapon,
                     int32_t house, int32_t x, int32_t y,
                     PH_StrikePlan* result)
{
    if (!ops || !result) return 0;
    if (id != 505 && id != 506) return 0;
    if (!ValidGeometry(ops)) return 0;
    if (weapon < 0 || weapon >= ops->weapon_count) return 0;
    if (ops->house_count <= 0 || house < -3) return 0;
    if (!ops->traits) return 0;
    if (house >= 0 && !ops->resolve) return 0;
    if (id == 506 && !ops->waypoint) return 0;

    Target target;
    if (id == 506) {
        if (x < 0) return 0;
        int32_t wx = 0, wy = 0;
        if (ops->waypoint(ops->context, x, &wx, &wy) != 1) return 0;
        if (!AllowedPoint(ops, wx, wy)) return 0;
        target.x = wx;
        target.y = wy;
    } else {
        const bool random_x = x < 0, random_y = y < 0;
        if (!random_x && !random_y) {
            if (!AllowedPoint(ops, x, y)) return 0;
            target.x = x;
            target.y = y;
        } else if (random_x && random_y) {
            target.kind = Target::Both;
            const int64_t per_parity =
                (int64_t(ops->sum_max) - ops->sum_min) / 2 + 1;
            target.needs_draw =
                ops->diff_min != ops->diff_max || per_parity > 1;
        } else {
            const int64_t fixed = random_x ? y : x;
            if (fixed < kMapMin || fixed > kMapMax) return 0;
            int64_t low = 0, high = 0;
            if (random_x) {
                low = (std::max)(int64_t(ops->sum_min) - fixed,
                                 int64_t(ops->diff_min) + fixed);
                high = (std::min)(int64_t(ops->sum_max) - fixed,
                                  int64_t(ops->diff_max) + fixed);
            } else {
                low = (std::max)(int64_t(ops->sum_min) - fixed,
                                 fixed - int64_t(ops->diff_max));
                high = (std::min)(int64_t(ops->sum_max) - fixed,
                                  fixed - int64_t(ops->diff_min));
            }
            low = (std::max)(low, kMapMin);
            high = (std::min)(high, kMapMax);
            if (low > high) return 0;
            target.kind = Target::OneAxis;
            target.random_x = random_x;
            target.x = random_x ? 0 : static_cast<int32_t>(fixed);
            target.y = random_x ? static_cast<int32_t>(fixed) : 0;
            target.low = static_cast<int32_t>(low);
            target.high = static_cast<int32_t>(high);
            target.needs_draw = target.low != target.high;
        }
    }

    HouseChoice house_choice;
    if (!PrepareHouse(ops, house, house_choice)) return 0;
    const bool house_draw =
        house_choice.mode == HouseChoice::Random && house_choice.count > 1;
    if ((target.needs_draw || house_draw) && !ops->random) return 0;

    int32_t tx = target.x, ty = target.y;
    if (target.kind == Target::OneAxis) {
        int32_t value = 0;
        if (!Draw(ops, target.low, target.high, value)) return 0;
        if (target.random_x)
            tx = value;
        else
            ty = value;
        if (!AllowedPoint(ops, tx, ty)) return 0;
    } else if (target.kind == Target::Both) {
        int32_t diff = ops->diff_min;
        if (ops->diff_min != ops->diff_max &&
            !Draw(ops, ops->diff_min, ops->diff_max, diff))
            return 0;
        const int64_t d = diff;
        const bool odd_d = d % 2 != 0;
        const bool odd_min = ops->sum_min % 2 != 0;
        const int64_t first = int64_t(ops->sum_min) + (odd_d == odd_min ? 0 : 1);
        const int64_t count =
            (int64_t(ops->sum_max) - ops->sum_min) / 2 + 1;
        int32_t index = 0;
        if (count > 1 &&
            !Draw(ops, 0, static_cast<int32_t>(count - 1), index))
            return 0;
        const int64_t sum = first + 2 * int64_t(index);
        const int64_t px = (sum + d) / 2, py = (sum - d) / 2;
        if (!AllowedPoint(ops, px, py)) return 0;
        tx = static_cast<int32_t>(px);
        ty = static_cast<int32_t>(py);
    }

    int32_t slot = house_choice.slot;
    if (house_choice.mode == HouseChoice::Random) {
        int32_t pick = 0;
        if (house_choice.count > 1 &&
            !Draw(ops, 0, house_choice.count - 1, pick))
            return 0;
        slot = FindEligible(ops, house_choice.selector, pick);
        if (slot < 0) return 0;
    }

    result->slot = slot;
    result->x = tx;
    result->y = ty;
    return 1;
}
}

extern "C" const PhobosMapStrikeV1* PhobosMapStrikeAPI()
{
    static const PhobosMapStrikeV1 table{sizeof(PhobosMapStrikeV1), 1, Plan};
    return &table;
}
