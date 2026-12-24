// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto savedControl=e;
    e.actor=first;e.target=captive;e.type_index=91;e.tick=100;e.owner={1,61,19};
    ctl.previous={};ctl.original_owner={0,60,19};ctl.next_name="T";ctl.count=1;ctl.capacity=4;
    const auto note=[&](int action) {ask(42,YR_B_CONTROL_CHANGE,action);return word(module.user);};
    const auto originalLink=note(YR_B_CONTROL_LINK);
    Verify(originalLink==linked,"N099 baseline link restored");
    e.actor=second;ctl.previous=first;e.tick=104;
    ++ctl.original_owner.slot;
    Verify(note(YR_B_CONTROL_MOVE)==originalLink,"F184 move with changed original house must not overwrite the live delay");
    --ctl.original_owner.slot;
    e.actor.kind=YR_TECHNO_BUILDING+1;
    Verify(note(YR_B_CONTROL_MOVE)==originalLink,"N099 reject malformed holder kind");
    e.actor=second;
    ++ctl.previous.registration;
    Verify(note(YR_B_CONTROL_MOVE)==originalLink,"N099 reject retired previous holder");
    ctl.previous=first;
    Verify(note(YR_B_CONTROL_MOVE)==moved,"F184 valid move retains initial deadline");
    e.actor=first;
    Verify(note(YR_B_CONTROL_LOST)==moved,"N099 late lost from first holder");
    e.actor=second;
    const auto savedRead=reader.read;
    static int activeType=19;
    static int readCount=0;
    reader.read=[](const YR_TechnoRefV1* subject,int,YR_TechnoSnapshotV1* out)->int32_t {
        ++readCount;
        if (subject->id!=19 || activeType<0) return YR_TECHNO_EXPIRED;
        out->type_index=activeType;out->strength=1;return YR_TECHNO_OK;
    };
    readCount=0;activeType=19;
    Verify(ask(43,YR_B_CONTROL_BUDGET,YR_B_BUDGET_FULL)==YR_B_SET && answer.dx==3 &&
        readCount==1,"N112 controller reads the live victim cost once");
    activeType=23;
    Verify(ask(43,YR_B_CONTROL_BUDGET,YR_B_BUDGET_FULL)==YR_B_SET && answer.dx==1 &&
        readCount==2,"N112 converted victim changes price without a new link");
    activeType=-1;
    Verify(ask(43,YR_B_CONTROL_BUDGET,YR_B_BUDGET_FULL)==YR_B_PASS && readCount==3 &&
        word(module.user)==moved,"N112 expired subject cannot authorize weighted eviction");
    reader.read=savedRead;
    e.actor=first;e.target={19,188,88,YR_TECHNO_UNIT};ctl.previous={};
    ctl.original_owner={1,61,19};
    const auto both=note(YR_B_CONTROL_LINK);
    std::vector<uint8_t> pair(module.state_size);
    Verify(both && both!=moved && module.save(module.user,pair.data(),module.state_size) &&
        module.validate(module.user,pair.data(),module.state_size),"N099 two controllers and two houses saved");
    const auto savedBinder=objects.bind_house;
    static bool split;
    split=true;
    objects.bind_house=[](const YR_SavedHouseV1* h,YR_WorldHouseV1* out)->int32_t {
        *out={uint64_t(split && h->id==61 ? 20 : 19),h->slot,h->id};return 1;
    };
    const auto twoActors=+[](YR_SavedActorV1 r,YR_TechnoRefV1* t)->int32_t {
        *t={uint64_t(split && (r.id==42 || r.id==88) ? 20 : 19),uint64_t(r.id+100),r.id,r.kind};return 1;
    };
    Verify(!module.restore(module.user,pair.data(),module.state_size,twoActors) && !word(module.user),
        "N099 distinct row generations reject the whole book and clear the first link");
    split=false;
    Verify(module.restore(module.user,pair.data(),module.state_size,twoActors) && word(module.user)==both,
        "N099 recover both links on a coherent retry");
    objects.bind_house=savedBinder;
    onRetire(module.user,42);
    Verify(word(module.user)==moved,"N099 first controller retirement keeps the other link");
    onRetire(module.user,43);
    Verify(!word(module.user),"N099 last controller retirement");
    e=savedControl;
}
