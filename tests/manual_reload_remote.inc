// SPDX-License-Identifier: GPL-3.0-or-later
{
    // Exercise the same synchronized command without touching any keyboard
    // bindings. UI_OPTION is optional and cannot gate dispatch or save data.
    const auto identity=module.config;
    sync.submit_selection=postReload;
    const auto probeReload=[&](bool hide,const std::vector<uint8_t>* prior) {
        noRepairHud=hide;
        registrations=0;
        Verify(!hooks->connect(state,&registry) && bool(ui)!=hide && reloadKey &&
            module.config==identity && (module.event_mask&4u),"U034 same selection channel across UI refusal");
        module.clear(module.user);
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,109,"ReloadA");
        if (prior) {
            Verify(prior->size()==module.state_size && module.validate(module.user,prior->data(),module.state_size) &&
                module.restore(module.user,prior->data(),module.state_size,
                    [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;}),
                "N109 rebind accepts remote state from the other UI mode");
        }
        YR_SyncNoticeV1 wire{{sizeof(wire),3,56,0,nullptr},1,17,1,55,{19,44,109,YR_TECHNO_INFANTRY}};
        magazine={sizeof(magazine),wire.selected,{},{1,17,19},{700,30,0},56,109,2,4,32,10,0,0};
        reads=wroteAmmo=explosions=reloadMutation=0;
        const auto posted=queuedReload;
        module.dispatch(module.user,37,&wire.base);
        Verify(reads==2 && wroteAmmo==1 && explosions==1 && queuedReload==posted &&
            lastFlags==(YR_B_RESET_REARM|YR_B_START_RELOAD),"X118 remote reload once regardless of local UI");
        ++wire.sequence;
        magazine.owner.id=18;
        module.dispatch(module.user,37,&wire.base);
        Verify(reads==3 && wroteAmmo==1 && explosions==1,"N109 stale selection rejected after capture");
        std::vector<uint8_t> result(module.state_size);
        Verify(module.save(module.user,result.data(),module.state_size) &&
            (!prior || result==*prior),"N109 remote reload keeps identical module bytes");
        hooks->disconnect(state);
        Verify(!ui,"U034 no UI handle after disconnect");
        return result;
    };
    const auto withUI=probeReload(false,nullptr);
    const auto withoutUI=probeReload(true,&withUI);
    probeReload(false,&withoutUI);
}
