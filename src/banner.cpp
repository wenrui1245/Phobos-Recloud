// SPDX-License-Identifier: GPL-3.0-or-later
#include "banner_api.h"
#include <charconv>
#include <cwchar>

namespace {

static bool BannerAsciiSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

static bool BannerTokenEquals(const char* begin, const char* end, const char* token) {
    while (begin != end && *token != '\0') {
        char c = *begin;
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c != *token) return false;
        ++begin;
        ++token;
    }
    return begin == end && *token == '\0';
}

static int32_t __cdecl PhobosBannerFormatKind(const char* text) {
    if (text == nullptr) return -1;
    const char* begin = text;
    while (*begin != '\0' && BannerAsciiSpace(*begin)) ++begin;
    const char* end = begin;
    while (*end != '\0') ++end;
    while (end > begin && BannerAsciiSpace(end[-1])) --end;
    if (BannerTokenEquals(begin, end, "none")) return 0;
    if (BannerTokenEquals(begin, end, "variable")) return 1;
    if (BannerTokenEquals(begin, end, "prefix") ||
        BannerTokenEquals(begin, end, "prefixed")) return 2;
    if (BannerTokenEquals(begin, end, "suffix") ||
        BannerTokenEquals(begin, end, "suffixed")) return 3;
    return -1;
}

static int32_t __cdecl PhobosBannerCompose(
    int32_t kind, const wchar_t* text, int32_t has_variable, int32_t value,
    wchar_t* out, uint32_t capacity)
{
    if (!out || kind < 0 || kind > 3 || (kind && !has_variable)) return 0;
    if (!text || kind == 1) text = L"";
    const size_t length = std::wcslen(text);
    char digits[12];
    const char* end = kind ? std::to_chars(digits, digits + sizeof(digits), value).ptr : digits;
    if (length + (end - digits) >= capacity) return 0;
    if (kind == 3) {
        std::wmemcpy(out, text, length);
        out += length;
    }
    for (auto* d = digits; d != end; ++d) *out++ = *d;
    if (kind != 3) {
        std::wmemcpy(out, text, length);
        out += length;
    }
    *out = 0;
    return 1;
}

static int32_t BannerSaturate(int64_t value) {
    if (value > (int64_t)INT32_MAX) return INT32_MAX;
    if (value < (int64_t)INT32_MIN) return INT32_MIN;
    return (int32_t)value;
}

static int32_t __cdecl PhobosBannerAnchor(
    int32_t percent, int32_t viewport, int32_t extent, int32_t alignment, int32_t clamp) {
    if (viewport <= 0 || extent < 0 || alignment < 0 || alignment > 2) return 0;
    int64_t position = (int64_t)percent * (int64_t)viewport / 100;
    if (alignment == 1) position -= (int64_t)extent / 2;
    else if (alignment == 2) position -= (int64_t)extent;
    if (clamp != 0) {
        if (position < 0) return 0;
        int64_t upper = (int64_t)viewport - (int64_t)extent;
        if (upper < 0) upper = 0;
        if (position > upper) return (int32_t)upper;
        return (int32_t)position;
    }
    return BannerSaturate(position);
}

static int32_t __cdecl PhobosBannerTick(
    PH_BannerClockV1* state, int32_t duration, int32_t delay, int32_t refresh, int32_t frames) {
    if (state == nullptr || frames < 0) return -1;
    if (state->duration > 0) {
        --state->duration;
    } else if (state->duration == 0) {
        if (state->delay != 0) {
            if (state->delay > 0) --state->delay;
            return -1;
        }
        state->duration = duration;
        state->delay = delay;
        if (refresh != 0) state->frame = 0;
    }
    if (frames == 0) return 0;
    if (state->frame < 0 || state->frame >= frames) state->frame = 0;
    const int32_t current = state->frame;
    state->frame = (current + 1 >= frames) ? 0 : current + 1;
    return current;
}

static const PhobosBannerV1 kBannerTable = {
    (uint32_t)sizeof(PhobosBannerV1),
    1u,
    PhobosBannerFormatKind,
    PhobosBannerCompose,
    PhobosBannerAnchor,
    PhobosBannerTick
};

} // namespace

extern "C" const PhobosBannerV1* __cdecl PhobosBannerAPI(void) {
    return &kBannerTable;
}
