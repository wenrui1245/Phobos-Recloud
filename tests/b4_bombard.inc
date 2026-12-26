// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto a=born;a.stage=YR_B_INITIAL;a.type_index=96;a.tick=201;a.target={};
    a.position={100,100,0};a.data.flight={};a.data.flight.warhead=90;
    a.data.flight.destination={500,100,100};
    YR_BReplyV1 f{};
    auto run=[&](int slot,YR_BEventV1& ev) {
        f={sizeof(f)};
        return air[slot](module.user,&ev,&f);
    };
    Verify(run(33,a)==YR_B_PASS,"old host never requests integer samples");
    a.original=YR_B_HAS_RANGED;
    auto ready=a;ready.current=YR_B_ROLLS_READY;
    double draws[]={25,32,0};
    ready.data.rolls={{},3,draws};
    Verify(run(33,a)==YR_B_STOP && f.value==YR_B_REQUEST_RANGES && f.count==3 && f.ranges &&
        !f.ranges[0].low && f.ranges[0].high==50 && f.ranges[1].low==32 &&
        f.ranges[1].high==64 && f.ranges[2].kind==1,"shift then distance then double");
    draws[1]=32.25;
    Verify(run(33,ready)==YR_B_PASS,"fractional integer draw is invalid");
    draws[1]=32;
    Verify(run(33,ready)==YR_B_PASS && run(33,a)==YR_B_STOP && run(33,ready)==YR_B_STOP &&
        f.value==YR_B_MANAGED_ORIGIN && f.dx==332 && f.dy==100 && f.count==250,"one-shot mixed draws");
    auto birth=a;birth.stage=YR_B_CREATE;birth.position={332,100,250};
    birth.data.flight.vx=f.vx;birth.data.flight.vy=f.vy;birth.data.flight.vz=f.vz;
    auto path=birth;path.stage=YR_B_PATH;
    path.data.path={a.position,a.data.flight.destination,f.vx,f.vy,f.vz};
    Verify(!word(module.user),"unaccepted launch not persisted");
    run(28,birth);
    const auto digest=word(module.user);
    Verify(digest && run(34,path)==YR_B_STOP && f.value==YR_B_MANAGED &&
        module.save(module.user,blob.data(),module.state_size),"save accepted randomized shot");
    path.position={f.dx,f.dy,int(f.count)};
    Verify(run(34,path)==YR_B_STOP,"advance from sampled origin");
    const auto next=f;
    // FallSpeed defaults to Speed=50. The 226-lepton budget needs
    // three more callbacks after the first two accepted segments.
    auto finish=[&] {
        auto ev=path;
        for (int i=0;i<3;++i) {
            if (f.value!=YR_B_MANAGED) return false;
            ev.position={f.dx,f.dy,int(f.count)};
            ev.data.path.vx=f.vx;ev.data.path.vy=f.vy;ev.data.path.vz=f.vz;
            ++ev.tick;
            if (run(34,ev)!=YR_B_STOP) return false;
        }
        return true;
    };
    Verify(finish() &&
        f.value==YR_B_END_SEGMENT && f.dx==500 && f.dy==100 && f.count==100,
        "sampled descent reaches the aimed point");
    const auto end=f;
    module.clear(module.user);++shotRegistration;
    Verify(Save24::Read<uint32_t>(blob,Save24::Missile.begin)==Save24::MissileVersion,"schema24 missile v10 witness");
    Save24::Write(blob,Save24::Missile.begin,uint32_t(2));
    Verify(!module.validate(module.user,blob.data(),module.state_size) &&
        !module.restore(module.user,blob.data(),module.state_size,noActors) && !word(module.user),"reject v2 flight layout");
    Save24::Write(blob,Save24::Missile.begin,Save24::MissileVersion);
    rebound=false;
    Verify(module.validate(module.user,blob.data(),module.state_size) &&
        !module.restore(module.user,blob.data(),module.state_size,noActors) &&
        !word(module.user) && run(34,path)==YR_B_PASS,"failed flight rebind leaves no sampled cursor");
    rebound=true;
    Verify(module.restore(module.user,blob.data(),module.state_size,noActors) && digest==word(module.user) &&
        run(34,path)==YR_B_STOP && f.dx==next.dx && f.dy==next.dy && f.count==next.count &&
        f.value==next.value && f.vx==next.vx && f.vy==next.vy && f.vz==next.vz,"no resampling after restore");
    Verify(finish() && f.value==end.value && f.dx==end.dx &&
        f.dy==end.dy && f.count==end.count && f.vx==end.vx && f.vy==end.vy &&
        f.vz==end.vz && word(module.user)==digest,"same final proposal and velocity after rebind");
    ++shotRegistration;
    Verify(run(34,path)==YR_B_PASS,"stale registration cannot resume");
    Verify(!module.save(module.user,blob.data(),module.state_size),"stale registration cannot be saved");
    run(29,gone);
    Verify(!word(module.user),"remove sampled origin on retirement");
    a.type_index=ready.type_index=97;
    Verify(run(33,a)==YR_B_STOP && f.ranges[2].kind==0 && f.ranges[2].high==1 &&
        run(33,ready)==YR_B_STOP && f.dx==300 && f.dy==68,"linear left");
    draws[2]=1;
    Verify(run(33,a)==YR_B_STOP && run(33,ready)==YR_B_STOP && f.dy==132,"linear right");
    a.type_index=ready.type_index=98;ready.data.rolls.count=1;draws[0]=50;
    Verify(run(33,a)==YR_B_STOP && f.count==1 && run(33,ready)==YR_B_STOP &&
        f.dx==500 && f.dy==100 && f.count==275 && !f.vz,"free fall consumes shift alone");
    module.clear(module.user);
}
