// SPDX-License-Identifier: GPL-3.0-or-later
#include "build_limits_api.h"

namespace {

int64_t EffectiveLimit(int32_t base, int64_t bonus, uint32_t extra_size, int32_t ceiling) {
    int64_t effective = static_cast<int64_t>(base) + bonus;
    if (effective > INT32_MAX) {
        effective = INT32_MAX;
    }
    if (extra_size > 0 && ceiling > 0 && effective > ceiling) {
        effective = ceiling;
    }
    return effective;
}

static int32_t __cdecl Blocked(void* context, PH_LimitCountV1 count, const PH_LimitTermV1* members,
    uint32_t size, const PH_LimitTermV1* extras, uint32_t extra_size, int32_t product,
    int32_t factor, int32_t shared, int32_t any, int32_t queue, int32_t ceiling) {
    if (count == nullptr || members == nullptr || size == 0 || product < 0 || factor <= 0) {
        return 0;
    }
    if (extra_size > 0 && extras == nullptr) {
        return 0;
    }

    int64_t bonus = 0;
    for (uint32_t i = 0; i < extra_size; ++i) {
        const PH_LimitTermV1& term = extras[i];
        if (term.slot < 0 || term.weight <= 0) {
            return 0;
        }
        int32_t owned = count(context, term.slot, 0, 1);
        if (owned < 0) {
            return 0;
        }
        if (term.limit > 0 && owned > term.limit) {
            owned = term.limit;
        }
        const int64_t contribution = static_cast<int64_t>(owned) * static_cast<int64_t>(term.weight);
        if (contribution > INT32_MAX - bonus) {
            bonus = INT32_MAX;
        } else {
            bonus += contribution;
        }
    }

    if (shared == 1) {
        const PH_LimitTermV1& first = members[0];
        if (first.slot < 0 || first.weight <= 0 || first.limit < 0) {
            return 0;
        }
        const int64_t limit = EffectiveLimit(first.limit, bonus, extra_size, ceiling);
        int64_t sum = 0;
        for (uint32_t i = 0; i < size; ++i) {
            const PH_LimitTermV1& term = members[i];
            if (term.slot < 0 || term.weight <= 0 || term.limit < 0) {
                return 0;
            }
            const int32_t amount = count(context, term.slot, queue, 0);
            if (amount < 0) {
                return 0;
            }
            const int64_t contribution = static_cast<int64_t>(amount) * static_cast<int64_t>(term.weight);
            sum += contribution;
            // Previous iterations were bounded by the effective 32-bit cap.
            if (sum + factor > limit) return 1;
        }
        return 0;
    }

    const bool blockOnAny = (any == 1);
    for (uint32_t i = 0; i < size; ++i) {
        const PH_LimitTermV1& term = members[i];
        if (term.slot < 0 || term.weight <= 0 || term.limit < 0) {
            return 0;
        }
        const int64_t limit = EffectiveLimit(term.limit, bonus, extra_size, ceiling);
        const int32_t amount = count(context, term.slot, queue, 0);
        if (amount < 0) {
            return 0;
        }
        const int64_t contribution = static_cast<int64_t>(amount) * static_cast<int64_t>(term.weight);
        const bool reached = (term.slot == product)
            ? (contribution + static_cast<int64_t>(factor) > limit)
            : (contribution >= limit);
        if (blockOnAny) {
            if (reached) {
                return 1;
            }
        } else if (!reached) {
            return 0;
        }
    }
    return blockOnAny ? 0 : 1;
}

} // namespace

static const PhobosBuildLimitsV1 kBuildLimits = {
    static_cast<uint32_t>(sizeof(PhobosBuildLimitsV1)),
    1u,
    &Blocked
};

extern "C" const PhobosBuildLimitsV1* PhobosBuildLimitsAPI() {
    return &kBuildLimits;
}
