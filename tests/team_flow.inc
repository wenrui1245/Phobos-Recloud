// SPDX-License-Identifier: GPL-3.0-or-later
#include "team_flow_api.h"
#include "team_repair_api.h"
#include "team_chrono_api.h"

static void CheckFlowServices(const PhobosTeamFlowV1* flow, const PhobosTeamRepairV1* repair,
    const PhobosTeamChronoV1* chrono, void (*check)(bool,const char*))
{
    check(flow && flow->struct_size == sizeof(*flow) && flow->semantics == 1 && flow->decide &&
        repair && repair->struct_size == sizeof(*repair) && repair->semantics == 1 && repair->should_repair &&
        chrono && chrono->struct_size == sizeof(*chrono) && chrono->semantics == 1 && chrono->plan,
        "team flow, repair and chrono services");
    PH_ChronoRequestV1 request{0,21,100,.8f,5,-1,128,128,2688,128};
    int32_t x{}, y{};
    check(chrono->plan(&request,&x,&y)==PH_CHRONO_SKIP,"10104 low charge");
    request.remaining = 20;
    check(chrono->plan(&request,&x,&y)==PH_CHRONO_WAIT,"10104 charge threshold");
    request.ready = 1;
    check(chrono->plan(&request,&x,&y)==PH_CHRONO_LAUNCH && x==6 && !y,"10104 target offset");
    request = {1,0,100,.8f,5,0,1024,1280,256,256};
    check(chrono->plan(&request,&x,&y)==PH_CHRONO_LAUNCH && x==4 && y==5,"10104 planar diagonal");
    request.home_x = request.enemy_x;
    request.home_y = request.enemy_y;
    check(chrono->plan(&request,&x,&y)==PH_CHRONO_SKIP && x==4 && y==5,"10104 no direction preserves output");
    request.safe_distance = 0;
    check(chrono->plan(&request,&x,&y)==PH_CHRONO_LAUNCH && x==1 && y==1,"10104 zero distance at target");
    PH_RepairSiteV1 site{1,0,0,0,0,1,0,0};
    check(repair->should_repair(&site,1) && !repair->should_repair(&site,0),"10105 ally check");
    site.bridge_hut = 1;
    check(!repair->should_repair(&site,1),"10105 intact bridge");
    site.broken_bridge = 1;
    check(repair->should_repair(&site,0),"10105 broken bridge");
    int draws = 0;
    PH_FlowInputV1 in{14001,0,0,-2.5,-3.5,&draws,[](void* data,int32_t,int32_t high) {
        ++*static_cast<int*>(data);
        return high;
    }};
    PH_FlowActionV1 out{};
    check(flow->decide(&in,&out)==PH_FLOW_WEIGHT && out.delta==2.5,"14001 success fallback");
    in.id = 14002;
    check(flow->decide(&in,&out)==PH_FLOW_WEIGHT && out.delta==-3.5,"14002 failure fallback");
    in.id = 16003;
    check(flow->decide(&in,&out)==PH_FLOW_PASS && draws==1,"16003 zero percent consumes one draw");
    in.argument = 101;
    check(flow->decide(&in,&out)==PH_FLOW_SKIP && draws==2,"16003 upper bound");
    in.id = 16004;
    check(flow->decide(&in,&out)==PH_FLOW_PASS && draws==2,"16004 empty choice preserves random stream");
    in.choices = 5;
    check(flow->decide(&in,&out)==PH_FLOW_CALL && out.parameter==4 && draws==3,"16004 last choice reachable");
}
