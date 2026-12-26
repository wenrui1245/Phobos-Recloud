// SPDX-License-Identifier: GPL-3.0-or-later
{
    // A real building checks the charge exception before Fire_At calls
    // RecountBurst. A positive index can still belong to a different gun.
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,104,"P06TYPE");
    YR_BEventV1 shot{sizeof(shot)};
    shot.actor={19,402,104,YR_TECHNO_BUILDING};shot.owner={1,0,19};
    shot.stage=YR_B_BURST_CONTROL;shot.type_index=80;shot.tick=103;
    auto& data=shot.data.scene;
    data.layer=2;data.frame=1;
    YR_BReplyV1 reply{};
    const auto ask=[&](int k) {
        shot.kind=k;reply={sizeof(reply)};
        return clocks[3]?clocks[3](module.user,&shot,&reply):-100;
    };
    Verify(!word(module.user) && ask(YR_B_BURST_FIRED)==YR_B_PASS &&
        word(module.user),"F073 N110 record building primary");
    const auto prior=word(module.user);
    shot.tick=111;data.facing=1;
    Verify(ask(YR_B_SKIP_CHARGE)==YR_B_SET && reply.value==1 && word(module.user)==prior,
        "F073 same gun in another slot continues");
    shot.type_index=81;
    Verify(ask(YR_B_SKIP_CHARGE)==YR_B_PASS && word(module.user)==prior,
        "F073 N110 opening shot of replacement gun must charge");
    Verify(ask(YR_B_BURST_SWITCH)==YR_B_SET && reply.dx==0 && reply.dy==103 &&
        word(module.user)==prior,"N110 charge query preserves switch history");
    data.facing=0;
    Verify(ask(YR_B_SKIP_CHARGE)==YR_B_PASS,"F073 replacement even in original slot");
    shot.owner.slot=2;
    Verify(ask(YR_B_SKIP_CHARGE)==YR_B_SET && word(module.user)==prior,
        "F073 no borrowed owner history and no mutation");
    shot.owner.slot=1;shot.actor.registration=403;
    Verify(ask(YR_B_SKIP_CHARGE)==YR_B_SET && word(module.user)==prior,
        "F073 stale registration cannot suppress a continuation");
    shot.actor.registration=402;
    data.frame=2;data.layer=3;
    Verify(ask(YR_B_SKIP_CHARGE)==YR_B_SET && word(module.user)==prior,
        "F073 stale shot does not change a later burst");
    data.frame=1;data.layer=2;shot.tick=102;
    Verify(ask(YR_B_SKIP_CHARGE)==YR_B_SET && word(module.user)==prior,
        "F073 ignore a future firing record");
    shot.tick=111;
    withHistory.resize(module.state_size);
    Verify(module.save(module.user,withHistory.data(),module.state_size) &&
        module.validate(module.user,withHistory.data(),module.state_size),"F073 building handoff save");
    Verify(module.restore(module.user,withHistory.data(),module.state_size,
        [](YR_SavedActorV1 a,YR_TechnoRefV1* out)->int32_t {
            *out={19,404,a.id,a.kind};return 1;
        }) && word(module.user)==prior,"F073 building handoff rebind");
    shot.actor.registration=404;
    Verify(ask(YR_B_SKIP_CHARGE)==YR_B_PASS && word(module.user)==prior,
        "F073 restored pending switch still charges");
    data.frame=2;
    Verify(ask(YR_B_BURST_FIRED)==YR_B_PASS && !word(module.user),
        "N110 completed burst clears handoff");
}
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,108,"P06TYPE");
    YR_BEventV1 evt{sizeof(evt)};
    YR_BReplyV1 ans{};
    evt.actor={19,111,108,YR_TECHNO_UNIT};evt.owner={1,0,19};evt.tick=100;
    evt.type_index=80;
    auto& d=evt.data.scene;
    d.layer=5;d.resource=12;d.frame=0;
    const auto timing=[&](int mode,int original=-1) {
        evt.stage=YR_B_WEAPON_TIME;evt.kind=mode;evt.original=original;ans={sizeof(ans)};
        return clocks[2] ? clocks[2](module.user,&evt,&ans):-100;
    };
    const auto burst=[&](int mode) {
        evt.stage=YR_B_BURST_CONTROL;evt.kind=mode;ans={sizeof(ans)};
        return clocks[3] ? clocks[3](module.user,&evt,&ans):-100;
    };
    Verify(!word(module.user) && timing(YR_B_FIRE_SEQUENCE)==YR_B_SET &&
        ans.value==3 && ans.dy==1 && !ans.dx && !word(module.user),"N171 no mutation during wind-up");
    Verify(timing(YR_B_SEQUENCE_SHOT,4)==YR_B_PASS && word(module.user),"N171 committed next frame");
    d.frame=1;
    Verify(burst(YR_B_BURST_FIRED)==YR_B_PASS,"N110 observed");
    const auto partial=word(module.user);
    Verify(timing(YR_B_FIRE_SEQUENCE)==YR_B_SET && ans.value==4 && ans.dx==-1 &&
        word(module.user)==partial,"N171 native draw requested only on commit");
    Verify(timing(YR_B_FIRE_SEQUENCE)==YR_B_SET && ans.value==4 &&
        word(module.user)==partial,"N171 repeat poll stable");
    Verify(burst(YR_B_BURST_SWITCH)==YR_B_PASS,"N110 same weapon");
    evt.type_index=81;d.layer=1;
    Verify(burst(YR_B_BURST_SWITCH)==YR_B_SET && ans.dx==0 && ans.dy==100,"N110 switch from long burst");
    evt.type_index=-1;d.layer=0;d.facing=-1;
    Verify(burst(YR_B_BURST_IDLE)==YR_B_SET && ans.dy==100,"N110 host timeout");
    evt.type_index=80;d.layer=5;d.facing=0;d.frame=0;
    Verify(timing(YR_B_CHARGED,3)==YR_B_PASS && word(module.user)!=partial,"F190 independent charge timer");
    const auto current=word(module.user);
    d.frame=1;evt.tick=103;
    Verify(timing(YR_B_CHARGED,7)==YR_B_PASS && word(module.user)==current,"F190 zero does not restart");
    evt.type_index=-1;d.facing=-1;d.resource=8;d.layer=1;
    Verify(timing(YR_B_CHARGE_FRAME)==YR_B_SET && ans.value==6,"F190 9/12");
    const uint32_t length=module.state_size;
    withHistory.resize(length);
    Verify(module.save(module.user,withHistory.data(),length) &&
        module.validate(module.user,withHistory.data(),length) &&
        !module.validate(module.user,withHistory.data(),Save24::Weapon.begin) &&
        !module.validate(module.user,withHistory.data(),length-1),"P06 exact layout");
    auto* header=withHistory.data()+Save24::Weapon.begin;
    header[0]^=1;
    Verify(!module.validate(module.user,withHistory.data(),length),"P06 unknown version");
    header[0]^=1;
    header[Save24::WeaponSlot]=32;
    Verify(!module.validate(module.user,withHistory.data(),length),"P06 bad owner slot");
    header[Save24::WeaponSlot]=1;
    Verify(!module.restore(module.user,withHistory.data(),length,
        [](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t {*out={19,112,id.id+1,id.kind};return 1;}) &&
        !word(module.user),"P06 failed rebinding clears all");
    const auto bind=[](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t {
        *out={19,112,id.id,id.kind};return 1;
    };
    Verify(module.restore(module.user,withHistory.data(),length,bind) && word(module.user)==current,
        "P06 remapped handle stable digest");
    Verify(timing(YR_B_CHARGE_FRAME)==YR_B_PASS && word(module.user)==current,"P06 stale actor");
    evt.actor.registration=112;
    Verify(timing(YR_B_CHARGE_FRAME)==YR_B_SET && ans.value==6,"F190 restored frame");
    evt.tick=112;d.layer=0;
    Verify(timing(YR_B_CHARGE_FRAME)==YR_B_SET && !ans.value && word(module.user)==partial,"F190 expiry");
    evt.type_index=80;d.layer=5;d.frame=1;d.resource=12;d.facing=0;
    Verify(timing(YR_B_FIRE_SEQUENCE)==YR_B_SET && ans.value==4,"N171 restored animation");
    timing(YR_B_SEQUENCE_SHOT,-1);
    d.frame=5;burst(YR_B_BURST_FIRED);
    Verify(!word(module.user),"P06 final shot and full rearm");
    d.frame=4;
    timing(YR_B_CHARGED,3);
    d.resource=9;evt.tick=115;
    Verify(timing(YR_B_CHARGE_FRAME)==YR_B_SET && ans.value==6,"F190 repeats final wait");
    evt.owner.slot=2;
    Verify(timing(YR_B_CHARGE_FRAME)==YR_B_PASS && !word(module.user),"P06 captured");
    evt.owner.slot=1;
    Verify(module.restore(module.user,withHistory.data(),length,bind),"P06 restart");
    onRetire(module.user,108);
    Verify(!word(module.user),"P06 retirement clears timeline");
    module.clear(module.user);
}
