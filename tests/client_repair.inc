// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct Settings {const char* text;} settings{};
    YR_SidebarConfigV2 testCfg{"",&settings,[](void* data,uint32_t layer,const char* section,
        const char* key,char* dest,uint32_t cap)->int32_t {
        const auto text=static_cast<Settings*>(data)->text;
        return text && layer==YR_INI_RULES && !strcmp(section,"General") &&
            !strcmp(key,"ExtendedPlayerRepair") ? std::snprintf(dest,cap,"%s",text) : 0;
    },nullptr};
    const auto bindRepair=[&](const char* text) {
        settings.text=text;
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&testCfg,YR_TECHNO_BUILDING,3,"A");
    };
    module.clear(module.user);
    YR_BEventV1 q{sizeof(q)};
    q.owner={31,42,19};q.type_index=3;q.original=q.current=-1;
    q.actor={19,300,471,YR_TECHNO_BUILDING};
    const auto read=[&](bool display) {
        q.kind=display ? int(YR_B_UI_REPAIR_ON) : int(YR_B_ECON_AUTO_REPAIR);
        q.stage=display ? YR_B_UI_OPTION : YR_B_ECONOMY;
        YR_BReplyV1 out{sizeof(out)};
        return (display ? ui : air[46])(module.user,&q,&out)==YR_B_SET ? out.value : -1;
    };
    YR_SyncInputV1 key{sizeof(key),YR_B_INPUT_REPAIR,0,12,31,42};
    YR_SyncNoticeV1 change{{sizeof(change),2,14,0,nullptr},31,42,1,12,{}};
    const auto dispatch=[&] {module.dispatch(module.user,17,&change.base);};
    Verify(repairInput && !word(module.user),"paired repair input initialized");
    bindRepair(nullptr);
    repairInput(module.user,&key);dispatch();
    Verify(!repairSubmits && read(true)==-1 && read(false)==-1 && !word(module.user),"repair native default");
    bindRepair("yes");
    Verify(read(true)==1 && read(false)==1 && !word(module.user),"new session defaults to on");
    key.modifiers=1;repairInput(module.user,&key);key.modifiers=0;
    key.key=1;repairInput(module.user,&key);key.key=YR_B_INPUT_REPAIR;
    Verify(!repairSubmits,"only the reserved host input");
    repairInput(module.user,&key);
    acceptRepair=true;repairInput(module.user,&key);
    Verify(repairSubmits==2 && read(false)==1 && !word(module.user),"neither denied nor queued input mutates state");
    change.base.size=1;dispatch();change.base.size=0;
    change.source_slot=32;dispatch();change.source_slot=31;
    change.selected.id=7;dispatch();change.selected.id=0;
    module.dispatch(module.user,0,&change.base);
    Verify(read(false)==1 && !word(module.user),"reject forged or inapplicable command");
    dispatch();
    const auto off=word(module.user);
    Verify(off && read(false)==0 && read(true)==0 && word(module.user)==off,"confirmed repair state and passive HUD");
    q.actor.generation=18;Verify(read(false)==-1,"stale building rejected");q.actor.generation=19;
    q.actor.kind=YR_TECHNO_UNIT;Verify(read(false)==-1,"only buildings");q.actor.kind=YR_TECHNO_BUILDING;
    q.owner.id=43;Verify(read(false)==1,"slot reuse does not stop a new house");q.owner.id=42;
    q.owner.slot=0;Verify(read(false)==1,"independent slots");q.owner.slot=31;
    q.current=1;Verify(read(false)==-1,"respect prior reduction");q.current=-1;
    Verify(word(module.user)==off,"all policy queries are read-only");
    std::vector<uint8_t> image(module.state_size);
    Verify(module.save(module.user,image.data(),module.state_size) &&
        module.validate(module.user,image.data(),module.state_size) &&
        !module.validate(module.user,image.data(),Save24::Meal.begin),"repair snapshot rejects previous schema length");
    pausedRepair=image;
    ++change.sequence;dispatch();
    Verify(!word(module.user) && read(false)==1,"second command restores initial state");
    const auto empty=[](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;};
    Verify(module.restore(module.user,image.data(),module.state_size,empty) &&
        word(module.user)==off && read(false)==0,"repair round trip without runtime handles");
    bindRepair("no");dispatch();
    Verify(read(false)==-1 && read(true)==-1 && word(module.user)==off,"disabled rules never mutate restored slots");
    bindRepair("yes");
    Verify(read(false)==0 && word(module.user)==off,"type rebinding preserves restored state");
    image[Save24::Motion.begin-1]^=1;
    Verify(!module.validate(module.user,image.data(),module.state_size) &&
        !module.restore(module.user,image.data(),module.state_size,empty) &&
        read(false)==1 && !word(module.user),"failed restore clears all live repair slots");
    image[Save24::Motion.begin-1]^=1;
    image[Save24::Repair.begin+3]=128;
    Verify(!module.validate(module.user,image.data(),module.state_size),"invalid house ID");
    ++change.sequence;dispatch();module.clear(module.user);
    Verify(!word(module.user) && read(false)==1,"scenario clear removes synchronized state");
    bindRepair(nullptr);
}
