// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto oldActor=ops.actor;
    const auto oldFacts=ops.target_facts;
    const auto oldAsset=ops.asset;
    static int health=20,rank=1,shield=0;
    static bool dummy=true;
    ops.asset=[](uint64_t g,int kind,const char* name,int id)->int32_t {
        if (g!=19) return -1;
        if (name && kind==YR_TYPE_BULLET) return dummy && !strcmp(name,"<none>") ? 8 : -1;
        if (kind!=YR_TYPE_WARHEAD) return -1;
        if (name) return !strcmp(name,"Blast") ? 1 : -1;
        return id>=90 && id<=94 ? id-90 : -1;
    };
    ops.actor=[](const YR_TechnoRefV1*,int,YR_BActorV1* a)->int32_t {
        if (a->struct_size<sizeof(YR_BActorStateV1)) return 0;
        auto& live=*reinterpret_cast<YR_BActorStateV1*>(a);
        live.active=1;live.maximum=40;live.rank=rank;
        a->strength=health;a->owner={3,4,19};a->shield=shield;
        return 1;
    };
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1* r)->int32_t {
        if (r->struct_size<sizeof(YR_BTargetDetailsV1)) return 0;
        reinterpret_cast<YR_BTargetDetailsV1*>(r)->verses_nonzero=1;
        r->owner={3,4,19};r->width=2;r->height=1;r->origin={512,256,0};return 1;
    };
    YR_BEventV1 e{sizeof(e)};e.stage=YR_B_TRIGGER_PLAN;e.kind=YR_B_BEFORE_HIT;
    e.owner={1,2,19};e.target={19,45,9,YR_TECHNO_UNIT};e.actor={19,44,8,YR_TECHNO_UNIT};
    e.position={515,772,59};
    auto& p=e.data.trigger_plan;p.warhead=90;p.victim_owner={3,4,19};
    YR_BReplyV1 a{};
    auto ask=[&] {a={sizeof(a)};return hitOrdersHooks[0](module.user,&e,&a);};
    Verify(ask()==YR_B_STOP && a.count==1 && a.dx==1 && !a.actions && a.value==YR_B_REQUEST_ROLLS,
        "one shared critical roll per blast");
    double draw=.25;
    e.current=YR_B_ROLLS_READY;p.count=1;p.samples=&draw;
    Verify(ask()==YR_B_SET && a.count==1 && a.actions->action==YR_B_DIRECT && a.actions->damage==19 &&
        a.actions->index==0 && a.actions->target.id==9 && a.actions->source.id==8 &&
        a.actions->owner.id==2 && !a.actions->distance,"critical on exact upper health and roll limits");
    draw=.251;Verify(ask()==YR_B_PASS,"critical chance miss");
    e.target.kind=YR_TECHNO_BUILDING;
    Verify(ask()==YR_B_SET && a.count==1 && a.actions->action==YR_B_ORDER_PACK,"order preserved on critical miss");
    draw=.25;
    Verify(ask()==YR_B_SET && a.count==2 && a.actions[0].action==YR_B_ORDER_PACK &&
        a.actions[1].action==YR_B_DIRECT,"critical last after existing order");
    e.target.kind=YR_TECHNO_UNIT;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,68,"CRITBLOCK");
    e.target.id=68;
    Verify(ask()==YR_B_PASS,"type critical immunity");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,68,"EMPTY");
    Verify(ask()==YR_B_SET && a.count==1,"clear replaced immunity");
    e.target.id=9;
    draw=.25;health=10;Verify(ask()==YR_B_PASS,"critical lower health limit excluded");
    health=21;Verify(ask()==YR_B_PASS,"critical over upper limit");
    health=20;shield=5;
    Verify(ask()==YR_B_SET && a.count==1 && a.actions->damage==19,"ordinary shield retains critical hit");
    p.flags|=YR_B_CRIT_SHIELDED;
    Verify(ask()==YR_B_PASS && !a.count,"immune shield blocks critical hit");
    p.flags&=~YR_B_CRIT_SHIELDED;
    shield=0;p.samples=nullptr;Verify(ask()==YR_B_PASS,"no dereference on short sample");
    p.samples=&draw;e.target.id=19;rank=2;Verify(ask()==YR_B_PASS,"veteran critical immunity persists at elite");
    rank=1;e.target.id=9;e.actor.id=19;
    draw=.5;Verify(ask()==YR_B_SET && a.actions->damage==19,"veteran chance multiplier");
    e.actor.id=8;e.current=0;p.count=0;p.samples=nullptr;p.warhead=93;
    Verify(ask()==YR_B_STOP && !a.dx && a.count==1,"independent roll for per-target critical");
    e.current=YR_B_ROLLS_READY;p.count=1;p.samples=&draw;
    Verify(ask()==YR_B_SET && a.count==1 && a.actions->action==YR_B_SPLASH && a.actions->index==1 &&
        a.actions->damage==-6 && a.actions->position.x==515 && a.actions->position.z==59,
        "critical area damage is centered on victim");
    p.warhead=94;
    Verify(ask()==YR_B_PASS,"original invoker-only filter before critical");
    e.actor=e.target;e.owner=p.victim_owner;
    Verify(ask()==YR_B_SET && a.actions->action==YR_B_FULL_WARHEAD && a.actions->distance==8 &&
        a.actions->damage==0,"critical full detonation uses explicit dummy");
    dummy=false;Verify(ask()==YR_B_PASS,"missing projectile never converts full to splash");
    dummy=true;p.victim_owner.id++;e.current=0;
    Verify(ask()==YR_B_PASS && !a.count,"capture before trigger prevents sampling");
    ops.actor=oldActor;ops.target_facts=oldFacts;ops.asset=oldAsset;
}
