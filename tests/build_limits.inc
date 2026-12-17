// SPDX-License-Identifier: GPL-3.0-or-later
#include "build_limits_api.h"

namespace {

struct BuildLimitFixture {
    int32_t base[8];
    int32_t queued[8];
    int32_t external[8];
    int32_t calls;
    int32_t member_calls;
    int32_t extra_calls;
    int32_t bad_args;
    int32_t expected_queue;
};

int32_t __cdecl BuildLimitFixtureCount(void* context, int32_t slot, int32_t queued, int32_t extra) {
    BuildLimitFixture* fixture = static_cast<BuildLimitFixture*>(context);
    if (fixture == nullptr || slot >= 8) {
        return -1;
    }
    if (slot < 0) {
        ++fixture->bad_args;
        return 1;
    }
    ++fixture->calls;
    if (extra != 0) {
        ++fixture->extra_calls;
        if (queued != 0 || extra != 1) {
            ++fixture->bad_args;
        }
        return fixture->external[slot];
    }
    ++fixture->member_calls;
    if (queued != fixture->expected_queue) {
        ++fixture->bad_args;
    }
    return (queued != 0 ? fixture->queued : fixture->base)[slot];
}

int32_t RunBuildLimit(const PhobosBuildLimitsV1* api, BuildLimitFixture& fixture,
    const PH_LimitTermV1* members, uint32_t size,
    const PH_LimitTermV1* extras = nullptr, uint32_t extra_size = 0,
    int32_t product = 0, int32_t factor = 1, int32_t shared = 0,
    int32_t any = 0, int32_t queue = 0, int32_t ceiling = 0) {
    fixture.calls = 0;
    fixture.member_calls = 0;
    fixture.extra_calls = 0;
    fixture.bad_args = 0;
    fixture.expected_queue = queue;
    return api->blocked(&fixture, &BuildLimitFixtureCount, members, size, extras, extra_size,
        product, factor, shared, any, queue, ceiling);
}

} // namespace

