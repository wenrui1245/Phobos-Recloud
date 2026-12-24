// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 e{sizeof(e)};e.owner={1,2,19};e.actor={19,44,8,YR_TECHNO_UNIT};
    e.target={19,45,9,YR_TECHNO_UNIT};e.type_index=93;e.stage=YR_B_JET_PROFILE;
    YR_BJetV1 j{sizeof(j),9,12,200,3,0,1.,2.,3.,4.};
    e.data.jet={"POWER",&j};
    YR_BReplyV1 a{sizeof(a)};
    Verify(carrierHitHooks[1](module.user,&e,&a)==YR_B_SET && a.jet->speed==24 && a.jet->turn==9 &&
        a.jet->no_wobbles==1 && a.jet->crash==2. && j.speed==12,"merge locomotor profile without mutating defaults");
    j.struct_size--;
    Verify(carrierHitHooks[1](module.user,&e,&a)==YR_B_PASS,"short jet");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,19,"PROTECTED");
    auto oldSeats=actions.read_seats;
    auto oldActor=ops.actor;auto oldFacts=ops.target_facts;
    ops.actor=[](const YR_TechnoRefV1*,int,YR_BActorV1* a)->int32_t {
        if (a->struct_size<sizeof(YR_BActorStateV1)) return 0;
        auto& cur=*reinterpret_cast<YR_BActorStateV1*>(a);
        cur.active=1;cur.maximum=10;a->strength=5;a->owner={3,4,19};return 1;
    };
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1* r)->int32_t {
        if (r->struct_size<sizeof(YR_BTargetDetailsV1)) return 0;
        r->owner={3,4,19};reinterpret_cast<YR_BTargetDetailsV1*>(r)->verses_nonzero=1;return 1;
    };
    actions.read_seats=[](const YR_TechnoRefV1*,YR_SeatInfoV1* v,uint32_t cap,uint32_t* n)->int32_t {
        if (cap!=2) return 0;
        *n=2;v[0].member={19,21,12,YR_TECHNO_INFANTRY};v[0].type_index=19;
        v[1].member={19,22,13,YR_TECHNO_INFANTRY};v[1].type_index=20;return 1;
    };
    e.stage=YR_B_SEAT_HIT;e.kind=YR_B_BEFORE_HIT;e.instance=2;e.data.trigger_plan={};
    auto& p=e.data.trigger_plan;p.victim_owner={3,4,19};p.warhead=92;p.damage=-5;
    auto run=[&]{a={sizeof(a)};return carrierHitHooks[0](module.user,&e,&a);};
    Verify(run()==YR_B_STOP && a.value==YR_B_REQUEST_SEAT && !a.count && !a.selection &&
        a.vx==1. && a.vy==.25 && a.dx==1,"request fatal for all passengers");
    double roll[2]{1.,-1.};e.current=YR_B_SEAT_READY;p.count=2;p.samples=roll;
    Verify(run()==YR_B_SET && a.value==YR_B_SEAT_FATAL && !a.dx && a.count==2 &&
        !a.selection[0].registration && a.selection[1].registration==22,"protected gunner, fatal at boundary");
    roll[0]=0.;
    Verify(run()==YR_B_SET && a.value==YR_B_SEAT_DAMAGE && a.dx==-2,"signed ceiling");
    e.instance=3;
    Verify(run()==YR_B_PASS,"spliced manifest");
    e.instance=2;p.warhead=93;e.current=0;p.count=0;p.samples=nullptr;
    Verify(run()==YR_B_STOP && a.vx==.5 && !a.dx && !a.vy,"conditional pass then native seat");
    e.current=YR_B_SEAT_READY;p.count=2;p.samples=roll;
    Verify(run()==YR_B_PASS,"single seat requires index");
    roll[1]=0;
    Verify(run()==YR_B_SET && !a.selection[0].registration && !a.selection[1].registration && a.dy==1,"immune seat does not reroll");
    roll[1]=1;
    Verify(run()==YR_B_SET && !a.selection[0].registration && a.selection[1].registration==22 && a.dy==2,"selected rear seat");
    roll[1]=.5;
    Verify(run()==YR_B_PASS,"fractional index");
    roll[1]=2;
    Verify(run()==YR_B_PASS,"seat beyond manifest");
    ops.actor=oldActor;ops.target_facts=oldFacts;actions.read_seats=oldSeats;
}
