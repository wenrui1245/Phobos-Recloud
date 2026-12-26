// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 wait{sizeof(wait),YR_B_PRE_FIRE};
    wait.actor={19,530,174,YR_TECHNO_INFANTRY};wait.owner={1,0,19};wait.tick=200;wait.type_index=80;
    auto& scene=wait.data.scene;
    auto ask=[&](int kind) {
        wait.kind=kind;
        YR_BReplyV1 response{sizeof(response)};
        return preShot(module.user,&wait,&response)==YR_B_SET ? response.value:-99;
    };
    scene.resource=127;
    Verify(preShot && ask(1)==-99 && !word(module.user),"N174 no invalid slot clock");
    scene.resource=0;scene.flags=1;
    Verify(ask(1)==-99,"N174 skip rider");
    scene.flags=0;
    Verify(ask(1)==4 && ask(4)==2,"N174 first launch requests host random");
    scene.palette=2;
    Verify(ask(5)==0 && ask(6)==12 && ask(7)==14 && ask(10)==30 && ask(11)==-20 && ask(12)==70,
        "N174 animated FLH");
    const auto find=objects.find;
    const auto persist=objects.persist;
    const auto bindObj=objects.bind;
    objects.find=[](uint32_t kind,int id,YR_ObjectRefV1* out)->int32_t {
        *out={19,445,50,YR_REF_ANIM};return kind==YR_REF_ANIM && id==50;
    };
    objects.persist=[](const YR_ObjectRefV1* ref,YR_SavedObjectV1* out)->int32_t {
        *out={YR_REF_ANIM,4,50};return ref->registration==445;
    };
    objects.bind=[](const YR_SavedObjectV1* saved,YR_ObjectRefV1* out)->int32_t {
        *out={19,987,50,YR_REF_ANIM};return saved->ordinal==4 && saved->kind==YR_REF_ANIM;
    };
    wait.instance=50;scene.palette=445;scene.layer=19;
    Verify(ask(8)==0,"N174 track owned animation");
    const auto before=word(module.user);
    const auto size=module.state_size;
    std::vector<uint8_t> bytes(size);
    Verify(before && module.save(module.user,bytes.data(),size) && module.validate(module.user,bytes.data(),size) &&
        !module.validate(module.user,bytes.data(),Save24::Delay.begin),"N174 new boundary");
    auto* base=bytes.data()+Save24::Delay.begin;
    // Header + actor + saved animation + type/house/owner/weapon.
    base[Save24::DelaySlot]=127;
    Verify(!module.validate(module.user,bytes.data(),size),"N174 reject invalid saved slot");
    base[Save24::DelaySlot]=0;
    base[Save24::DelayAnimKind]=YR_REF_BULLET;
    Verify(!module.validate(module.user,bytes.data(),size),"N174 reject foreign reference");
    base[Save24::DelayAnimKind]=YR_REF_ANIM;
    auto actorBind=[](YR_SavedActorV1 a,YR_TechnoRefV1* out)->int32_t {
        *out={19,888,a.id,a.kind};return 1;
    };
    base[Save24::DelayAnimOrdinal]=5;
    Verify(!module.restore(module.user,bytes.data(),size,actorBind) && !word(module.user),"N174 bad animation rolls back");
    base[Save24::DelayAnimOrdinal]=4;
    Verify(module.restore(module.user,bytes.data(),size,actorBind) && word(module.user)==before,"N174 clock restore");
    wait.tick=204;
    Verify(ask(1)==-99 && word(module.user)==before,"N174 stale handle");
    wait.actor.registration=888;
    Verify(ask(1)==2 && word(module.user)==before,"N174 pause unchanged");
    wait.tick=205;
    Verify(ask(1)==3 && ask(2)==50 && !word(module.user),"N174 release after random interval");
    scene.palette=987;
    Verify(ask(9)==1 && ask(9)==-99,"N174 complete handle exactly once");
    Verify(ask(1)==4 && ask(8)==0 && ask(3)==50 && !word(module.user),"N174 cancel on retarget");
    scene.palette=988;
    Verify(ask(9)==-99,"N174 reused animation id cannot release");
    Verify(ask(1)==4 && ask(8)==0 && module.save(module.user,bytes.data(),size) && !base[Save24::DelayAnimKind],
        "N174 expired animation left out of save");
    withDelay=bytes;
    onRetire(module.user,174);
    Verify(!word(module.user),"N174 retire without full sweep");
    objects.find=find;objects.bind=bindObj;objects.persist=persist;
    module.clear(module.user);
}
