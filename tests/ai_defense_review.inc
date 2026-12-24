// SPDX-License-Identifier: GPL-3.0-or-later
{
    using Review=PhobosAI::DefenseReview;
    using Result=Review::Result;
    static int nodes=60,ready=17,marker=-1,reads=0,queries=0,balance=300;
    static bool placed=false,busy=false,legal=true,stale=false;
    YR_BOperationsV1 ops{sizeof(ops)};
    ops.production=[](uint64_t token,const YR_BProductionV1* q,YR_BProductionStateV1* s)->int32_t {
        Check(!token && q->action==YR_B_AI_PREPARED && q->kind==YR_TECHNO_BUILDING);
        ++reads;
        s->nodes=nodes;s->current_id=q->index==marker ? -2:42;
        s->x=20;s->y=30;s->attempts=2;s->credits=balance;s->placed=placed;
        s->result=q->index==ready;
        return stale ? -1:1;
    };
    ops.factory=[](const YR_BProductionV1* q,const YR_TechnoRefV1* producer,uint32_t lane,
        int ordinal,uint32_t checks,YR_BFactoryV1* s)->int32_t {
        Check(q->action==YR_B_AI_QUERY && q->index==42 && q->x==20 && q->y==30 &&
            !producer && lane==YR_B_SHARED && ordinal==-1 && checks==(YR_B_TEST_BUILD|YR_B_TEST_SITE));
        ++queries;
        s->cost=300;s->legal=legal;s->can_build=1;s->present=busy;return 1;
    };
    Review review;
    Review::Input r{{0,8,19},0,nodes,true,true,true,true};
    Review::Candidate proposal{};
    const auto ask=[&]{return review.review(&ops,r,[](int id){return id!=42;},proposal);};
    r.generated=false;Check(ask()==Result::None);r.generated=true;
    r.freeLane=false;Check(ask()==Result::None);r.freeLane=true;
    r.poweredYard=false;Check(ask()==Result::None);r.poweredYard=true;
    r.frame=1;Check(ask()==Result::None);r.frame=0;
    ops.struct_size=offsetof(YR_BOperationsV1,factory);Check(ask()==Result::None && !reads);
    ops.struct_size=sizeof(ops);
    Check(ask()==Result::None && reads==16 && !queries);
    Check(ask()==Result::None && reads==16);
    r.owner.slot=8;Check(ask()==Result::None && reads==32);
    r.owner.slot=16;Check(ask()==Result::Deferred && reads==32);
    r.owner.slot=0;r.frame+=8;
    Check(ask()==Result::CandidateReady && reads==35 && queries==1 && proposal.ordinal==17 &&
        proposal.type==42 && proposal.owner.id==8 && proposal.attempts==2);
    r.owner.slot=8;busy=true;Check(ask()==Result::Deferred && queries==2);
    r.owner.slot=16;busy=false;Check(ask()==Result::Deferred && queries==2);
    r.owner.slot=0;r.frame+=8;marker=18;ready=19;Check(ask()==Result::None && queries==2);
    r.frame+=8;ready=0;balance=299;Check(ask()==Result::Deferred && queries==3);
    r.frame+=8;balance=300;ready=1;legal=false;Check(ask()==Result::Deferred && queries==4);
    r.frame+=8;legal=true;ready=2;placed=true;Check(ask()==Result::None && queries==4);
    r.frame+=8;placed=false;stale=true;
    Check(ask()==Result::Deferred && proposal.ordinal==-1 && !proposal.owner.generation);
    stale=false;ready=0;r.owner.generation++;r.count=nodes=1;
    Check(ask()==Result::CandidateReady && proposal.ordinal==0);
    r.frame=0;ready=-1;const int before=reads;
    Check(ask()==Result::None && reads==before+1);
    r.frame=8;nodes=2;Check(ask()==Result::Deferred);
    // The shared line query is followed by a single exact ordinal check.
    static int drift,seen;
    ops.production=[](uint64_t token,const YR_BProductionV1* q,YR_BProductionStateV1* s)->int32_t {
        Check(!token && q->kind==YR_TECHNO_BUILDING && q->action==YR_B_AI_PREPARED);
        ++seen;
        s->nodes=nodes;s->result=q->index==ready;s->current_id=42;
        s->x=20;s->y=30;s->attempts=2;s->credits=300;
        if (seen==2) {
            if (drift==1) ++s->x;
            if (drift==2) ++s->attempts;
            if (drift==3) s->placed=1;
            if (drift==4) --s->credits;
            if (drift==5) --s->struct_size;
            if (drift==6) return -1;
            if (drift==7) s->result=0;
            if (drift==8) s->current_id=-2;
        }
        return 1;
    };
    ready=0;r.count=nodes=1;
    for (drift=1;drift<=8;++drift) {
        r.frame+=8;seen=0;
        Check(ask()==Result::Deferred && seen==2 && proposal.ordinal==-1 && !proposal.owner.id);
    }
    r.frame+=8;seen=0;Check(ask()==Result::CandidateReady && proposal.ordinal==0);
    r.enabled=false;Check(ask()==Result::None && proposal.ordinal==-1 && !proposal.owner.id);
    r.enabled=true;r.count=nodes=16;ready=15;r.owner.id++;r.frame+=8;seen=0;
    const auto prior=queries;
    Check(ask()==Result::Deferred && seen==16 && queries==prior && !proposal.owner.generation);
    r.frame+=8;seen=0;
    Check(ask()==Result::CandidateReady && seen==2 && proposal.ordinal==15 && queries==prior+1);
}
