// SPDX-License-Identifier: GPL-3.0-or-later
{
    using E=PhobosAI::ExpansionReview;
    using Start=E::Start;
    using Site=E::Site;
    using Local=E::Local;
    using Step=E::Progress;
    const int32_t base[]={-1,2,INT_MAX},extra[]={-3,1,INT_MAX};
    Check(E::wanted(base,extra,0,0,0,0,true) && !E::wanted(base,extra,0,1,0,0,true));
    Check(E::wanted(base,extra,1,1,1,0,true) && !E::wanted(base,extra,1,1,1,1,true));
    Check(E::wanted(base,extra,2,INT_MAX,0,0,true) && !E::wanted(base,extra,2,INT_MAX,INT_MAX,0,true));
    Check(!E::wanted(base,extra,3,0,0,0,true) && !E::wanted(base,extra,0,0,0,0,false));
    E::Budget b;
    YR_BaseRulesDataV1 rules{};
    Check(!b.take(rules,20,17,true));
    rules.present=YR_BASE_RULES_PLANNER|YR_BASE_RULES_EXPANSION_BUDGET;
    rules.planner=1;rules.expansion_budget=2;
    Check(b.take(rules,20,17,true) && b.take(rules,20,17,true) && !b.take(rules,20,17,true));
    for (int i=2;i<256;++i) Check(b.take(rules,20,17,false));
    Check(!b.take(rules,20,17,false) && b.take(rules,20,18,true) && b.take(rules,21,18,true));
    rules.present|=YR_BASE_RULES_EXPAND;Check(!b.take(rules,21,18,true));
    E::Need n{true,true,false,true,true,true,true,false,false,false,4900,3000,400,1500};
    Check(E::prepare(n)==Start::Produce);--n.balance;Check(E::prepare(n)==Start::Wait);
    n.balance=INT_MAX;n.power=INT_MAX;Check(E::prepare(n)==Start::Wait);
    n.power=400;n.sparePending=true;Check(E::prepare(n)==Start::Wait);
    n.singleTeamDeploy=true;Check(E::prepare(n)==Start::Spare);
    n.project=true;Check(E::prepare(n)==Start::Wait);
    E::Plot plot{511,true,true,true,true,true,false,false,false};
    Check(E::review(plot)==Site::Continue);
    ++plot.cursor;Check(E::review(plot)==Site::Verified);
    --plot.cursor;plot.ore=true;Check(E::review(plot)==Site::Verified);
    plot.separateWork=false;Check(E::review(plot)==Site::Continue);
    plot.recovered=true;Check(E::review(plot)==Site::UseLocal);
    Check(E::observe(910,10,900,true,true,true,false,false,false)==Step::Wait &&
        E::observe(911,10,900,true,true,true,false,false,false)==Step::Expired &&
        E::observe(911,10,900,false,true,true,false,false,false)==Step::Ignore &&
        E::observe(911,10,900,true,false,true,false,false,false)==Step::Release &&
        E::observe(911,10,900,true,true,true,false,true,true)==Step::FollowUp);
    Check(E::next(78,77,true,true,true,true,true,true)==Local::Wait &&
        E::next(78,78,true,true,true,true,true,true)==Local::Power &&
        E::next(78,78,true,false,true,true,true,true)==Local::Refinery &&
        E::next(78,78,true,false,false,true,true,true)==Local::Defense &&
        E::next(78,78,true,false,false,true,false,true)==Local::Work);
    static int arms;arms=0;
    YR_ActionsV1 api{sizeof(api)};
    api.plan_deploy=[](uint64_t token,const YR_TechnoRefV1* ref,int owner,int type,YR_WorldCellV1 cell,
                       uint32_t duration)->int32_t {
        Check(token==92 && ref->id==57 && owner==12 && type==17 && cell.x==89 && cell.y==54 &&
            duration==900);
        ++arms;return YR_SIM_QUEUED;
    };
    E::Reservation saved{{8,203,57,YR_TECHNO_UNIT},12,17,92,{89,54,0}};
    auto live=saved;
    YR_ExpansionPlanV1 plan{sizeof(plan),900,300,1};
    const auto arm=[&](Site site=Site::Verified,bool moved=true) {
        return E::arm(&api,92,saved,live,site,moved,plan);
    };
    api.struct_size=offsetof(YR_ActionsV1,plan_deploy);Check(arm()==YR_SIM_DENIED);
    api.struct_size=sizeof(api);++live.job;Check(arm()==YR_SIM_DENIED);--live.job;
    ++live.owner;Check(arm()==YR_SIM_DENIED);--live.owner;
    ++live.unit.registration;Check(arm()==YR_SIM_DENIED);--live.unit.registration;
    ++live.where.y;Check(arm()==YR_SIM_DENIED);--live.where.y;
    Check(arm(Site::Continue)==YR_SIM_DENIED && arm(Site::Verified,false)==YR_SIM_DENIED && !arms);
    Check(arm()==YR_SIM_QUEUED && arms==1);
}
