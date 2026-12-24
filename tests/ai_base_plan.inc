// SPDX-License-Identifier: GPL-3.0-or-later
{
    using Plan=PhobosAI::BasePlan;
    using Failure=Plan::Failure;
    using Gap=PhobosAI::Spacing;
    using Site=Gap::Site;
    Plan p;
    Check(!p.veto(true,true,true,-1) && p.dockGate && p.radius==10 && p.budget==128);
    Check(p.failure(8,true,true,false,false)==Failure::KeepPaid);
    Check(p.failure(9,true,true,false,false)==Failure::DropExact);
    Check(p.failure(9,true,true,false,true)==Failure::Native);
    Check(p.failure(9,false,true,false,false)==Failure::Native);
    Check(p.failure(9,true,false,false,false)==Failure::Native);
    p.failures=0;Check(p.failure(1,true,true,false,false)==Failure::Native);
    YR_SidebarConfigV2 source{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t n)->int32_t {
        if (strcmp(section,"AI")) return 0;
        const char* v="";
        if (layer==YR_INI_RULES) {
            if (!strcmp(key,"AIAdjacentMax")) v="3";
            if (!strcmp(key,"AI.BuildingPlanner") || !strcmp(key,"AI.ReactiveDefense")) v="yes";
            if (!strcmp(key,"AI.BuildingPlanner.SearchBudget")) v="900";
            if (!strcmp(key,"AI.PlacementFallbackSearchRadius")) v="0";
            if (!strcmp(key,"AI.ReactiveDefense.PredictFrames")) v="800";
        } else if (layer==YR_INI_MAP) {
            if (!strcmp(key,"AIAdjacentMax.Campaign")) v="0";
            if (!strcmp(key,"AI.BuildingPlanner.RetryDelay")) v="-1";
        }
        return std::snprintf(buf,n,"%s",v);
    }};
    const PhobosRules::Rules ai{source,"AI"};
    p.bind(ai);
    Check(!p.veto(false,true,true,3) && p.veto(false,true,true,4));
    Check(p.veto(true,true,true,1) && !p.veto(true,true,true,0) && p.veto(true,true,true,-1));
    Check(!p.veto(true,false,true,-1) && !p.veto(true,true,false,-1));
    Check(p.budget==512 && p.radius==1 && p.retry==30);
    Check(!p.retryDue(49,20,false,false) && p.retryDue(50,20,false,false) && p.retryDue(20,20,true,false));
    Check(p.failure(9,true,true,true,false)==Failure::DeferDemand);
    Plan::Need need{};need.firstBarracks=need.shortPower=true;
    Check(p.rank(need,true)==-1);need.eligible=true;
    Check(p.rank(need,false)==-1 && p.rank(need,true)==1000);
    need.barracksFirst=true;Check(p.rank(need,true)==1100);
    need.preferred=true;Check(p.rank(need,true)==2000);
    Gap g;
    Check(!g.funds(3000,1000,true,false));
    g.bind(ai);
    Check(g.predict==600 && !g.funds(2999,1000,true,false) && g.funds(3000,1000,true,false));
    Check(g.funds(1000,1000,true,true) && !g.funds(1000,1000,false,true));
    Check(!g.release(309,10,false) && g.release(310,10,false) && !g.release(311,10,true));
    const Gap::Footprint a{1,1,2,3},b{6,8,1,1};
    Check(Gap::compare(a,b,5,false,false)==Site::Native);
    Check(Gap::compare(b,a,5.1,false,false)==Site::Reject);
    Check(Gap::compare(a,{3,1,1,2},0.01,true,false)==Site::Emergency);
    Check(Gap::compare(a,b,6,true,true)==Site::Reject && Gap::compare(a,b,0,false,false)==Site::Native);
}
