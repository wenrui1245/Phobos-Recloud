// SPDX-License-Identifier: GPL-3.0-or-later
// Continuing the registered DLL fixture. No real host objects in this test.
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,32,"Eat");
    e.tick=9;
    YR_BReplyV1 untouched{sizeof(untouched),77};
    Verify(mealMotion(module.user,&e,&untouched)==YR_B_PASS && untouched.value==77,
        "N117 observe without consuming emissions");
    after(module.user,0,9);
    after(module.user,93,9);
    Verify(tries==10,"N117 denied batch is not retried");
    e.tick=10;e.owner.id=3;
    mealMotion(module.user,&e,nullptr);
    after(module.user,93,10);
    Verify(tries==10,"N117 owner changed before dispatch");
    e.owner.id=2;e.tick=11;
    mealMotion(module.user,&e,nullptr);
    auto second=e;
    second.instance=second.actor.id=second.type_index=33;
    ++second.actor.registration;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,33,"Eat");
    // A missed batch must not authorize work from the previous frame.
    second.tick=12;
    mealMotion(module.user,&second,nullptr);
    after(module.user,93,12);
    Verify(tries==13 && debits==4,"N117 only current frame eligible");
    suppressed=3;
    e.tick=second.tick=13;
    mealMotion(module.user,&second,nullptr);
    mealMotion(module.user,&e,nullptr);
    after(module.user,93,13);
    Verify(winner==33 && tries==20 && debits==5,"N117 same cell depleted by first actor");
    winner=0;
    e.tick=second.tick=14;
    mealMotion(module.user,&e,nullptr);
    mealMotion(module.user,&second,nullptr);
    after(module.user,93,14);
    Verify(winner==32 && tries==27 && debits==6,"N117 reverse update order reverses winner");
    onRetire(module.user,33);
    suppressed=0;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,33,"Wrong");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,32,"EatOff");
}
