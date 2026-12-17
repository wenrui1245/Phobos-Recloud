// SPDX-License-Identifier: GPL-3.0-or-later
#include "mission_api.h"
#include <cwchar>

namespace {
constexpr size_t kFormatCapacity = 48;

bool ValidState(const PH_MissionTimer* state)
{
    return state && state->mode >= 0 && state->mode <= 4 &&
           state->reverse >= 0 && state->reverse <= 1;
}

bool IsHighSurrogate(wchar_t value)
{
    const uint32_t code_unit = static_cast<uint32_t>(value);
    return code_unit >= 0xD800u && code_unit <= 0xDBFFu;
}

int32_t __cdecl Configure(PH_MissionTimer* state, int32_t mode, int32_t base,
                          int32_t reverse)
{
    if (!state) return 0;
    state->base = base;
    if (mode >= 0 && mode <= 4) state->mode = mode;
    if (reverse >= 0 && reverse <= 1) state->reverse = reverse;
    return 1;
}

int32_t __cdecl Format(const PH_MissionTimer* state, int32_t seconds,
                       int32_t variable, wchar_t* out, uint32_t capacity)
{
    if (!ValidState(state) || !out || capacity == 0) return 0;

    wchar_t buffer[kFormatCapacity];
    // The difference of two signed 32-bit values and its scaled percentage
    // both fit in int64_t. Format into local storage before touching caller data.
    const int64_t elapsed = int64_t(state->base) - seconds;
    const int64_t time = state->reverse ? elapsed : seconds;
    int length;
    switch (state->mode) {
    case 0: {
        const auto n = time < 0 ? -time : time;
        length = swprintf_s(buffer,L"%ls%02d:%02d",time < 0 ? L"-" : L"",int(n/60%60),int(n%60));
        break;
    }
    case 1: {
        const int64_t numerator = state->reverse ? seconds : elapsed;
        const int64_t magnitude = numerator < 0 ? -numerator : numerator;
        const auto base = state->base;
        const int64_t scaled = base > 0 ? (magnitude*10000 + base/2)/base : 10000;
        const bool negative = base > 0 && numerator < 0 && scaled;
        length = swprintf_s(buffer,L"%ls%lld.%02d%%",negative ? L"-" : L"",scaled/100,int(scaled%100));
        break;
    }
    default:
        length = swprintf_s(buffer,L"%lld",state->mode == 2 ? time : int64_t(variable));
        break;
    }
    if (length < 0 || uint32_t(length) >= capacity) return 0;
    std::wmemcpy(out,buffer,size_t(length)+1);
    return 1;
}

int32_t __cdecl Label(const wchar_t* title, const wchar_t* suffix, wchar_t* out,
                      uint32_t capacity)
{
    if (!title || !suffix || !out || capacity == 0 || suffix[0] == L'\0') return 0;

    const size_t limit = static_cast<size_t>(capacity - 1u);
    size_t length = 0;
    const auto append = [&](const wchar_t* src) {
        while (length < limit && *src) out[length++] = *src++;
    };
    if (*title) {
        append(title);
        append(L" - ");
    }
    append(suffix);
    while (length > 0 && IsHighSurrogate(out[length - 1])) --length;
    out[length] = L'\0';
    return 1;
}
}

extern "C" const PhobosMissionV1* PhobosMissionAPI()
{
    static const PhobosMissionV1 table{
        sizeof(PhobosMissionV1), 1, Configure, Format, Label};
    return &table;
}
