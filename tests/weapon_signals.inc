// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,104,"SignalType");
    YR_BEventV1 sig{sizeof(sig),YR_B_VOICE};
    sig.actor={19,8,100,YR_TECHNO_UNIT};sig.owner={1,3,19};
    sig.type_index=104;sig.kind=YR_B_ATTACK_VOICE;
    YR_BReplyV1 answer{sizeof(answer),-2};
    auto cue=[&](int slot,int elite) {
        sig.data.combat.weapon=slot;sig.data.combat.armor=elite;
        return voice(module.user,&sig,&answer);
    };
    Verify(voice && cue(2,0)==YR_B_STOP && answer.value==47 && cue(2,1)==YR_B_STOP,"N101 slot 3 elite fallback");
    Verify(cue(0,0)==YR_B_PASS && cue(0,1)==YR_B_STOP && cue(6,1)==YR_B_PASS && cue(-1,0)==YR_B_PASS,"N101 sparse bounds");
    sig.owner.generation=20;
    Verify(cue(2,1)==YR_B_PASS,"N101 stale actor");
    sig.owner.generation=19;
    auto ask=[&](int kind,int stage=0,int load=0) {
        sig.stage=kind ? YR_B_OVERLOAD:YR_B_OVERLOAD_SOUND;
        sig.kind=kind;sig.instance=stage;sig.position.x=load;
        return overloadHooks[!kind](module.user,&sig,&answer)==YR_B_SET ? answer.value:-8;
    };
    Verify(overloadHooks[0] && overloadHooks[1] && ask(1,0,1)==0 && ask(1,0,2)==2 &&
        ask(1,0,3)==2 && ask(1,0,9)==3 && ask(1,0,90)==4,"N104 last exceeded threshold and tail");
    Verify(ask(3,2)==9 && ask(3,80)==9 && ask(2,2)==10 && ask(2,0)==20 && ask(2,-1)==-8,"N104 short lists and malformed overlay");
    Verify(ask(4)==5 && ask(5)==0 && ask(0)==0,"N104 system, zero count and catalog sound zero");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,104,"SignalSilent");
    Verify(ask(0)==-1,"N104 explicit silence");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,104,"SignalUnknown");
    Verify(ask(0)==-8,"N104 uncatalogued voice asset keeps native sound");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,104,"SignalTail");
    const int tail=ask(1,0,3);
    Verify(ask(1,0,2)==0 && tail==1 && ask(2,tail)==4 && ask(3,tail)==12,
        "N104 a single threshold enables a second damage and frame tier");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,104,"SignalEmpty");
    Verify(ask(3)==-8 && ask(4)==-8 && ask(5)==9 && ask(0)==-8,"N104 rebind/global count");
    sig.stage=YR_B_VOICE;sig.kind=YR_B_ATTACK_VOICE;
    Verify(cue(2,1)==YR_B_PASS,"N101 rebind");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,104,"SignalPlain");
    Verify(cue(2,0)==YR_B_PASS,"N101 WeaponCount alone cannot enable numbered voices");
}
