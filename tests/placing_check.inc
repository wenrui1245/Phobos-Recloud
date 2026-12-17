// SPDX-License-Identifier: GPL-3.0-or-later
#include "placing_api.h"

static bool PhobosPlacingCheck_IsValidAssignment(
    uint32_t units, uint32_t cells, uint32_t edges,
    const uint32_t* offsets, const uint32_t* choices, const uint32_t* results) {
    if (offsets == nullptr || results == nullptr) {
        return units == 0u && edges == 0u;
    }
    if (edges != 0u && choices == nullptr) {
        return false;
    }
    for (uint32_t u = 0u; u < units; ++u) {
        if (offsets[u] > offsets[u + 1u] || offsets[u + 1u] > edges) {
            return false;
        }
        const uint32_t cell = results[u];
        if (cell >= cells) {
            return false;
        }
        bool in_choices = false;
        for (uint32_t i = offsets[u]; i < offsets[u + 1u]; ++i) {
            if (choices[i] == cell) {
                in_choices = true;
                break;
            }
        }
        if (!in_choices) {
            return false;
        }
        for (uint32_t v = 0u; v < u; ++v) {
            if (results[v] == cell) {
                return false;
            }
        }
    }
    return true;
}

static void CheckPlacing(const PhobosPlacingV1* api, void (*verify)(bool, const char*)) {
    if (verify == nullptr) {
        return;
    }
    if (api == nullptr) {
        verify(false, "PhobosPlacingAPI returned a null table");
        return;
    }
    if (api->schedule == nullptr || api->assign == nullptr) {
        verify(false, "placing API has a null callback");
        return;
    }

    struct ScheduleCase {
        uint32_t elapsed;
        uint32_t expected;
        const char* message;
    };
    const uint32_t check = static_cast<uint32_t>(PH_PLACE_CHECK);
    const uint32_t move = static_cast<uint32_t>(PH_PLACE_MOVE);
    const uint32_t last = static_cast<uint32_t>(PH_PLACE_LAST);
    static const ScheduleCase schedule_cases[] = {
        {0u, check | move, "schedule(0) is CHECK|MOVE"},
        {1u, 0u, "schedule(1) is zero"},
        {7u, 0u, "schedule(7) is zero"},
        {8u, check, "schedule(8) is CHECK"},
        {16u, check, "schedule(16) is CHECK"},
        {39u, 0u, "schedule(39) is zero"},
        {40u, check | move, "schedule(40) is CHECK|MOVE"},
        {48u, check, "schedule(48) is CHECK"},
        {79u, 0u, "schedule(79) is zero"},
        {80u, check | move, "schedule(80) is CHECK|MOVE"},
        {120u, check | move, "schedule(120) is CHECK|MOVE"},
        {200u, check | move, "schedule(200) is CHECK|MOVE"},
        {232u, check, "schedule(232) is CHECK"},
        {239u, 0u, "schedule(239) is zero"},
        {240u, check | last, "schedule(240) is CHECK|LAST"},
        {241u, check | last, "schedule(241) is CHECK|LAST"},
        {248u, check | last, "schedule(248) is CHECK|LAST"},
        {400u, check | last, "schedule(400) is CHECK|LAST"},
        {0xFFFFFFFFu, check | last, "schedule(UINT32_MAX) is CHECK|LAST"}
    };
    for (const ScheduleCase& test_case : schedule_cases) {
        verify(api->schedule(test_case.elapsed) == test_case.expected,
               test_case.message);
    }

    const uint32_t empty_offsets[] = {0u};
    uint32_t empty_results[] = {0x5A5A5A5Au};
    verify(api->assign(0u, 0u, 0u, empty_offsets, nullptr, empty_results) == 1,
           "assign accepts an empty task");
    verify(empty_results[0] == 0x5A5A5A5Au,
           "assign empty task leaves results untouched");
    verify(api->assign(0u, 0u, 0u, empty_offsets, nullptr, nullptr) == 1,
           "assign empty task accepts null output");

    const uint32_t pref_offsets[] = {0u, 2u, 4u, 6u};
    const uint32_t pref_choices[] = {0u, 1u, 2u, 0u, 0u, 3u};
    uint32_t pref_results[] = {99u, 99u, 99u};
    verify(api->assign(3u, 4u, 6u, pref_offsets, pref_choices, pref_results) == 1,
           "assign succeeds with a preferred empty candidate");
    verify(pref_results[0] == 0u && pref_results[1] == 2u && pref_results[2] == 3u,
           "assign prefers empty cells before rematching");
    verify(PhobosPlacingCheck_IsValidAssignment(
               3u, 4u, 6u, pref_offsets, pref_choices, pref_results),
           "preferred-empty assignment is valid");

    const uint32_t rematch_offsets[] = {0u, 2u, 3u};
    const uint32_t rematch_choices[] = {0u, 1u, 0u};
    uint32_t rematch_results[] = {77u, 77u};
    verify(api->assign(2u, 2u, 3u, rematch_offsets, rematch_choices,
                       rematch_results) == 1,
           "assign rematches an occupied cell");
    verify(rematch_results[0] == 1u && rematch_results[1] == 0u,
           "assign rematch yields forced cells");
    verify(PhobosPlacingCheck_IsValidAssignment(
               2u, 2u, 3u, rematch_offsets, rematch_choices, rematch_results),
           "rematch assignment is valid");

    const uint32_t sparse_choices[] = {9999999u, 3u, 9999999u};
    verify(api->assign(2u, 10000000u, 3u, rematch_offsets, sparse_choices, rematch_results) == 1 &&
               rematch_results[0] == 3u && rematch_results[1] == 9999999u,
           "sparse rematch returns original cell indices");

    const uint32_t chain_offsets[] = {0u, 2u, 4u, 5u};
    const uint32_t chain_choices[] = {0u, 1u, 1u, 2u, 0u};
    uint32_t chain_results[] = {88u, 88u, 88u};
    verify(api->assign(3u, 3u, 5u, chain_offsets, chain_choices,
                       chain_results) == 1,
           "assign finds a multi-step augmenting path");
    verify(PhobosPlacingCheck_IsValidAssignment(
               3u, 3u, 5u, chain_offsets, chain_choices, chain_results),
           "multi-step rematch assignment is valid");

    const uint32_t no_solution_offsets[] = {0u, 2u, 4u, 6u};
    const uint32_t no_solution_choices[] = {0u, 1u, 0u, 1u, 0u, 1u};
    uint32_t no_solution_results[] = {0x11111111u, 0x22222222u, 0x33333333u};
    verify(api->assign(3u, 2u, 6u, no_solution_offsets, no_solution_choices,
                       no_solution_results) == 0,
           "assign reports an impossible matching");
    verify(no_solution_results[0] == 0x11111111u &&
           no_solution_results[1] == 0x22222222u &&
           no_solution_results[2] == 0x33333333u,
           "assign failure leaves results untouched");

    const uint32_t one_offset[] = {0u, 1u};
    const uint32_t one_choice[] = {0u};
    uint32_t error_results[] = {0xDEADBEEFu, 0xCAFEBABEu, 0x01020304u};

    verify(api->assign(1u, 2u, 1u, nullptr, one_choice, error_results) == 0,
           "assign rejects null offsets");
    verify(error_results[0] == 0xDEADBEEFu,
           "null offsets leaves results untouched");

    error_results[0] = 0xDEADBEEFu;
    verify(api->assign(1u, 2u, 1u, one_offset, nullptr, error_results) == 0,
           "assign rejects null choices with edges");
    verify(error_results[0] == 0xDEADBEEFu,
           "null choices leaves results untouched");

    verify(api->assign(1u, 2u, 1u, one_offset, one_choice, nullptr) == 0,
           "assign rejects null results");

    const uint32_t bad_start_offsets[] = {1u, 2u};
    const uint32_t two_choices[] = {0u, 1u};
    error_results[0] = 0xDEADBEEFu;
    verify(api->assign(1u, 2u, 2u, bad_start_offsets, two_choices,
                       error_results) == 0,
           "assign rejects nonzero leading offset");
    verify(error_results[0] == 0xDEADBEEFu,
           "bad leading offset leaves results untouched");

    const uint32_t bad_end_offsets[] = {0u, 1u};
    error_results[0] = 0xDEADBEEFu;
    verify(api->assign(1u, 2u, 2u, bad_end_offsets, two_choices,
                       error_results) == 0,
           "assign rejects trailing offset not equal to edges");
    verify(error_results[0] == 0xDEADBEEFu,
           "bad trailing offset leaves results untouched");

    const uint32_t nonmonotonic_offsets[] = {0u, 2u, 1u, 3u};
    const uint32_t three_choices[] = {0u, 1u, 2u};
    error_results[0] = 0xDEADBEEFu;
    error_results[1] = 0xCAFEBABEu;
    error_results[2] = 0x01020304u;
    verify(api->assign(3u, 3u, 3u, nonmonotonic_offsets, three_choices,
                       error_results) == 0,
           "assign rejects non-monotonic offsets");
    verify(error_results[0] == 0xDEADBEEFu &&
           error_results[1] == 0xCAFEBABEu &&
           error_results[2] == 0x01020304u,
           "non-monotonic offsets leaves results untouched");

    const uint32_t beyond_edges_offsets[] = {0u, 3u, 2u};
    error_results[0] = 0xDEADBEEFu;
    verify(api->assign(2u, 2u, 2u, beyond_edges_offsets, two_choices,
                       error_results) == 0,
           "assign rejects offsets beyond edges");
    verify(error_results[0] == 0xDEADBEEFu,
           "offset beyond edges leaves results untouched");

    const uint32_t out_of_range_choice[] = {2u};
    error_results[0] = 0xDEADBEEFu;
    verify(api->assign(1u, 2u, 1u, one_offset, out_of_range_choice,
                       error_results) == 0,
           "assign rejects an out-of-range choice");
    verify(error_results[0] == 0xDEADBEEFu,
           "out-of-range choice leaves results untouched");

    error_results[0] = 0xDEADBEEFu;
    verify(api->assign(1u, 0u, 1u, one_offset, one_choice,
                       error_results) == 0,
           "assign rejects a choice when cells is zero");
    verify(error_results[0] == 0xDEADBEEFu,
           "zero cells error leaves results untouched");

    error_results[0] = 0xDEADBEEFu;
    verify(api->assign(0u, 1u, 1u, empty_offsets, one_choice,
                       error_results) == 0,
           "assign rejects empty units with nonzero edges");
    verify(error_results[0] == 0xDEADBEEFu,
           "invalid empty task leaves results untouched");
}