static void CheckBuildLimits(const PhobosBuildLimitsV1* api, void (*verify)(bool, const char*)) {
    if (verify == nullptr) {
        return;
    }
    if (api == nullptr) {
        verify(false, "api table");
        return;
    }
    verify(api->struct_size == sizeof(PhobosBuildLimitsV1), "struct_size");
    verify(api->semantics == 1u, "semantics");
    verify(api->blocked != nullptr, "blocked entry point");
    if (api->blocked == nullptr) {
        return;
    }

    const PH_LimitTermV1 one[] = {{0, 1, 5}};
    const PH_LimitTermV1 pair[] = {{0, 1, 5}, {1, 1, 1}};
    {
        BuildLimitFixture f{};
        f.base[0] = 5;
        verify(RunBuildLimit(api, f, one, 1, nullptr, 0, 1, 2, 0, 1) == 1 && f.calls == 1,
            "any non-product reached");
        f.base[0] = 4;
        verify(RunBuildLimit(api, f, one, 1, nullptr, 0, 1, 2, 0, 1) == 0,
            "any non-product below limit");
        verify(RunBuildLimit(api, f, one, 1, nullptr, 0, 9, 100, 0, 1) == 0,
            "factor only applies to product slots");
    }
    {
        BuildLimitFixture f{};
        const PH_LimitTermV1 product[] = {{2, 2, 5}};
        f.base[2] = 2;
        verify(RunBuildLimit(api, f, product, 1, nullptr, 0, 2, 1, 0, 1) == 0,
            "product bonus must exceed limit");
        verify(RunBuildLimit(api, f, product, 1, nullptr, 0, 2, 2, 0, 1) == 1,
            "product factor reaches limit");
    }
    {
        BuildLimitFixture f{};
        const PH_LimitTermV1 mixed[] = {{0, 1, 4}, {2, 2, 5}};
        f.base[0] = 4;
        f.base[2] = 2;
        verify(RunBuildLimit(api, f, mixed, 2, nullptr, 0, 2, 2, 0, 0) == 1,
            "mixed product and non-product all reached");
        verify(RunBuildLimit(api, f, mixed, 2, nullptr, 0, 2, 1, 0, 0) == 0,
            "mixed mode fails when product is not reached");
    }
    {
        BuildLimitFixture f{};
        f.base[0] = 5;
        f.base[1] = 0;
        verify(RunBuildLimit(api, f, pair, 2, nullptr, 0, 9, 1, 0, 1) == 1 && f.calls == 1,
            "any short circuits on first reached");
        f = BuildLimitFixture{};
        f.base[0] = 4;
        f.base[1] = 10;
        verify(RunBuildLimit(api, f, pair, 2, nullptr, 0, 9, 1, 0, 0) == 0 && f.calls == 1,
            "all short circuits on first unreached");
        f = BuildLimitFixture{};
        f.base[0] = 5;
        f.base[1] = 1;
        verify(RunBuildLimit(api, f, pair, 2, nullptr, 0, 9, 1, 0, 0) == 1 && f.calls == 2,
            "all blocks when every member is reached");
    }
    {
        BuildLimitFixture f{};
        const PH_LimitTermV1 sharedFirst[] = {{0, 1, 10}, {1, 2, 3}};
        const PH_LimitTermV1 sharedBlock[] = {{0, 1, 6}, {1, 2, 3}};
        f.base[0] = 2;
        f.base[1] = 2;
        verify(RunBuildLimit(api, f, sharedFirst, 2, nullptr, 0, 7, 1, 1, 0) == 0 && f.calls == 2,
            "shared uses first base limit and sums contributions");
        f = BuildLimitFixture{};
        f.base[0] = 2;
        f.base[1] = 2;
        verify(RunBuildLimit(api, f, sharedBlock, 2, nullptr, 0, 7, 1, 1, 0) == 1,
            "shared ignores product membership");
    }
    {
        BuildLimitFixture f{};
        const PH_LimitTermV1 member[] = {{0, 1, 5}};
        const PH_LimitTermV1 extra[] = {{3, 1, -2}};
        f.base[0] = 4;
        f.base[3] = 0;
        f.queued[3] = 0;
        f.external[3] = 5;
        verify(RunBuildLimit(api, f, member, 1, extra, 1, 0, 2, 0, 1) == 0 &&
            f.extra_calls == 1 && f.member_calls == 1 && f.bad_args == 0,
            "external bonus uses queued 0 extra 1 and uncapped negative limit");

        f = BuildLimitFixture{};
        const PH_LimitTermV1 capExtra[] = {{3, 2, 4}};
        f.base[0] = 19;
        f.external[3] = 10;
        verify(RunBuildLimit(api, f, member, 1, capExtra, 1, 0, 1, 0, 1) == 1 &&
            f.extra_calls == 1 && f.bad_args == 0,
            "extra count is capped before weighting");

        f = BuildLimitFixture{};
        const PH_LimitTermV1 ceilingExtra[] = {{3, 1, 0}};
        f.base[0] = 10;
        f.external[3] = 8;
        verify(RunBuildLimit(api, f, member, 1, ceilingExtra, 1, 0, 1, 0, 1, 0, 10) == 1,
            "ceiling caps effective limit when extras exist");
        verify(RunBuildLimit(api, f, member, 1, ceilingExtra, 1, 0, 1, 0, 1, 0, -5) == 0,
            "non-positive ceiling is ignored");
        f.base[0] = 20;
        verify(RunBuildLimit(api, f, member, 1, ceilingExtra, 1, 0, 1, 0, 1, 0, -5) == 1,
            "non-positive ceiling remains valid");

        f = BuildLimitFixture{};
        const PH_LimitTermV1 highLimit[] = {{0, 1, 20}};
        f.base[0] = 10;
        verify(RunBuildLimit(api, f, highLimit, 1, nullptr, 0, 0, 1, 0, 1, 0, 5) == 0,
            "ceiling requires extras");
    }
    {
        BuildLimitFixture f{};
        const PH_LimitTermV1 queuedMember[] = {{1, 2, 6}};
        f.base[1] = 0;
        f.queued[1] = 3;
        verify(RunBuildLimit(api, f, queuedMember, 1, nullptr, 0, 9, 1, 0, 1, 7) == 1 &&
            f.bad_args == 0 && f.member_calls == 1 && f.extra_calls == 0,
            "queued member counts use queue argument");
    }
    {
        BuildLimitFixture f{};
        const PH_LimitTermV1 valid[] = {{0, 1, 1}};
        f.base[0] = 2;
        verify(api->blocked(&f, nullptr, valid, 1, nullptr, 0, 0, 1, 0, 1, 0, 0) == 0,
            "null count callback fails open");
        verify(api->blocked(&f, &BuildLimitFixtureCount, nullptr, 1, nullptr, 0, 0, 1, 0, 1, 0, 0) == 0,
            "null members fail open");
        verify(api->blocked(&f, &BuildLimitFixtureCount, valid, 0, nullptr, 0, 0, 1, 0, 1, 0, 0) == 0,
            "zero size fails open");
        verify(api->blocked(&f, &BuildLimitFixtureCount, valid, 1, nullptr, 1, 0, 1, 0, 1, 0, 0) == 0,
            "null extras with extras size fails open");
        verify(RunBuildLimit(api, f, valid, 1, nullptr, 0, 0, 0, 0, 1) == 0, "zero factor fails open");
        verify(RunBuildLimit(api, f, valid, 1, nullptr, 0, 0, -3, 0, 1) == 0, "negative factor fails open");

        const PH_LimitTermV1 badSlot[] = {{-1, 1, 1}};
        const PH_LimitTermV1 zeroWeight[] = {{0, 0, 0}};
        const PH_LimitTermV1 negLimit[] = {{0, 1, -1}};
        f.base[0] = 100;
        verify(RunBuildLimit(api, f, badSlot, 1, nullptr, 0, 0, 1, 0, 1) == 0,
            "negative slot fails open");
        verify(RunBuildLimit(api, f, zeroWeight, 1, nullptr, 0, 9, 1, 0, 1) == 0,
            "zero weight fails open");
        verify(RunBuildLimit(api, f, negLimit, 1, nullptr, 0, 0, 1, 0, 1) == 0,
            "negative member limit fails open");

        const PH_LimitTermV1 negCountMember[] = {{0, 1, 1}};
        f = BuildLimitFixture{};
        f.base[0] = -1;
        verify(RunBuildLimit(api, f, negCountMember, 1, nullptr, 0, 0, 1, 0, 1) == 0,
            "negative member count fails open");

        const PH_LimitTermV1 extraSlot[] = {{-1, 1, 0}};
        const PH_LimitTermV1 extraWeight[] = {{3, 0, 0}};
        f = BuildLimitFixture{};
        f.base[0] = 100;
        verify(RunBuildLimit(api, f, valid, 1, extraSlot, 1, 0, 1, 0, 1) == 0,
            "negative extra slot fails open");
        verify(RunBuildLimit(api, f, valid, 1, extraWeight, 1, 0, 1, 0, 1) == 0,
            "zero extra weight fails open");

        const PH_LimitTermV1 extraNum[] = {{3, 1, 5}};
        f = BuildLimitFixture{};
        f.base[0] = 100;
        f.external[3] = -1;
        verify(RunBuildLimit(api, f, valid, 1, extraNum, 1, 0, 1, 0, 1) == 0 && f.extra_calls == 1,
            "negative extra count fails open before capping");
    }
    {
        BuildLimitFixture f{};
        const PH_LimitTermV1 overflowProduct[] = {{0, INT32_MAX, INT32_MAX}};
        f.base[0] = INT32_MAX;
        verify(RunBuildLimit(api, f, overflowProduct, 1, nullptr, 0, 0, INT32_MAX, 0, 1) == 1,
            "product contribution and factor overflow safely");
        verify(RunBuildLimit(api, f, overflowProduct, 1, nullptr, 0, 9, 1, 0, 1) == 1,
            "non-product contribution overflow safely");

        f = BuildLimitFixture{};
        const PH_LimitTermV1 oneMax[] = {{0, 1, INT32_MAX}};
        const PH_LimitTermV1 fiveExtra[] = {{3, 1, 0}};
        f.base[0] = INT32_MAX;
        f.external[3] = 5;
        verify(RunBuildLimit(api, f, oneMax, 1, fiveExtra, 1, 0, 1, 0, 1) == 1,
            "effective limit clamps to INT32_MAX");

        f = BuildLimitFixture{};
        const PH_LimitTermV1 zeroMember[] = {{0, 1, 0}};
        const PH_LimitTermV1 hugeExtras[] = {{3, INT32_MAX, 0}, {4, INT32_MAX, 0}};
        f.base[0] = 0;
        f.external[3] = INT32_MAX;
        f.external[4] = INT32_MAX;
        verify(RunBuildLimit(api, f, zeroMember, 1, hugeExtras, 2, 0, 1, 0, 1) == 0,
            "bonus sum clamps and does not overflow");

        f = BuildLimitFixture{};
        const PH_LimitTermV1 bigShared[] = {
            {0, INT32_MAX, INT32_MAX}, {1, INT32_MAX, INT32_MAX}, {2, INT32_MAX, INT32_MAX}
        };
        f.base[0] = INT32_MAX;
        f.base[1] = INT32_MAX;
        f.base[2] = INT32_MAX;
        verify(RunBuildLimit(api, f, bigShared, 3, nullptr, 0, 0, 1, 1, 0) == 1,
            "shared sum clamps and does not overflow");
    }
}
