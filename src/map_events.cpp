// SPDX-License-Identifier: GPL-3.0-or-later
#include "map_events_api.h"

#include <cstdint>

namespace {
bool ParseListIndex(const char* text, int32_t& index)
{
    if (!text || !*text) return false;
    int64_t value = 0;
    for (const char* p = text; *p; ++p)
    {
        if (*p < '0' || *p > '9') return false;
        const int64_t digit = *p - '0';
        if (value > (INT32_MAX - digit) / 10) return false;
        value = value * 10 + digit;
    }
    index = static_cast<int32_t>(value);
    return true;
}

bool MatchesHouse(const PH_MapEventOps* ops, int32_t house)
{
    // -1 is a wildcard; values <= -2 query the trigger owner as -2.
    if (house == -1) return true;
    if (!ops->matches_house) return false;
    const int32_t query = house <= -2 ? -2 : house;
    return ops->matches_house(ops->context, query) == 1;
}

int32_t __cdecl Evaluate(const PH_MapEventOps* ops, int32_t id, int32_t house,
                         const char* text)
{
    // text is borrowed from the host and valid only during this call.
    if (!ops) return 0;
    switch (id) {
    case 601:
    case 602: {
        // Only a valid absence satisfies 602.
        if (!ops->owns || !text || !*text) return 0;
        const int32_t owned = ops->owns(ops->context, house, text);
        return (id == 601 ? owned == 1 : owned == 0) ? 1 : 0;
    }
    case 606:
        // The host dispatches only on a real activation. FA2 stores the
        // requested effect name as the string operand. No house filter.
        return ops->matches_type && text && *text && ops->matches_type(ops->context,text)==1;
    case 604: {
        if (!ops->matches_type || !text || !*text) return 0;
        if (!MatchesHouse(ops, house)) return 0;
        return ops->matches_type(ops->context, text) == 1 ? 1 : 0;
    }
    case 605: {
        // Strict unsigned decimal list index in [0, INT32_MAX].
        if (!ops->matches_list) return 0;
        int32_t index = 0;
        if (!ParseListIndex(text, index)) return 0;
        if (!MatchesHouse(ops, house)) return 0;
        return ops->matches_list(ops->context, index) == 1 ? 1 : 0;
    }
    default:
        return 0;
    }
}
}

extern "C" const PhobosMapEventsV1* PhobosMapEventsAPI()
{
    static const PhobosMapEventsV1 table{sizeof(PhobosMapEventsV1), 1, Evaluate};
    return &table;
}
