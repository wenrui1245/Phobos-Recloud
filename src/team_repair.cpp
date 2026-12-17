// SPDX-License-Identifier: GPL-3.0-or-later
// Phobos-Mix ScriptExt::RepairToWarpoint (10105).
#include "team_repair_api.h"

namespace {
int32_t __cdecl ShouldRepair(const PH_RepairSiteV1* site, int32_t allied)
{
    if (!site || !site->repairable || site->warping || site->selling) return 0;
    if (site->bridge_hut) return site->broken_bridge != 0;
    if (site->civilian_garrison) return site->damaged != 0;
    return allied && (site->damaged || site->restorable_rubble);
}
}

extern "C" const PhobosTeamRepairV1* PhobosTeamRepairAPI()
{
    static constexpr PhobosTeamRepairV1 api{sizeof(PhobosTeamRepairV1), 1, ShouldRepair};
    return &api;
}
