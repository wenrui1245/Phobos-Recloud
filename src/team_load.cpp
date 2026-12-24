// SPDX-License-Identifier: GPL-3.0-or-later
// Phobos-Mix ScriptExt::LoadIntoTransports (10103).
#include "team_load_api.h"

namespace {
int32_t __cdecl Step(const PH_LoadOpsV1* ops)
{
    if (!ops || !ops->next_carrier || !ops->next_rider || !ops->enter)
        return 0;

    // Mix 10103 iterates in team order. Host cursors already exclude
    // invalid pairs and occupied capacity. Do not rank or retain them.
    // A pending Enter may belong to another carrier, never redirect it.
    bool waiting = false;
    PH_LoadCarrierV1 carrier;
    while (ops->next_carrier(ops->context, &carrier)) {
        PH_LoadRiderV1 rider;
        while (ops->next_rider(ops->context, &rider)) {
            if (rider.entering) {
                waiting = true;
                continue;
            }
            if (rider.aircraft || !(rider.size > 0 && rider.size <= carrier.size_limit &&
                rider.size <= carrier.remaining)) continue;

            // A Carryall may need to schedule landing before In_Air clears.
            if (ops->boarding) {
                const int result = ops->boarding(ops->context);
                if (result == YR_BOARD_PENDING) return 0;
                if (result != YR_BOARD_NATIVE) continue;
            }
            if (!carrier.airborne) ops->enter(ops->context);
            return 0;
        }
    }
    return waiting ? 0 : 1;
}
}

extern "C" const PhobosTeamLoadV1* PhobosTeamLoadAPI()
{
    static constexpr PhobosTeamLoadV1 api{sizeof(PhobosTeamLoadV1), 1, Step};
    return &api;
}
