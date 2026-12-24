// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(pulseSlot!=nullptr,"pulse slot subscribed");
    YR_BEventV1 shot{sizeof(shot)};
    shot.stage=YR_B_PULSE_SLOT;
    shot.owner={1,22,6};
    YR_BReplyV1 response{sizeof(response)};
    const auto pick=[&](int index,int phaseCode,int expected) {
        shot.type_index=index;shot.kind=phaseCode;
        response.value=900;
        return pulseSlot(module.user,&shot,&response)==YR_B_SET && response.value==expected;
    };
    Verify(pick(0,YR_B_PULSE_CANDIDATE,126) && pick(0,YR_B_PULSE_AIM,126) &&
        pick(0,YR_B_PULSE_FIRE,126),"repeatable weapon selection");
    Verify(pick(1,YR_B_PULSE_CANDIDATE,YR_B_PULSE_AUTO) && pick(1,YR_B_PULSE_FIRE,YR_B_PULSE_AUTO) &&
        pick(2,YR_B_PULSE_AIM,YR_B_PULSE_DENY),"map negative auto and invalid slot veto");
    shot.data.cannon.self=1;
    const auto nativeSelf=[&](int index,int phaseCode) {
        shot.type_index=index;shot.kind=phaseCode;
        response.value=900;
        return pulseSlot(module.user,&shot,&response)==YR_B_PASS && response.value==900;
    };
    Verify(nativeSelf(0,YR_B_PULSE_CANDIDATE) && nativeSelf(1,YR_B_PULSE_AIM) &&
        nativeSelf(2,YR_B_PULSE_FIRE),"TargetSelf ignores fixed, automatic and invalid slots");
    shot.data.cannon.self=0;
    Verify(pick(2,YR_B_PULSE_FIRE,YR_B_PULSE_DENY),"non-self veto restored");
    shot.type_index=3;
    Verify(pulseSlot(module.user,&shot,&response)==YR_B_PASS,"missing slot preserves native");
    shot.type_index=0;shot.kind=YR_B_PULSE_QUEUED;
    Verify(pulseSlot(module.user,&shot,&response)==YR_B_PASS,"receipt is not a preview");
    shot.kind=YR_B_PULSE_FIRE;--shot.struct_size;
    Verify(pulseSlot(module.user,&shot,&response)==YR_B_PASS,"short pulse event");
}
