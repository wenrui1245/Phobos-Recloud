// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto outer=e;
    const auto actorBefore=ops.actor;
    static int mode,reads;
    ops.actor=[](const YR_TechnoRefV1* ref,int slot,YR_BActorV1* base)->int32_t {
        ++reads;
        if (slot!=-1 || ref->registration!=5 || base->struct_size<sizeof(YR_BActorStateV1)) return 0;
        auto& now=*reinterpret_cast<YR_BActorStateV1*>(base);
        base->strength=mode==1 ? 0 : 60;
        base->owner={1,22,6};
        now.active=mode!=2;
        now.limbo=mode==3;
        now.sinking=mode==4;
        now.warping=mode==5;
        if (mode==6) base->struct_size=sizeof(*base);
        if (mode==7) ++base->owner.id;
        if (mode==8) ++base->owner.generation;
        return 1;
    };
    const auto ringDecision=[&](int test) {
        mode=test;reads=0;
        return ask(38,YR_B_HIT_CHANGE,2);
    };
    e.owner.slot=-1;
    Verify(ringDecision(0)==YR_B_PASS && !reads && ask(38,YR_B_HIT_CHANGE,1)==YR_B_PASS && !reads,
        "N138 missing source house slot skips capture and ring before actor read");
    e=outer;e.target.kind=YR_TECHNO_BUILDING;
    Verify(ringDecision(0)==YR_B_SET && reads==1 && answer.value==1,
        "N140 permanent building ring after capture");
    Verify(ringDecision(1)==YR_B_PASS && ringDecision(2)==YR_B_PASS && ringDecision(3)==YR_B_PASS &&
        ringDecision(4)==YR_B_PASS && ringDecision(5)==YR_B_PASS && ringDecision(6)==YR_B_PASS &&
        ringDecision(7)==YR_B_PASS && ringDecision(8)==YR_B_PASS && answer.value==-2,
        "N138 death, inactivity, limbo, sinking, warp, short snapshot and nested owner changes");
    Verify(ringDecision(0)==YR_B_SET && reads==1 && answer.value==1,"N140 no stale rejected ring");
    ops.actor=actorBefore;
    e=outer;
}
