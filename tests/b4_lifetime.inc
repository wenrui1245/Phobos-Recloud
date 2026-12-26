// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto timed=[&](int type) {
        auto b=born;b.type_index=type;b.tick=33;b.stage=YR_B_CREATE;
        b.position={10,10,5};b.data.flight={};b.data.flight.warhead=90;
        b.data.flight.destination={310,10,5};b.data.flight.vx=40;
        air[28](module.user,&b,nullptr);
        const auto signature=word(module.user);
        b.tick=35;air[28](module.user,&b,nullptr);
        Verify(signature && signature==word(module.user) && module.save(module.user,blob.data(),module.state_size),
            "duplicate CREATE cannot restart flight lifetime");
        module.clear(module.user);++shotRegistration;
        Verify(Save24::Read<uint32_t>(blob,Save24::Missile.begin)==Save24::MissileVersion,"schema24 missile v10 witness");
        Save24::Write(blob,Save24::Missile.begin,uint32_t(3));
        Verify(!module.validate(module.user,blob.data(),module.state_size),"old unstamped flight block");
        Save24::Write(blob,Save24::Missile.begin,Save24::MissileVersion);
        rebound=false;
        Verify(!module.restore(module.user,blob.data(),module.state_size,noActors) && !word(module.user),"failed flight rebind clears timers");
        rebound=true;
        Verify(module.restore(module.user,blob.data(),module.state_size,noActors) && signature==word(module.user),"restore launch frame");
        b.stage=YR_B_FLIGHT;b.actor={};b.tick=37;
        YR_BReplyV1 a{sizeof(a)};
        Verify(air[35](module.user,&b,&a)==YR_B_PASS,"one frame left without shooter");
        ++b.tick;
        Verify(air[35](module.user,&b,&a)==YR_B_STOP && a.value==YR_B_EXPLODE,"detonate at exact lifetime");
        ++shotRegistration;
        Verify(air[35](module.user,&b,&a)==YR_B_PASS,"same ID different bullet");
        air[29](module.user,&gone,nullptr);
        Verify(!word(module.user),"clear clock on retire");
    };
    timed(100);timed(80);timed(76);
}
