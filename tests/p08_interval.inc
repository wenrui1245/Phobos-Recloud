// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto savedAsset=ops.asset;
    ops.asset=[](uint64_t g,int kind,const char* name,int id)->int32_t {
        return g==19 && !name && kind==YR_TYPE_WARHEAD ? id-90:-1;
    };
    module.clear(module.user);
    YR_BEventV1 e{sizeof(e)};e.stage=YR_B_IMPACT_STYLE;
    e.owner={5,60,19};e.actor={19,111,15,YR_TECHNO_UNIT};e.data.scene.resource=20;
    auto art=[&](int id,bool wet=false,int kind=YR_B_HIT_ART) {
        e.type_index=id;e.kind=kind;e.data.scene.layer=wet ? YR_B_NATIVE_SPLASH|YR_B_WET_CELL:0;
        YR_BReplyV1 r{sizeof(r)};
        return impactHooks[0](module.user,&e,&r)==YR_B_STOP && r.impact_style ? int(r.impact_style->mode):-1;
    };
    Verify(art(92)==YR_B_ART_DAMAGE && word(module.user),"create first eligible hit");
    const auto start=word(module.user);
    Verify(art(92,true,YR_B_WATER_ART)==-1 && word(module.user)==start,"standalone water lookup consumes nothing");
    e.data.scene.resource=0;
    Verify(art(92)==YR_B_ART_OMIT && word(module.user)==start,"zero damage omission consumes nothing");
    e.data.scene.resource=20;
    Verify(art(91,true)==YR_B_ART_OMIT && art(92)==YR_B_ART_OMIT && !word(module.user),
        "land and splash share actor countdown across warheads");
    Verify(art(91,true)==YR_B_ART_DAMAGE && art(92)==YR_B_ART_OMIT,"positive splash interval starts at three");
    auto shooter=e.actor;
    e.actor={};
    Verify(art(91)==YR_B_ART_DAMAGE && art(92)==YR_B_ART_DAMAGE,"each ownerless warhead starts independently");
    const auto digest=word(module.user);
    std::vector<uint8_t> image(module.state_size);
    Verify(module.save(module.user,image.data(),module.state_size) &&
        module.validate(module.user,image.data(),module.state_size) &&
        !module.validate(module.user,image.data(),Save24::Descent.begin) && !module.validate(module.user,image.data(),Save24::Interval.begin),"save actor and global clocks");
    constexpr uint32_t at=Save24::Interval.begin;
    withInterval=image;
    {
        auto mixed=image;
        Verify(withFalling.size()==mixed.size() && withRadiation.size()==mixed.size() &&
            withPostHit.size()==mixed.size(),"W101 complete active segment fixtures");
        std::memcpy(mixed.data()+Save24::Radiation.begin,withRadiation.data()+Save24::Radiation.begin,Save24::Radiation.bytes);
        std::memcpy(mixed.data()+Save24::PostHit.begin,withPostHit.data()+Save24::PostHit.begin,Save24::PostHit.bytes);
        std::memcpy(mixed.data()+Save24::Descent.begin,withFalling.data()+Save24::Descent.begin,Save24::Descent.bytes);
        const auto bind=[](YR_SavedActorV1 key,YR_TechnoRefV1* actor)->int32_t {
            *actor={19,uint64_t(900+key.id),key.id,key.kind};return 1;
        };
        Verify(module.validate(module.user,mixed.data(),module.state_size) &&
            module.restore(module.user,mixed.data(),module.state_size,bind),
            "W101 radiation, post-hit, descent and interval restore together");
        const auto combined=word(module.user);
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
        auto roundTrip=image;
        Verify(combined && combined!=digest && word(module.user)==combined &&
            module.save(module.user,roundTrip.data(),module.state_size) && roundTrip==mixed,
            "W101 mixed clocks and descent order survive catalogue rebind");
        auto corrupt=mixed;
        corrupt[at+Save24::Interval.bytes-1]=1;
        Verify(!module.validate(module.user,corrupt.data(),module.state_size) &&
            word(module.user)==combined && !module.restore(module.user,corrupt.data(),module.state_size,bind) &&
            !word(module.user),"W101 dirty tail rejects without partial state");
        Verify(!module.restore(module.user,mixed.data(),module.state_size,
            [](YR_SavedActorV1 key,YR_TechnoRefV1* actor)->int32_t {
                *actor={19,uint64_t(900+key.id),key.id,key.kind};return key.id!=41;
            }) && !word(module.user),"W101 failed middle descent bind clears preceding segments");
    }
    auto bad=image;
    bad[at+8+12]=0;
    Verify(!module.validate(module.user,bad.data(),module.state_size),"reject nonpositive remaining at preflight");
    const auto bindInterval=[](YR_SavedActorV1 v,YR_TechnoRefV1* a)->int32_t {
        *a={19,333,v.id,v.kind};return 1;
    };
    const auto beforeIntervalCheck=word(module.user);
    bad=image;bad[at+8+12]=7;
    Verify(module.validate(module.user,bad.data(),module.state_size) && word(module.user)==beforeIntervalCheck &&
        !module.restore(module.user,bad.data(),module.state_size,bindInterval) && !word(module.user),
        "interval upper bound belongs to target restore");
    bad=image;bad[at+Save24::Interval.bytes-1]=1;
    Verify(!module.validate(module.user,bad.data(),module.state_size),"reject unused interval tail");
    Verify(!module.restore(module.user,image.data(),module.state_size,
        [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;}) && !word(module.user),"failed binding clears global clocks too");
    Verify(module.restore(module.user,image.data(),module.state_size,
        [](YR_SavedActorV1 v,YR_TechnoRefV1* a)->int32_t{*a={19,333,v.id,v.kind};return 1;}) &&
        word(module.user)==digest,"rebind keeps countdown and digest");
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(word(module.user)==digest && module.validate(module.user,image.data(),module.state_size) &&
        module.save(module.user,bad.data(),module.state_size) && image==bad,
        "catalogue rebind preserves personal and ownerless intervals byte for byte");
    e.actor=shooter;
    Verify(art(91)==-1 && word(module.user)==digest,"stale actor cannot spend a turn");
    e.actor.registration=333;
    Verify(art(92)==YR_B_ART_OMIT,"rebound actor shares prior countdown");
    onRetire(module.user,15);
    e.actor={};
    Verify(art(91)==YR_B_ART_OMIT && art(92)==YR_B_ART_OMIT && art(92)==YR_B_ART_OMIT &&
        !word(module.user),"ownerless clocks survive unrelated retirement and drain independently");
    for (int i=1;i<=1024;++i) {
        e.actor={19,uint64_t(i+5000),i,YR_TECHNO_UNIT};
        Verify(art(92)==YR_B_ART_DAMAGE,"fill actor clock capacity");
    }
    const auto full=word(module.user);
    e.actor={19,12345,1025,YR_TECHNO_UNIT};
    Verify(art(92)==-1 && word(module.user)==full,"clock overflow is side-effect free");
    onRetire(module.user,512);
    Verify(art(92)==YR_B_ART_DAMAGE,"retirement frees exactly one clock");
    e.actor={};
    Verify(art(92)==-1,"global and personal counters share one bound");
    looping=false;
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(!word(module.user) && module.validate(module.user,image.data(),module.state_size) &&
        !module.restore(module.user,image.data(),module.state_size,bindInterval) && !word(module.user),
        "old catalogue cannot reject a valid interval but disabled target cannot restore it");
    looping=true;
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    ops.asset=savedAsset;module.clear(module.user);
}
