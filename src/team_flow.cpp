// SPDX-License-Identifier: GPL-3.0-or-later
#include "team_flow_api.h"
#include <cmath>

namespace {
int32_t __cdecl Decide(const PH_FlowInputV1* request, PH_FlowActionV1* out)
{
    if (!request || !out) return PH_FLOW_PASS;
    *out = {};
    const auto& in = *request;
    const int arg = in.argument;
    switch (in.id) {
    case 14001:
        out->delta = arg > 0 ? double(arg) : std::abs(in.success_delta);
        return PH_FLOW_WEIGHT;
    case 14002:
        out->delta = arg > 0 ? -double(arg) : in.failure_delta;
        return PH_FLOW_WEIGHT;
    case 14003:
        return PH_FLOW_CLEAR_SUCCESS;
    case 16000:
    case 16001:
        if (arg > 0) {
            const int ticks = arg > INT32_MAX/15 ? INT32_MAX : 15*arg;
            out->parameter = in.id == 16000 ? ticks : -ticks;
        }
        return PH_FLOW_TIMER;
    case 16002:
        return PH_FLOW_TIMER;
    case 16003:
        // Mix consumes a draw even for 0% and 100%.
        if (in.draw && in.draw(in.context,1,100) <= arg) return PH_FLOW_SKIP;
        break;
    case 16004:
        if (in.choices > 0 && in.draw) {
            out->parameter = in.draw(in.context,0,in.choices-1);
            return PH_FLOW_CALL;
        }
        break;
    case 16005:
        return PH_FLOW_RETURN;
    }
    return PH_FLOW_PASS;
}
}

extern "C" const PhobosTeamFlowV1* PhobosTeamFlowAPI()
{
    static constexpr PhobosTeamFlowV1 api{sizeof(PhobosTeamFlowV1),1,Decide};
    return &api;
}
