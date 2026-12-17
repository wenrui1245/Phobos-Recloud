// SPDX-License-Identifier: GPL-3.0-or-later
#include "banner_api.h"

#include <cwchar>
#include <algorithm>

static void CheckBanner(const PhobosBannerV1* api, void (*verify)(bool, const char*)) {
    if (verify == nullptr) return;
    verify(api != nullptr, "api");
    if (api == nullptr) return;
    verify(api->struct_size == (uint32_t)sizeof(PhobosBannerV1), "struct_size");
    verify(api->semantics == 1u, "semantics");
    verify(api->format_kind != nullptr, "format_kind present");
    verify(api->compose != nullptr, "compose present");
    verify(api->anchor != nullptr, "anchor present");
    verify(api->tick != nullptr, "tick present");
    if (api->format_kind == nullptr || api->compose == nullptr ||
        api->anchor == nullptr || api->tick == nullptr) return;

    verify(api->format_kind(nullptr) == -1, "format null");
    verify(api->format_kind("") == -1, "format empty");
    verify(api->format_kind(" \t\r\n") == -1, "format whitespace");
    verify(api->format_kind("none") == 0, "format none");
    verify(api->format_kind("  NoNe\t") == 0, "format none trim case");
    verify(api->format_kind("variable") == 1, "format variable");
    verify(api->format_kind(" VaRiAbLe ") == 1, "format variable trim case");
    verify(api->format_kind("prefix") == 2, "format prefix");
    verify(api->format_kind("PREFIXED") == 2, "format prefixed");
    verify(api->format_kind("suffix") == 3, "format suffix");
    verify(api->format_kind(" Suffixed ") == 3, "format suffixed");
    verify(api->format_kind("prefix suffix") == -1, "format internal space");
    verify(api->format_kind("prefixx") == -1, "format unknown");

    wchar_t out[32];
    std::fill_n(out, 32, L'#');
    verify(api->compose(0, L"Plain", 0, 123, out, 32) == 1 &&
           !std::wcscmp(out, L"Plain"), "compose plain");
    verify(api->compose(0, nullptr, 1, 123, out, 32) == 1 &&
           out[0] == L'\0', "compose null text");
    verify(api->compose(1, L"ignored", 1, -42, out, 32) == 1 &&
           !std::wcscmp(out, L"-42"), "compose variable");
    verify(api->compose(1, nullptr, 1, 0, out, 32) == 1 &&
           !std::wcscmp(out, L"0"), "compose zero");
    verify(api->compose(1, L"x", 1, INT32_MIN, out, 32) == 1 &&
           !std::wcscmp(out, L"-2147483648"), "compose int32 min");
    verify(api->compose(1, L"x", 1, INT32_MAX, out, 32) == 1 &&
           !std::wcscmp(out, L"2147483647"), "compose int32 max");
    verify(api->compose(2, L"%s", 1, 12, out, 32) == 1 &&
           !std::wcscmp(out, L"12%s"), "compose prefix");
    verify(api->compose(3, L"v=", 1, -7, out, 32) == 1 &&
           !std::wcscmp(out, L"v=-7"), "compose suffix");
    verify(api->compose(2, nullptr, 1, 5, out, 32) == 1 &&
           !std::wcscmp(out, L"5"), "compose prefix null");
    verify(api->compose(3, nullptr, 1, 5, out, 32) == 1 &&
           !std::wcscmp(out, L"5"), "compose suffix null");

    std::fill_n(out, 32, L'#');
    verify(api->compose(1, nullptr, 1, INT32_MIN, out, 11) == 0 &&
           out[0] == L'#', "compose short min");
    verify(api->compose(1, nullptr, 1, INT32_MIN, out, 12) == 1 &&
           !std::wcscmp(out, L"-2147483648"), "compose exact min");
    std::fill_n(out, 32, L'#');
    verify(api->compose(2, L"ab", 1, 5, out, 3) == 0 &&
           out[0] == L'#', "compose short");
    verify(api->compose(2, L"ab", 1, 5, out, 4) == 1 &&
           !std::wcscmp(out, L"5ab"), "compose exact capacity");
    std::fill_n(out, 32, L'#');
    verify(api->compose(0, nullptr, 0, 0, out, 0) == 0 &&
           out[0] == L'#', "compose zero capacity");
    verify(api->compose(0, nullptr, 0, 0, out, 1) == 1 &&
           out[0] == L'\0', "compose empty exact");
    std::fill_n(out, 32, L'#');
    verify(api->compose(1, L"a", 0, 7, out, 32) == 0 &&
           out[0] == L'#', "compose missing variable");
    verify(api->compose(2, L"a", 0, 7, out, 32) == 0 &&
           out[0] == L'#', "compose prefix missing variable");
    verify(api->compose(-1, L"a", 1, 7, out, 32) == 0 &&
           out[0] == L'#', "compose invalid kind low");
    verify(api->compose(4, L"a", 1, 7, out, 32) == 0 &&
           out[0] == L'#', "compose invalid kind high");
    verify(api->compose(0, L"a", 0, 7, nullptr, 32) == 0, "compose null out");
    verify(api->compose(1, L"a", 0, 7, nullptr, 0) == 0, "compose null out zero");

    verify(api->anchor(50, 800, 100, 0, 0) == 400, "anchor left");
    verify(api->anchor(50, 800, 100, 1, 0) == 350, "anchor center");
    verify(api->anchor(50, 800, 100, 2, 0) == 300, "anchor right");
    verify(api->anchor(10, 100, 11, 1, 0) == 5, "anchor half truncation");
    verify(api->anchor(0, 100, 10, 1, 0) == -5, "anchor offscreen negative");
    verify(api->anchor(150, 1000, 100, 0, 0) == 1500, "anchor offscreen right");
    verify(api->anchor(-1, 101, 0, 0, 0) == -1, "anchor negative division");
    verify(api->anchor(-50, 1000, 100, 0, 1) == 0, "anchor clamp low");
    verify(api->anchor(150, 1000, 100, 0, 1) == 900, "anchor clamp high");
    verify(api->anchor(50, 100, 200, 0, 1) == 0, "anchor clamp extent larger");
    verify(api->anchor(100, 800, 100, 0, 1) == 700, "anchor clamp right edge");
    verify(api->anchor(0, 800, 100, 0, 2) == 0, "anchor clamp nonzero");
    verify(api->anchor(50, 0, 100, 0, 0) == 0, "anchor zero viewport");
    verify(api->anchor(50, -10, 100, 0, 0) == 0, "anchor negative viewport");
    verify(api->anchor(50, 100, -1, 0, 0) == 0, "anchor negative extent");
    verify(api->anchor(50, 100, 10, -1, 0) == 0, "anchor invalid alignment low");
    verify(api->anchor(50, 100, 10, 3, 0) == 0, "anchor invalid alignment high");
    verify(api->anchor(INT32_MAX, INT32_MAX, 0, 0, 0) == INT32_MAX, "anchor saturate high");
    verify(api->anchor(INT32_MIN, INT32_MAX, 0, 0, 0) == INT32_MIN, "anchor saturate low");
    verify(api->anchor(INT32_MAX, INT32_MAX, 0, 0, 1) == INT32_MAX, "anchor clamp max");

    PH_BannerClockV1 c = {3, 2, 0};
    verify(api->tick(&c, 3, 2, 0, 4) == 0 && c.duration == 2 && c.frame == 1, "tick run 0");
    verify(api->tick(&c, 3, 2, 0, 4) == 1 && c.duration == 1 && c.frame == 2, "tick run 1");
    verify(api->tick(&c, 3, 2, 0, 4) == 2 && c.duration == 0 && c.frame == 3, "tick run 2");
    verify(api->tick(&c, 3, 2, 0, 4) == -1 && c.delay == 1 && c.frame == 3, "tick delay 1");
    verify(api->tick(&c, 3, 2, 0, 4) == -1 && c.delay == 0 && c.frame == 3, "tick delay end");
    verify(api->tick(&c, 3, 2, 0, 4) == 3 && c.duration == 3 &&
           c.delay == 2 && c.frame == 0, "tick reset show");

    PH_BannerClockV1 r = {0, 0, 3};
    verify(api->tick(&r, 2, 0, 1, 5) == 0 && r.duration == 2 &&
           r.frame == 1, "tick reset refresh");
    PH_BannerClockV1 nr = {0, 0, 3};
    verify(api->tick(&nr, 1, 0, 0, 5) == 3 && nr.duration == 1 &&
           nr.frame == 4, "tick reset preserve");

    PH_BannerClockV1 bad = {1, 0, 9};
    verify(api->tick(&bad, 1, 0, 0, 4) == 0 && bad.duration == 0 &&
           bad.frame == 1, "tick invalid frame high");
    PH_BannerClockV1 neg = {1, 0, -2};
    verify(api->tick(&neg, 1, 0, 0, 4) == 0 && neg.frame == 1,
           "tick invalid frame low");
    PH_BannerClockV1 one = {1, 0, 0};
    verify(api->tick(&one, 1, 0, 0, 1) == 0 && one.duration == 0 &&
           one.frame == 0, "tick frames one");

    PH_BannerClockV1 zero = {1, 0, 7};
    verify(api->tick(&zero, 1, 0, 0, 0) == 0 && zero.duration == 0 &&
           zero.frame == 7, "tick non-shp frame");
    PH_BannerClockV1 zr = {0, 0, 7};
    verify(api->tick(&zr, 1, 0, 1, 0) == 0 && zr.duration == 1 &&
           zr.frame == 0, "tick non-shp refresh");

    PH_BannerClockV1 inf = {-1, 5, 0};
    verify(api->tick(&inf, 4, 2, 0, 3) == 0 && inf.duration == -1 &&
           inf.delay == 5 && inf.frame == 1, "tick negative duration show");
    verify(api->tick(&inf, 4, 2, 0, 3) == 1 && inf.frame == 2,
           "tick negative duration next");
    verify(api->tick(&inf, 4, 2, 0, 3) == 2 && inf.frame == 0,
           "tick negative duration wrap");

    PH_BannerClockV1 nd = {0, -1, 0};
    verify(api->tick(&nd, 4, 2, 0, 3) == -1 && nd.delay == -1 &&
           nd.frame == 0, "tick negative delay hidden");
    PH_BannerClockV1 negf = {1, 0, 0};
    verify(api->tick(nullptr, 1, 0, 0, 4) == -1, "tick null state");
    verify(api->tick(&negf, 1, 0, 0, -1) == -1 && negf.duration == 1 &&
           negf.frame == 0, "tick negative frames");

    PH_BannerClockV1 limit = {INT32_MAX, 0, INT32_MAX - 1};
    verify(api->tick(&limit, INT32_MAX, 0, 0, INT32_MAX) == INT32_MAX - 1 &&
           limit.duration == INT32_MAX - 1 && limit.frame == 0, "tick int32 limits");
}
