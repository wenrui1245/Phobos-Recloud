// SPDX-License-Identifier: GPL-3.0-or-later
#include "map_actions_api.h"
#include <cstring>

namespace {
int32_t __cdecl Action(const PH_MapActionOps* ops, int32_t id, int32_t p3,
                       int32_t waypoint, const char* text, int32_t campaign)
{
    if (!ops) return 0;
    switch (id) {
    case 510:
        if (ops->redeploy) ops->redeploy(ops->context, p3 != 0);
        return 1;
    case 511:
        if (ops->undeploy && p3 >= 0 && waypoint >= 0 && text && *text)
            ops->undeploy(ops->context, std::strcmp(text, "<All>") == 0 ? nullptr : text, p3, waypoint);
        return 1;
    case 512:
        return p3 >= 0 && ops->attach && ops->attach(ops->context, p3);
    case 611:
        if (ops->next && campaign && text && *text && std::strcmp(text, "0"))
            ops->next(ops->context, text);
        return 1;
    default:
        return 0;
    }
}

int32_t __cdecl CanPack(int32_t yard, int32_t redeploy, int32_t controlled)
{
    return !yard || (redeploy && !controlled);
}
}

extern "C" const PhobosMapActionsV1* PhobosMapActionsAPI()
{
    static const PhobosMapActionsV1 table{sizeof(PhobosMapActionsV1), 1, Action, CanPack};
    return &table;
}
