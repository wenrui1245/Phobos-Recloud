// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,109,"ReloadA");
    module.configure(module.user,&cfg,YR_TECHNO_AIRCRAFT,109,"ReloadB");
    YR_ParameterV1 param{sizeof(param),YR_PARAM_SEATED_RELOAD,{19,44,109,YR_TECHNO_INFANTRY},109};
    int val=-1;
    Verify(query(module.user,&param,&val) && val==1,"X028 checked rider");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,109,"ReloadB");
    Verify(!query(module.user,&param,&val),"X028 explicit transport rule independent");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,109,"ReloadA");
    hud.input_options(&local,"Phobos",&input,sizeof(input));
    YR_SyncInputV1 key{sizeof(key),74,0,55,1,17};
    Verify(reloadKey && module.event_mask==6,"U034 input enabled");
    queuedReload=wroteAmmo=explosions=reads=reloadMutation=0;
    reloadKey(module.user,&key);
    key.modifiers=256;reloadKey(module.user,&key);
    Verify(queuedReload==1 && !reads && !wroteAmmo,"U034 no local simulation");
    hud.input_options(nullptr,"Phobos",&input,sizeof(input));
    key.modifiers=0;reloadKey(module.user,&key);
    Verify(queuedReload==1,"U034 binding reset");
    YR_SyncNoticeV1 wire{{sizeof(wire),3,56,0,nullptr},1,17,1,55,param.actor};
    const auto run=[&](int rounds,int mutate=0) {
        reads=0;reloadMutation=mutate;
        magazine={sizeof(magazine),wire.selected,{},{1,17,19},{700,30,0},56,109,rounds,4,32,10,0,0};
        module.dispatch(module.user,37,&wire.base);
        ++wire.sequence;
    };
    --wire.base.struct_size;run(2);++wire.base.struct_size;
    Verify(!reads,"N109 short notice");
    wire.source_id=18;run(2);wire.source_id=17;
    run(0);run(4);
    Verify(!wroteAmmo && !explosions,"N109 capture, empty and full refused");
    run(1);
    Verify(wroteAmmo==1 && !explosions && lastFlags==(YR_B_RESET_REARM|YR_B_START_RELOAD),
        "N109 below threshold, reset and reload");
    run(2);
    Verify(wroteAmmo==2 && explosions==1 && reads==2,"X118 equal threshold sample twice");
    const auto priorAsset=ops.asset;
    ops.asset=[](uint64_t generation,int kind,const char* name,int)->int32_t {
        return generation==19 && kind==YR_TYPE_WARHEAD && name && !strcmp(name,"PulseWH") ? 7:-1;
    };
    run(2);
    ops.asset=priorAsset;
    Verify(wroteAmmo==2 && explosions==1 && reads==1,"X118 missing default projectile leaves magazine intact");
    run(2,1);run(2,2);run(2,3);run(2,4);
    Verify(wroteAmmo==2 && explosions==5 && reads==1,"N109 no write after change, loss or failed payload");
    const auto bytes=ops.struct_size;
    ops.struct_size=offsetof(YR_BOperationsV1,detonate);
    run(2);
    Verify(wroteAmmo==2 && explosions==5,"N109 short operations");
    ops.struct_size=bytes;
    wire.selected.kind=YR_TECHNO_AIRCRAFT;run(4);
    Verify(wroteAmmo==3 && lastFlags==0,"X118 full aircraft no instant reload");
    module.configure(module.user,&cfg,YR_TECHNO_AIRCRAFT,109,"NoArt");run(3);
    Verify(wroteAmmo==3,"N109 rebind clears policy");
}
