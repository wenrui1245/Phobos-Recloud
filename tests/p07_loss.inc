// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(lostHook && air[35] && lostHook!=air[35],"loss observer separate from flight decision");
    auto e=born;e.tick=333;e.type_index=100;e.data.flight={};e.data.flight.warhead=90;
    air[28](module.user,&e,nullptr);
    const auto timer=word(module.user);
    auto lose=[&] {e.stage=YR_B_LOST;return lostHook(module.user,&e,nullptr);};
    Verify(timer && lose()==YR_B_PASS && word(module.user)==timer,"cell target is not a lost techno");
    e.target={18,44,22,YR_TECHNO_UNIT};
    Verify(lose()==YR_B_PASS && word(module.user)==timer,"old-world target cannot end this bullet");
    e.target.generation=19;
    ++shotRegistration;
    Verify(lose()==YR_B_PASS && word(module.user)==timer,"same ID, stale tracked bullet");
    --shotRegistration;
    Verify(lose()==YR_B_PASS && word(module.user)!=timer,"negative search radius queues termination");
    const auto queued=word(module.user);
    Verify(lose()==YR_B_PASS && word(module.user)==queued &&
        module.save(module.user,blob.data(),module.state_size),"repeat loss not double counted");
    module.clear(module.user);++shotRegistration;
    rebound=false;
    Verify(!module.restore(module.user,blob.data(),module.state_size,noActors) && !word(module.user),
        "lost shot failed restore clears pending action");
    rebound=true;
    Verify(module.restore(module.user,blob.data(),module.state_size,noActors) && word(module.user)==queued,
        "queued loss survives rebinding");
    auto flight=[&](int expected) {
        YR_BReplyV1 a{sizeof(a)};
        e.stage=YR_B_FLIGHT;
        return air[35](module.user,&e,&a)==YR_B_STOP && a.value==expected;
    };
    e.target={};++e.tick;
    Verify(flight(YR_B_EXPLODE),"negative radius ends at next flight before movement");
    air[29](module.user,&gone,nullptr);
    Verify(!word(module.user),"loss retirement");
    e.target={19,44,22,YR_TECHNO_UNIT};e.type_index=71;
    Verify(lose()==YR_B_PASS && flight(YR_B_REMOVE),"zero tolerance and silent removal");
    air[29](module.user,&gone,nullptr);
    e.type_index=72;
    Verify(lose()==YR_B_PASS && !word(module.user),"positive search with nonzero lifetime is not immediate");
    e.type_index=70;
    Verify(lose()==YR_B_PASS && !word(module.user),"no search means native handling");
}
