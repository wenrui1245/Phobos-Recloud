// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto previousFlags=ownerFlags;ownerFlags=0;
    auto prevAsset=ops.asset;auto prevActor=ops.actor;auto prevFacts=ops.target_facts;auto prevSurface=ops.surface;
    static bool noBullet,wet,friendHit,captured;
    noBullet=friendHit=captured=false;wet=true;
    ops.asset=[](uint64_t gen,int kind,const char* name,int id)->int32_t {
        if (gen!=19) return -1;
        if (!name) return kind==YR_TYPE_WARHEAD ? id-90 : -1;
        if (kind==YR_TYPE_BULLET && !strcmp(name,"<none>")) return noBullet ? -1 : 7;
        return !strcmp(name,"SWAP") ? 2 : !strcmp(name,"Blast") ? 1 : -1;
    };
    ops.actor=[](const YR_TechnoRefV1* t,int,YR_BActorV1* a)->int32_t {
        if (a->struct_size<sizeof(YR_BActorStateV1)) return 0;
        auto& v=*reinterpret_cast<YR_BActorStateV1*>(a);
        v.active=1;v.rank=1;v.maximum=90;a->strength=40;
        a->owner=t->id==10 ? YR_BHouseV1{1,captured ? 11 : 2,19} : YR_BHouseV1{3,4,19};
        a->position={500,700,12};return 1;
    };
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1* f)->int32_t {
        if (f->struct_size<sizeof(YR_BTargetDetailsV1)) return 0;
        f->owner={3,4,19};f->allied=friendHit;
        reinterpret_cast<YR_BTargetDetailsV1*>(f)->verses_nonzero=1;return 1;
    };
    ops.surface=[](uint64_t gen,YR_BPointV1,YR_BSurfaceV1* f)->int32_t {f->water=wet;return gen==19;};
    YR_BEventV1 e{sizeof(e)};e.stage=YR_B_TRIGGER_PLAN;e.kind=YR_B_BEFORE_HIT;e.owner={1,2,19};
    e.actor={19,34,10,YR_TECHNO_UNIT};e.target={19,35,11,YR_TECHNO_UNIT};
    auto& t=e.data.trigger_plan;t.warhead=96;t.victim_owner={3,4,19};
    YR_BReplyV1 r{};
    auto ask=[&]{r={sizeof(r)};return hitOrdersHooks[0](module.user,&e,&r);};
    Verify(ask()==YR_B_STOP && r.value==YR_B_REQUEST_ROLLS && r.count==1 && !r.actions && r.dx==1,
        "request a host-owned blast draw before target-specific filters");
    double roll=.5;e.current=YR_B_ROLLS_READY;t.count=1;t.samples=&roll;
    Verify(ask()==YR_B_SET && r.count==1 && r.actions[0].action==YR_B_DIRECT &&
        r.actions[0].index==2 && r.actions[0].damage==-12 && r.actions[0].source.id==11 &&
        r.actions[0].target.id==10 && r.actions[0].owner.id==4,"chance inclusive, reversed actor and credit");
    roll=.51;Verify(ask()==YR_B_PASS,"chance failed");
    roll=.2;wet=false;Verify(ask()==YR_B_PASS,"land excluded");
    wet=true;friendHit=true;Verify(ask()==YR_B_PASS,"ally excluded");
    friendHit=false;captured=true;Verify(ask()==YR_B_PASS,"shooter changed owner");
    captured=false;e.target.kind=YR_TECHNO_INFANTRY;Verify(ask()==YR_B_PASS,"infantry excluded");
    t.warhead=95;e.current=0;t.count=0;t.samples=nullptr;
    Verify(ask()==YR_B_STOP && r.dx==0 && !r.actions && r.count==1,"separate roll for each recipient");
    t.count=1;t.samples=&roll;e.current=YR_B_ROLLS_READY;
    Verify(ask()==YR_B_SET && r.count==2 && r.actions[0].action==YR_B_FULL_WARHEAD &&
        r.actions[0].distance==7 && r.actions[0].position.x==500 && r.actions[0].damage==18 &&
        r.actions[1].action==YR_B_ORDER_ATTACK,"full reflection precedes taunt in single immutable batch");
    noBullet=true;e.current=0;
    Verify(ask()==YR_B_SET && r.count==1 && r.actions[0].action==YR_B_ORDER_ATTACK,"missing projectile keeps other actions");
    t.warhead=91;Verify(ask()==YR_B_PASS,"receive-time effects are not emitted at detonation");
    t.warhead=95;e.actor={};Verify(ask()==YR_B_PASS,"retired attacker cannot be a return target");
    e.actor={19,34,10,YR_TECHNO_UNIT};e.target.kind=YR_TECHNO_UNIT;
    noBullet=false;wet=true;
    auto both=[&](int wh,int mask,bool critFirst) {
        e.current=0;t.warhead=wh;t.count=0;t.samples=nullptr;
        Verify(ask()==YR_B_STOP && r.value==YR_B_REQUEST_ROLLS && !r.actions &&
            r.count==2 && r.dx==mask,"one listener reserves independent crit and reflection samples");
        double pair[2]{.25,.5};
        e.current=YR_B_ROLLS_READY;t.count=2;t.samples=pair;
        auto& crit=pair[critFirst ? 0:1];auto& bounce=pair[critFirst ? 1:0];
        crit=.25;bounce=.5;
        Verify(ask()==YR_B_SET && r.count==2 && r.actions[0].damage==-12 && r.actions[0].target.id==10 &&
            r.actions[1].damage==19 && r.actions[1].target.id==11,"reverse action before critical on exact limits");
        crit=.26;bounce=.1;
        Verify(ask()==YR_B_SET && r.count==1 && r.actions[0].damage==-12,"crit miss independent of return");
        crit=.2;bounce=.51;
        Verify(ask()==YR_B_SET && r.count==1 && r.actions[0].damage==19,"return miss independent of crit");
        crit=.25;bounce=.5;t.count=1;
        Verify(ask()==YR_B_PASS && !r.actions,"short joint sample rejected");
        t.count=2;t.samples=nullptr;
        Verify(ask()==YR_B_PASS && !r.actions,"missing joint samples");
    };
    both(97,3,true);both(98,1,false);both(99,1,true);both(100,0,false);
    ownerFlags=previousFlags;
    ops.asset=prevAsset;ops.actor=prevActor;ops.target_facts=prevFacts;ops.surface=prevSurface;
}
