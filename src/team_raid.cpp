// SPDX-License-Identifier: GPL-3.0-or-later
#include "team_raid_api.h"
#include "yrpp_timer.hpp"
namespace {
int32_t __cdecl Review(int32_t capture,uint32_t elapsed,uint32_t next,PH_RaidPlanV1* out)
{
    if (!out) return PH_RAID_DONE;
    switch (YRpp::ReviewAt(elapsed,next,1200u)) {
    case YRpp::ReviewState::Finished: return PH_RAID_DONE;
    case YRpp::ReviewState::Waiting: return PH_RAID_SLEEP;
    case YRpp::ReviewState::Due: break;
    }
    *out={capture ? 12 : 5,capture ? 0 : 48,elapsed+20u};
    return PH_RAID_REVIEW;
}
int32_t __cdecl Rank(int32_t base,int32_t unit)
{
    if (base<0 || base>32*32 || unit<0) return -1;
    return base + unit/8;
}
}
extern "C" const PhobosTeamRaidV1* PhobosTeamRaidAPI()
{
    static constexpr PhobosTeamRaidV1 api{sizeof(PhobosTeamRaidV1),1,Review,Rank};
    return &api;
}
