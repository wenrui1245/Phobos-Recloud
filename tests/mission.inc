// SPDX-License-Identifier: GPL-3.0-or-later
#include "mission_api.h"

static bool MissionSame(const wchar_t* a, const wchar_t* b)
{
    while (*a == *b) {
        if (*a == L'\0') return true;
        ++a;
        ++b;
    }
    return false;
}

static void CheckMission(const PhobosMissionV1* api, void (*verify)(bool, const char*))
{
    if (!verify) return;
    verify(api != nullptr, "api non-null");
    if (!api) return;
    verify(api->struct_size == static_cast<uint32_t>(sizeof(PhobosMissionV1)),
           "struct size");
    verify(api->semantics == 1, "semantics");
    verify(api->configure != nullptr && api->format != nullptr && api->label != nullptr,
           "callbacks non-null");
    if (!api->configure || !api->format || !api->label) return;

    PH_MissionTimer state{0, 0, 0};
    verify(api->configure(&state, 2, 100, 1) == 1 && state.mode == 2 &&
           state.base == 100 && state.reverse == 1, "configure valid");
    verify(api->configure(&state, 9, 77, 7) == 1 && state.mode == 2 &&
           state.base == 77 && state.reverse == 1, "configure invalid retains");
    verify(api->configure(&state, -1, 55, 0) == 1 && state.mode == 2 &&
           state.base == 55 && state.reverse == 0, "configure invalid mode");
    verify(api->configure(&state, 4, 88, 2) == 1 && state.mode == 4 &&
           state.base == 88 && state.reverse == 0, "configure invalid reverse");
    verify(api->configure(nullptr, 0, 0, 0) == 0, "configure null state");

    auto fmtOk = [&](PH_MissionTimer timer, int32_t seconds, int32_t variable,
                     const wchar_t* expected, const char* name) {
        wchar_t text[64] = {};
        const int32_t ok = api->format(&timer, seconds, variable, text, 64);
        verify(ok == 1 && MissionSame(text, expected), name);
    };

    wchar_t out[64];
    for (int i = 0; i < 64; ++i) out[i] = L'#';
    PH_MissionTimer plain{0, 0, 0};
    verify(api->format(nullptr, 0, 0, out, 64) == 0 && out[0] == L'#',
           "format null state");
    verify(api->format(&plain, 0, 0, nullptr, 64) == 0, "format null out");
    verify(api->format(&plain, 0, 0, out, 0) == 0 && out[0] == L'#',
           "format zero capacity");
    verify(api->format(&plain, 65, 0, out, 5) == 0 && out[0] == L'#',
           "format insufficient buffer unchanged");
    verify(api->format(&plain, 65, 0, out, 6) == 1 &&
           MissionSame(out, L"01:05"), "format exact capacity");
    PH_MissionTimer invalid{5, 0, 0};
    verify(api->format(&invalid, 65, 0, out, 64) == 0, "format invalid mode");
    invalid = PH_MissionTimer{0, 0, 2};
    verify(api->format(&invalid, 65, 0, out, 64) == 0, "format invalid reverse");

    fmtOk({0, 0, 0}, 65, 0, L"01:05", "mode0 mm:ss");
    fmtOk({0, 0, 0}, 3661, 0, L"01:01", "mode0 modulo 60 minutes");
    fmtOk({0, 0, 0}, -65, 0, L"-01:05", "mode0 negative seconds");
    fmtOk({0, 100, 1}, 35, 0, L"01:05", "mode0 reverse base-seconds");
    fmtOk({0, 30, 1}, 40, 0, L"-00:10", "mode0 negative reversed");
    fmtOk({0, INT32_MIN, 1}, INT32_MAX, 0, L"-28:15", "mode0 int64 edge");

    fmtOk({1, 100, 0}, 25, 0, L"75.00%", "mode1 forward percentage");
    fmtOk({1, 100, 1}, 25, 0, L"25.00%", "mode1 reverse percentage");
    fmtOk({1, 0, 0}, 10, 0, L"100.00%", "mode1 zero base");
    fmtOk({1, -25, 1}, -10, 0, L"100.00%", "mode1 nonpositive base");
    fmtOk({1, 6, 1}, 1, 0, L"16.67%", "mode1 rounds up");
    fmtOk({1, 32, 1}, 1, 0, L"3.13%", "mode1 half rounds away");
    fmtOk({1, 100, 0}, 150, 0, L"-50.00%", "mode1 no clamp negative");
    fmtOk({1, 100, 1}, 150, 0, L"150.00%", "mode1 no clamp above 100");
    fmtOk({1, 20000, 0}, 20001, 0, L"-0.01%", "mode1 negative half");
    fmtOk({1, 1, 0}, INT32_MIN, 0, L"214748364900.00%", "mode1 int64 scale");

    fmtOk({2, 100, 0}, -12, 999, L"-12", "mode2 signed seconds");
    fmtOk({2, 100, 1}, 130, 0, L"-30", "mode2 reverse negative");
    fmtOk({2, 100, 1}, 40, 0, L"60", "mode2 reverse positive");
    fmtOk({2, INT32_MIN, 1}, INT32_MAX, 0, L"-4294967295", "mode2 int64 edge");

    fmtOk({3, 100, 1}, 50, -7, L"-7", "mode3 variable ignores reverse");
    fmtOk({4, -100, 1}, 50, 42, L"42", "mode4 variable ignores reverse");
    fmtOk({3, 0, 0}, 0, INT32_MIN, L"-2147483648", "mode34 int32 edge");

    auto mark = [&]() {
        for (int i = 0; i < 64; ++i) out[i] = L'#';
    };
    mark();
    verify(api->label(L"Alpha", L"Beta", out, 64) == 1 &&
           MissionSame(out, L"Alpha - Beta"), "label title and suffix");
    mark();
    verify(api->label(L"", L"Beta", out, 64) == 1 &&
           MissionSame(out, L"Beta"), "label empty title");
    mark();
    verify(api->label(L"Alpha", L"", out, 64) == 0 && out[0] == L'#',
           "label empty suffix rejected");
    mark();
    verify(api->label(L"Alpha", nullptr, out, 64) == 0 && out[0] == L'#',
           "label null suffix");
    mark();
    verify(api->label(nullptr, L"Beta", out, 64) == 0 && out[0] == L'#',
           "label null title");
    mark();
    verify(api->label(L"Alpha", L"Beta", nullptr, 64) == 0, "label null out");
    mark();
    verify(api->label(L"Alpha", L"Beta", out, 0) == 0 && out[0] == L'#',
           "label zero capacity");
    mark();
    verify(api->label(L"Alpha", L"Beta", out, 8) == 1 &&
           MissionSame(out, L"Alpha -"), "label truncation at separator");
    mark();
    verify(api->label(L"Alpha", L"Beta", out, 12) == 1 &&
           MissionSame(out, L"Alpha - Bet"), "label suffix truncation");
    mark();
    verify(api->label(L"Alpha", L"Beta", out, 1) == 1 && out[0] == L'\0',
           "label capacity one terminator");

    const wchar_t pair[] = {static_cast<wchar_t>(0xD83D),
                            static_cast<wchar_t>(0xDE00), L'\0'};
    mark();
    verify(api->label(L"", pair, out, 2) == 1 && out[0] == L'\0',
           "label drops trailing high surrogate");
    mark();
    verify(api->label(L"", pair, out, 3) == 1 && out[0] == pair[0] &&
           out[1] == pair[1] && out[2] == L'\0',
           "label keeps complete surrogate pair");
    mark();
    verify(api->label(L"A", pair, out, 6) == 1 && MissionSame(out, L"A - "),
           "label title drops trailing high surrogate");
}
