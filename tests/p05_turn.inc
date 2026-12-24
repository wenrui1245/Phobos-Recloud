// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 f{sizeof(f),YR_B_ROTATION};
    f.actor={19,102,79,YR_TECHNO_UNIT};f.instance=79;f.type_index=79;
    f.owner={2,41,19};f.kind=3;f.data.scene.flags=1;f.data.scene.layer=1;
    const auto oldActor=ops.actor;
    static int chosen=80;
    ops.actor=[](const YR_TechnoRefV1*,int slot,YR_BActorV1* a)->int32_t {
        if(slot!=1 || a->struct_size<sizeof(*a)) return 0;
        a->struct_size=sizeof(*a);a->strength=100;a->weapon=chosen;return 1;
    };
    const auto track=[&] {
        YR_BReplyV1 r{sizeof(r),-8};
        int rc=clocks[6] ? clocks[6](module.user,&f,&r) : -1;
        Verify((rc==YR_B_PASS && r.value==-8) || (rc==YR_B_SET && r.value==1),"F165 valid rearm response");
        return rc==YR_B_SET;
    };
    p05OmniCalls=0;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,79,"P05Track");
    Verify(p05OmniCalls==1 && p05OmniWeapon==1 &&
        p05OmniFlags==(YR_OMNI_BODY|YR_OMNI_REARM|YR_OMNI_TURRET),"N179 per weapon and rearm");
    Verify(track(),"F165 stationary no turret");
    f.data.scene.flags=3;Verify(!track(),"F165 equipped turret");
    f.data.scene.flags=5;Verify(!track(),"F165 spinning");
    f.data.scene.flags=0;Verify(!track(),"F165 target lost");f.data.scene.flags=1;
    chosen=81;Verify(!track(),"N179 no double turn");
    chosen=80;ops.actor=nullptr;Verify(!track(),"F165 short operations");ops.actor=oldActor;
    --f.struct_size;Verify(!track(),"F165 short event");++f.struct_size;
    p05OmniCalls=0;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,79,"T");
    Verify(!track() && p05OmniCalls==1 && p05OmniFlags==(YR_OMNI_BODY|YR_OMNI_TURRET),
        "N179 removing track drops rearm only");
    const auto oldOmni=actions.omni_aim;
    actions.omni_aim=nullptr;p05OmniCalls=0;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,79,"T");
    Verify(!p05OmniCalls,"N179 missing service");
    actions.omni_aim=oldOmni;
}
