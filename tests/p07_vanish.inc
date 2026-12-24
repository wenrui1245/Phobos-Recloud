// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(terminalHook && air[35] && terminalHook!=air[35],"distinct terminal and flight subscriptions");
    auto e=born;e.stage=YR_B_TERMINAL;e.tick=233;e.data.flight={};e.data.flight.warhead=90;
    YR_BReplyV1 r{};
    auto query=[&](int type) {
        e.type_index=type;r={sizeof(r)};
        return terminalHook(module.user,&e,&r);
    };
    Verify(query(71)==YR_B_STOP && r.value==2 && !r.actions && !r.count,"silent ordinary impact");
    Verify(query(78)==YR_B_STOP && r.value==2,"Engrave defaults to no detonation");
    Verify(query(92)==YR_B_PASS,"explicit no overrides Engrave default");
    Verify(query(79)==YR_B_STOP && r.value==2,"explicit tracing silence");
    Verify(query(70)==YR_B_PASS,"no silent flag keeps original explosion");
    e.stage=YR_B_COLLISION;
    Verify(query(71)==YR_B_PASS,"no interception of collision decisions");
    e.stage=YR_B_TERMINAL;e.owner.generation=20;
    Verify(query(71)==YR_B_PASS,"expired world");
    e.owner.generation=19;e.stage=YR_B_CREATE;e.type_index=71;
    air[28](module.user,&e,nullptr);
    const auto clock=word(module.user);
    Verify(clock && module.save(module.user,blob.data(),module.state_size),"save silent lifetime");
    module.clear(module.user);++shotRegistration;
    Verify(module.restore(module.user,blob.data(),module.state_size,noActors) && word(module.user)==clock,
        "silent lifetime restored");
    e.stage=YR_B_FLIGHT;++e.tick;
    Verify(air[35](module.user,&e,&r)==YR_B_PASS,"before silent expiry");
    ++e.tick;
    Verify(air[35](module.user,&e,&r)==YR_B_STOP && r.value==YR_B_REMOVE && !r.actions,
        "silent expiry removes before explosion");
    air[29](module.user,&gone,nullptr);
    Verify(!word(module.user),"no extra cursor on silent retirement");
}
