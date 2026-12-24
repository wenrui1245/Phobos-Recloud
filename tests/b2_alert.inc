// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,49,"Notice");
    YR_BEventV1 e{sizeof(e)};
    e.actor={19,12,34,YR_TECHNO_UNIT};e.owner={2,45,19};
    e.type_index=49;e.instance=34;e.tick=10;e.stage=YR_B_ALERT_PREVIEW;
    auto& hit=e.data.alert;
    hit.warhead=90;hit.damage=1;hit.in_playfield=1;hit.feedback=0;hit.attack=4;hit.spawned=1;
    YR_BReplyV1 out{sizeof(out)};
    auto alert=[&]{return previewAlert(module.user,&e,&out)==YR_B_SET ? out.value : -1;};
    hit.onscreen=1;Verify(previewAlert && alert()==-1,"ignore in viewport");
    hit.onscreen=0;hit.allied=1;Verify(alert()==-1,"suppress allied source");
    hit.allied=0;
    Verify(alert()==3 && !out.dx && alert()==-1,"explicit override, feedback first, one alert");
    hit.feedback=-1;e.tick=159;Verify(alert()==-1,"alert cooldown");
    ++e.tick;Verify(alert()==3 && out.dx==4,"attack voice at expiry");
    e.owner={1,44,19};hit.attack=-1;
    Verify(alert()==5 && !strcmp(out.palette_file,"EVA_Custom"),"separate local player and EVA");
    e.tick=310;hit.warhead=91;hit.malicious=1;Verify(alert()==-1,"nonprovocative");
    hit.warhead=92;e.actor.kind=YR_TECHNO_BUILDING;hit.spawned=0;hit.building=1;
    Verify(alert()==-1,"ordinary building");
    e.kind=1;Verify(alert()==5 && !strcmp(out.palette_file,"EVA_UnitsInCombat"),"vehicle building");
    // Alerts are local presentation. Only a live owner consumes a slot;
    // both successful and failed loads must discard the old cooldown.
    std::vector<uint8_t> beforeAlert(module.state_size),afterAlert(module.state_size);
    auto noLive=[](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t {return 0;};
    Verify(module.save(module.user,beforeAlert.data(),module.state_size) &&
        module.validate(module.user,beforeAlert.data(),module.state_size),"alert image before restore");
    Verify(alert()==-1 && module.restore(module.user,beforeAlert.data(),module.state_size,noLive) &&
        alert()==5 && alert()==-1,"successful restore drops local cooldown only once");
    Verify(!module.restore(module.user,beforeAlert.data(),module.state_size-1,noLive) &&
        alert()==5 && alert()==-1,"rejected image drops local cooldown");
    e.owner.id=46;
    Verify(alert()==5 && alert()==-1,"same player slot with new house ID");
    e.tick=9;
    Verify(alert()==5 && alert()==-1,"rewinding the local clock cannot strand the alert timer");
    e.tick=200;
    e.instance=e.actor.id=0;
    Verify(alert()==-1,"retired actor ID cannot start alert cooldown");
    e.instance=e.actor.id=34;
    Verify(alert()==5 && alert()==-1,"invalid preview leaves the eligible frame available");
    e.owner.id=0;
    Verify(alert()==-1,"invalid player ID cannot consume alert slot");
    Verify(module.save(module.user,afterAlert.data(),module.state_size) && beforeAlert==afterAlert,
        "local alerts never change the simulation save image");
    e.stage=YR_B_ALERT;e.tick=500;
    Verify(alert()==-1 && !word(module.user),"no second timing or digest writes");
}
