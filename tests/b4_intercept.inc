// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,52,"CATCHER");
    auto shot=born;shot.type_index=100;shot.tick=20;shot.stage=YR_B_CREATE;
    shot.data.flight={};shot.data.flight.warhead=90;
    air[28](module.user,&shot,nullptr);
    const auto initial=word(module.user);
    YR_BEventV1 e{sizeof(e)};e.stage=YR_B_INTERCEPT;e.instance=303;e.kind=301;
    e.actor={19,97,52,YR_TECHNO_UNIT};e.position={1,20,30};
    YR_BFlightV1 f{};
    e.data.intercept={&f,&shot.data.flight,{},100,19,{34,20,30},0,0.};
    YR_BReplyV1 a{};
    auto run=[&]{a={sizeof(a)};return interceptsHooks[0](module.user,&e,&a);};
    Verify(run()==YR_B_PASS && word(module.user)==initial,"outside eighth-cell interception");
    e.data.intercept.position.x=33;
    Verify(run()==YR_B_SET && a.value==YR_B_INTERCEPT_CLAIM && word(module.user)!=initial,"pending on exact boundary");
    const auto pending=word(module.user);
    Verify(module.save(module.user,blob.data(),module.state_size),"pending intercept save");
    module.clear(module.user);++shotRegistration;
    Verify(Save24::Read<uint32_t>(blob,Save24::Missile.begin)==Save24::MissileVersion,"schema25 missile v13 witness");
    Save24::Write(blob,Save24::Missile.begin,uint32_t(12));
    Verify(!module.validate(module.user,blob.data(),module.state_size),"reject pre-disperse v12");
    Save24::Write(blob,Save24::Missile.begin,uint32_t(4));
    Verify(!module.validate(module.user,blob.data(),module.state_size),"reject lifetime-only v4");
    Save24::Write(blob,Save24::Missile.begin,Save24::MissileVersion);
    Verify(module.restore(module.user,blob.data(),module.state_size,noActors) && word(module.user)==pending,"intercept rebind");
    shot.stage=YR_B_FLIGHT;shot.tick=21;shot.actor={};
    Verify(air[35](module.user,&shot,&a)==YR_B_STOP && a.value==YR_B_EXPLODE,"blast on incoming update");
    air[29](module.user,&gone,nullptr);
    e.data.intercept.projectile=101;e.data.intercept.invisible=1;e.data.intercept.position.x=399;
    shot.type_index=101;
    Verify(run()==YR_B_PASS,"No armored kill or override on a zero verse or legacy host");
    e.original=~3;
    e.data.intercept.spread=.5;
    Verify(run()==YR_B_PASS,"Spread uses its actual radius even for invisible projectiles");
    e.data.intercept.position.x=129;
    Verify(run()==YR_B_SET && a.value==YR_B_INTERCEPT_REARM && a.dx==0 &&
        a.count==(YR_B_INTERCEPT_TRACK|YR_B_INTERCEPT_DAMAGE) &&
        air[35](module.user,&shot,&a)==YR_B_PASS,"A surviving armored round may rearm without retiring");
    e.original=~0;
    e.data.intercept.spread=0.;e.data.intercept.position.x=399;
    Verify(run()==YR_B_SET && (a.count&YR_B_INTERCEPT_FINISH) &&
        air[35](module.user,&shot,&a)==YR_B_STOP && a.value==YR_B_REMOVE,"invisible bypass, delete");
    ++shotRegistration;
    Verify(air[35](module.user,&shot,&a)==YR_B_PASS,"stale interception");
    air[29](module.user,&gone,nullptr);
    Verify(!word(module.user),"retire interception");
}
