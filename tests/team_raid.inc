// SPDX-License-Identifier: GPL-3.0-or-later
#include "team_raid_api.h"
template<class Check>
static void CheckRaidService(const PhobosTeamRaidV1* api,Check check)
{
    check(api && api->struct_size==sizeof(*api) && api->semantics==1 && api->review && api->rank,"raid service");
    if (!api) return;
    PH_RaidPlanV1 p{};
    check(api->review(0,0,0,&p)==PH_RAID_REVIEW && p.radius==5 && p.budget==48 && p.next_review==20,
        "raid first approach");
    check(api->review(0,19,20,&p)==PH_RAID_SLEEP && api->review(0,20,20,&p)==PH_RAID_REVIEW &&
        p.next_review==40,"raid bounded review");
    check(api->review(1,1199,1180,&p)==PH_RAID_REVIEW && p.radius==12 && !p.budget &&
        api->review(1,1200,p.next_review,&p)==PH_RAID_DONE && api->review(0,0,0,nullptr)==PH_RAID_DONE,
        "raid capture deadline precedes review delay");
    const auto due=p.next_review;
    check(api->review(1,1201,0,&p)==PH_RAID_DONE && p.next_review==due &&
        api->review(0,0,0,&p)==PH_RAID_REVIEW && p.next_review==20 && p.budget==48 && p.radius==5,
        "20003 completion does not leak into a new 20002 approach");
    check(api->rank(1024,15)==1025 && api->rank(1025,0)<0 && api->rank(0,-1)<0 &&
        api->rank(4,56)<api->rank(10,16),"raid score uses squared distances and 32-cell limit");
}