static void CheckAutoPlace(const PhobosPlacingAutoV1* api,
                           void (*verify)(bool, const char*)) {
    if (verify == nullptr) {
        return;
    }
    if (api == nullptr || api->base.struct_size < sizeof(*api) || api->decide == nullptr) {
        verify(false, "Auto placing API and decide callback must be non-null");
        return;
    }

    auto expect = [&](uint32_t kind, uint32_t state, uint32_t elapsed,
                      uint32_t since_move, bool pass_delay,
                      uint32_t want_action, uint32_t want_delay,
                      const char* what) {
        uint32_t delay = 0xDEADBEEFu;
        const uint32_t action = api->decide(
            kind, state, elapsed, since_move, pass_delay ? &delay : nullptr);
        bool ok = action == want_action;
        if (pass_delay && delay != want_delay) {
            ok = false;
        }
        verify(ok, what);
    };

    const uint32_t kinds[] = { PH_AUTO_DEPLOY, PH_AUTO_AI };
    const uint32_t invalid_kinds[] = { 0u, 3u, UINT32_MAX };
    const uint32_t invalid_states[] = { 3u, UINT32_MAX };

    expect(PH_AUTO_DEPLOY, PH_AUTO_CLEAR, 0u, 0u, false, PH_AUTO_ABORT, 0u,
        "DeploysInto rejects a null delay");
    expect(PH_AUTO_AI, PH_AUTO_MOBILE, 0u, 0u, false, PH_AUTO_ABORT, 0u,
        "AI rejects a null delay");

    for (uint32_t bad_kind : invalid_kinds) {
        expect(bad_kind, PH_AUTO_CLEAR, 0u, 0u, true, PH_AUTO_ABORT, 0u,
            "Invalid placement kind aborts and clears delay");
        expect(bad_kind, PH_AUTO_MOBILE, 0u, 0u, true, PH_AUTO_ABORT, 0u,
            "Invalid placement kind aborts for MOBILE and clears delay");
    }

    for (uint32_t kind : kinds) {
        for (uint32_t bad_state : invalid_states) {
            expect(kind, bad_state, 0u, 0u, true, PH_AUTO_ABORT, 0u,
                "Invalid state aborts and clears delay for both roles");
        }
        expect(kind, PH_AUTO_BLOCKED, 0u, 0u, true, PH_AUTO_ABORT, 0u,
            "Hard obstacle state aborts and clears delay for both roles");
    }

    const uint32_t clear_elapsed[] = { 0u, 239u, 240u, 241u, UINT32_MAX };
    for (uint32_t kind : kinds) {
        for (uint32_t elapsed : clear_elapsed) {
            expect(kind, PH_AUTO_CLEAR, elapsed, UINT32_MAX, true,
                PH_AUTO_PLACE, 0u,
                "CLEAR places at and beyond timeout for both roles");
        }
    }

    const uint32_t timeout_elapsed[] = { 240u, 241u, UINT32_MAX };
    for (uint32_t kind : kinds) {
        for (uint32_t elapsed : timeout_elapsed) {
            expect(kind, PH_AUTO_MOBILE, elapsed, UINT32_MAX, true,
                PH_AUTO_ABORT, 0u,
                "MOBILE timeout aborts before any move for both roles");
        }
        expect(kind, PH_AUTO_MOBILE, 0u, UINT32_MAX, true, PH_AUTO_MOVE, 8u,
            "First MOBILE attempt orders a move for both roles");
        expect(kind, PH_AUTO_MOBILE, 239u, UINT32_MAX, true, PH_AUTO_MOVE, 1u,
            "First move remains allowed just before timeout for both roles");
        expect(kind, PH_AUTO_MOBILE, 17u, 40u, true, PH_AUTO_MOVE, 7u,
            "MOBILE interval of 40 frames orders a move for both roles");
        expect(kind, PH_AUTO_MOBILE, 41u, 41u, true, PH_AUTO_MOVE, 7u,
            "MOBILE interval above 40 frames orders a move for both roles");
    }

    struct WaitCase {
        uint32_t elapsed;
        uint32_t since_move;
        uint32_t delay;
        const char* what;
    };
    const WaitCase wait_cases[] = {
        { 0u, 0u, 8u, "Aligned MOBILE wait uses the 8-frame check cadence" },
        { 8u, 8u, 8u, "Aligned MOBILE wait repeats every 8 frames" },
        { 32u, 32u, 8u, "MOBILE wait caps at the next move boundary" },
        { 33u, 33u, 7u, "MOBILE wait reaches the move boundary from frame 33" },
        { 39u, 39u, 1u, "MOBILE wait reaches the move boundary from frame 39" },
        { 34u, 39u, 1u, "MOBILE wait is capped by the next move opportunity" },
        { 239u, 0u, 1u, "MOBILE wait is capped by the timeout boundary" },
        { 238u, 0u, 2u, "Unaligned MOBILE wait respects the timeout boundary" },
        { 233u, 0u, 7u, "Unaligned MOBILE wait targets the final check" },
        { 232u, 0u, 8u, "MOBILE wait at frame 232 reaches timeout exactly" },
        { 231u, 0u, 1u, "Unaligned MOBILE wait targets the next 8-frame check" },
        { 237u, 0u, 3u, "Unaligned MOBILE wait near timeout stays in bounds" },
        { 1u, 0u, 7u, "Unaligned first-frame wait targets frame 8" },
        { 3u, 3u, 5u, "Unaligned MOBILE wait targets the next 8-frame check" },
        { 7u, 0u, 1u, "Unaligned MOBILE wait reaches frame 8" },
        { 41u, 1u, 7u, "Post-move unaligned wait targets frame 48" },
        { 225u, 0u, 7u, "Unaligned MOBILE wait targets the next check" },
        { 223u, 32u, 1u, "Unaligned wait prefers the nearer move boundary" },
        { 239u, 38u, 1u, "Unaligned wait combines move and timeout caps" }
    };
    for (uint32_t kind : kinds) {
        for (const WaitCase& c : wait_cases) {
            expect(kind, PH_AUTO_MOBILE, c.elapsed, c.since_move, true,
                PH_AUTO_WAIT, c.delay, c.what);
        }
    }
}
