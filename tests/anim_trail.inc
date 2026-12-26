// SPDX-License-Identifier: GPL-3.0-or-later
{
    static const char* steps="A,B";
    static int sampleX{},sampleZ{},sampleFail{},samples{};
    YR_SidebarConfigV2 ini{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer==YR_INI_PLAYER && !strcmp(section,"Phobos") && !strcmp(key,"HideLaserTrailEffects"))
            return std::snprintf(buf,cap,"yes");
        if (layer!=YR_INI_ART) return 0;
        const char* v=nullptr;
        if (!strcmp(section,"Flamer")) {
            if (!strcmp(key,"LaserTrail0.Type")) v="Smoke";
            if (!strcmp(key,"LaserTrail0.FLH")) v="13,-7,9";
            if (!strcmp(key,"LaserTrail0.IsOnTurret")) v="yes";
        }
        if (!strcmp(section,"Smoke")) {
            if (!strcmp(key,"DrawType")) v="anim";
            if (!strcmp(key,"SegmentLength")) v="64";
            if (!strcmp(key,"IgnoreVertical")) v="yes";
            if (!strcmp(key,"Anim.Start")) v="A";
            if (!strcmp(key,"Anim.Stop")) v="B";
            if (!strcmp(key,"Anim.While")) v=steps;
        }
        return v ? std::snprintf(buf,cap,"%s",v) : 0;
    },nullptr};
    auto bind=[&] {
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&ini,YR_TECHNO_UNIT,61,"Flamer");
    };
    module.clear(module.user);bind();
    Verify(mealMotion && !word(module.user),"X097 shared plan");
    YR_BEventV1 e{sizeof(e)};
    e.stage=YR_B_MOTION_PLAN;e.actor={19,63,87,YR_TECHNO_UNIT};
    e.type_index=61;e.instance=87;e.owner={1,2,19};
    auto& m=e.data.motion;
    m.sample=[](YR_BPointV1 offset,unsigned flags,YR_BMotionSampleV1* sample)->int32_t {
        ++samples;
        Verify(flags==1 && offset.x==13 && offset.y==-7 && offset.z==9,"X097 turret FLH");
        sample->point={sampleX,300,sampleZ};
        sample->fog=sample->shrouded=1;
        return !sampleFail;
    };
    YR_BReplyV1 r{};
    const auto plan=[&](int tick,int x,int expected=0) {
        r={sizeof(r),77};sampleX=x;e.tick=tick;
        Verify(mealMotion(module.user,&e,&r)==(expected ? YR_B_SET : YR_B_PASS) &&
            (expected ? r.count==unsigned(expected) && r.value==1 && r.emissions : r.value==77),
            "X097 number of planned emissions");
    };
    m.moving_order=1;m.selected=m.hovered=1;
    e.stage=YR_B_MOTION;plan(0,300);e.stage=YR_B_MOTION_PLAN;
    Verify(!samples && !word(module.user),"X097 ignore local callback");
    Verify(hud.input_options(&ini,"Phobos",&input,sizeof(input))>=0,"X097 local hide preference");
    plan(1,300,1);
    Verify(r.emissions[0].count==1 && *r.emissions[0].animations==0,"X097 first move singleton");
    const auto beforeDraw=word(module.user);
    auto notice=e;
    notice.stage=YR_B_MOTION_RESULT;notice.position=r.emissions[0].position;
    notice.data.emission={0,0,2007,YR_SIM_SAMPLED};
    Verify(visual[YR_B_MOTION_RESULT] && visual[YR_B_MOTION_RESULT](module.user,&notice,nullptr)==YR_B_PASS,
        "X097 receipt is observational");
    auto draw=notice;
    draw.stage=YR_B_ANIM_DRAW;draw.type_index=0;draw.instance=2007;draw.data.anim_draw={};
    YR_BReplyV1 paint{sizeof(paint)};
    Verify(visual[YR_B_ANIM_DRAW](module.user,&draw,&paint)==YR_B_SET && paint.value==2,
        "X097 hide only the actual created animation");
    ++trailInstance;
    Verify(visual[YR_B_ANIM_DRAW](module.user,&draw,&paint)==YR_B_PASS &&
        word(module.user)==beforeDraw,"X097 recycled animation ID and local paint do not affect simulation");
    hud.input_options(nullptr,"Phobos",&input,sizeof(input));
    plan(1,400);Verify(samples==1,"X097 duplicate tick suppressed");
    plan(2,364);
    const auto digest=word(module.user);
    std::vector<uint8_t> data(module.state_size);
    Verify(digest && module.save(module.user,data.data(),module.state_size) &&
        module.validate(module.user,data.data(),module.state_size) &&
        !module.validate(module.user,data.data(),module.state_size-1) &&
        !module.validate(module.user,data.data(),Save24::PreviousSchema20Bytes),"X097 full wire only");
    Verify(Save24::Read<uint32_t>(data,Save24::Motion.begin)==Save24::MotionVersion &&
        Save24::Read<uint64_t>(data,Save24::Motion.begin+Save24::HeaderBytes+offsetof(Save24::MotionRow,lease))==0,
        "X097 schema24 motion v2 row includes the intrinsic zero lease identity");
    const auto restore=[](YR_SavedActorV1 a,YR_TechnoRefV1* out)->int32_t {
        *out={20,64,a.id,a.kind};return 1;
    };
    module.clear(module.user);
    Verify(!word(module.user) && module.restore(module.user,data.data(),module.state_size,restore) &&
        word(module.user)==digest,"X097 restored with new generation");
    bind();e.actor.generation=e.owner.generation=20;e.actor.registration=64;
    m.selected=m.hovered=0;
    plan(3,365,1);
    Verify(r.emissions[0].count==2 && r.emissions[0].animations[1]==1 &&
        r.emissions[0].position.x==365,"X097 keep unsampled candidates and distance across load");
    m.moving_order=0;plan(4,430,2);
    Verify(*r.emissions[0].animations==1 && r.emissions[1].count==2,"X097 stop precedes interval");
    sampleZ=100;plan(5,430);plan(6,430);
    e.owner.id=5;plan(7,760);sampleFail=1;plan(8,900);sampleFail=0;plan(9,1000);
    m.cloaked=1;plan(10,1200);m.cloaked=0;plan(11,1450);
    plan(13,1800);
    m.removed=1;plan(14,1850);m.removed=0;
    Verify(!word(module.user),"X097 temporary removal drops all mounts");
    steps="A,A,A,B,A,A,A,A";bind();
    plan(15,1900);plan(16,2000,1);
    Verify(r.emissions[0].count==1 && *r.emissions[0].animations==1,"X097 east direction index 3");
    onRetire(module.user,87);
    Verify(!word(module.user),"X097 permanent retirement");
    ++e.actor.registration;
    plan(17,2200);
    const auto alive=word(module.user);
    auto death=e;death.stage=YR_B_DELIVERY;death.kind=10;death.data.scene={};
    --death.actor.registration;
    YR_BReplyV1 untouched{sizeof(untouched),44};
    Verify(alive && air[40](module.user,&death,&untouched)==YR_B_PASS &&
        word(module.user)==alive,"X097 stale dying actor cannot erase a new trail");
    death.actor=e.actor;
    Verify(air[40](module.user,&death,&untouched)==YR_B_PASS && untouched.value==44 &&
        !word(module.user),"X097 death drops trail before delayed removal, no placement reply");
    const auto persistAlive=modules.persist;
    modules.persist=[](const YR_TechnoRefV1* ref,YR_SavedActorV1* out)->int32_t {
        if (ref->id==87) return 0;
        *out={ref->id,ref->kind};return 1;
    };
    std::vector<uint8_t> afterDeath(module.state_size);
    Verify(module.save(module.user,afterDeath.data(),module.state_size) &&
        module.validate(module.user,afterDeath.data(),module.state_size),
        "X097 save before limbo never persists a dead trail owner");
    modules.persist=persistAlive;
    steps="A,unknown";bind();plan(18,2400);
    Verify(!word(module.user),"X097 no partial lists");
    Verify(!module.restore(module.user,data.data(),module.state_size,
        [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t {return 0;}) && !word(module.user),
        "X097 reject failed rebind");
    data[Save24::Delay.begin-1]=1;
    Verify(!module.validate(module.user,data.data(),module.state_size) &&
        !module.restore(module.user,data.data(),module.state_size,restore) && !word(module.user),
        "X097 corrupted padding clears restored rows");
    {
        // Use three populated sections, including an active order for slot 31.
        data[Save24::Delay.begin-1]=0;
        auto mixed=data;
        std::memcpy(mixed.data()+Save24::Meal.begin,withMeals.data()+Save24::Meal.begin,Save24::Meal.bytes);
        std::memcpy(mixed.data()+Save24::Repair.begin,pausedRepair.data()+Save24::Repair.begin,Save24::Repair.bytes);
        Verify(module.validate(module.user,mixed.data(),module.state_size) &&
            !module.validate(module.user,mixed.data(),Save24::Meal.begin) &&
            !module.validate(module.user,mixed.data(),Save24::Repair.begin) &&
            !module.validate(module.user,mixed.data(),Save24::Motion.begin) &&
            !module.validate(module.user,mixed.data(),module.state_size+1),
            "W94 reject previous, partial and oversized blocks");
        Verify(module.restore(module.user,mixed.data(),module.state_size,restore),"W94 restore three active sections");
        const auto all=word(module.user);
        module.configure(module.user,nullptr,0,-1,nullptr);
        auto copy=data;
        Verify(all && all!=digest && word(module.user)==all &&
            module.save(module.user,copy.data(),module.state_size) && copy==mixed,
            "W94 post-load reconfiguration preserves cooldown, repair and motion");
        mixed[Save24::Delay.begin-1]=1;
        Verify(!module.validate(module.user,mixed.data(),module.state_size) && word(module.user)==all &&
            !module.restore(module.user,mixed.data(),module.state_size,restore) && !word(module.user),
            "W94 invalid motion tail rolls back earlier sections");
        mixed[Save24::Delay.begin-1]=0;
        Verify(!module.restore(module.user,mixed.data(),module.state_size,
            [](YR_SavedActorV1 a,YR_TechnoRefV1* out)->int32_t {
                if (a.id==87) return 0;
                *out={20,64,a.id,a.kind};return 1;
            }) && !word(module.user),"W94 late motion actor failure clears cooldown and repair");
        Verify(module.restore(module.user,mixed.data(),module.state_size,restore) &&
            !module.restore(module.user,mixed.data(),Save24::Meal.begin,restore) && !word(module.user),
            "W94 rejected prior length clears live sections");
        std::memcpy(mixed.data()+Save24::Delay.begin,withDelay.data()+Save24::Delay.begin,Save24::Delay.bytes);
        Verify(module.validate(module.user,mixed.data(),module.state_size) &&
            !module.validate(module.user,mixed.data(),Save24::Delay.begin) &&
            module.restore(module.user,mixed.data(),module.state_size,restore) &&
            word(module.user)!=all && module.save(module.user,copy.data(),module.state_size) &&
            mixed==copy,"W95 delayed fire and all W94 sections round trip");
        const auto combined=word(module.user);
        mixed[Save24::PostHit.begin-1]=1;
        Verify(!module.validate(module.user,mixed.data(),module.state_size) && word(module.user)==combined &&
            !module.restore(module.user,mixed.data(),module.state_size,restore) && !word(module.user),
            "W95 bad delay tail clears all earlier sections");
    }
    module.configure(module.user,nullptr,0,-1,nullptr);
}
