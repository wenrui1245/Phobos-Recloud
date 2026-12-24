// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto bind=[&](int kind,const char* type) {
        p05CrushCalls=0;module.configure(module.user,&cfg,kind,77,type);
    };
    const auto& r=p05Crush;
    bind(YR_TECHNO_UNIT,"P05Crush");
    Verify(p05CrushCalls==1 && r.motion.struct_size==sizeof(r) && r.attack[0]==3 &&
        r.attack[1]==7 && r.attack[2]==7 && !r.resistance[0] && !r.resistance[1] &&
        r.resistance[2]==9,"F001 rank inheritance and map");
    Verify(r.motion.flags==(YR_CRUSH_LEVELS|YR_CRUSH_OVERLAY|YR_CRUSH_CUSTOM_STEP) &&
        r.motion.step==-.1f && r.motion.extra==.03f && r.motion.cap==.4,
        "F157 independent tilt and invalid map");
    YR_BEventV1 f{sizeof(f),YR_B_DEATH_GATE};
    f.kind=YR_B_DEATH_CRUSHED;f.actor={19,103,74,YR_TECHNO_UNIT};f.owner={2,41,19};
    f.type_index=77;
    auto fire=[&] {
        YR_BReplyV1 reply{sizeof(reply),-8};
        const int rc=extrasHooks[3] ? extrasHooks[3](module.user,&f,&reply) : -1;
        Verify((rc==YR_B_PASS && reply.value==-8) || (rc==YR_B_SET && reply.value==1),
            "X037 death response");
        return rc==YR_B_SET;
    };
    Verify(fire(),"X037 crushed victim fires");
    f.current=1;Verify(!fire(),"X037 preserve prior decision");f.current=0;
    f.actor.generation=20;Verify(!fire(),"X037 wrong generation");f.actor.generation=19;
    --f.struct_size;Verify(!fire(),"X037 truncated");++f.struct_size;
    bind(YR_TECHNO_UNIT,"T");
    Verify(!fire(),"X037 rebind clears victim");
    Verify(r.motion.flags==(YR_CRUSH_LEVELS|YR_CRUSH_OVERLAY|YR_CRUSH_VEHICLE|YR_CRUSH_SKIP) &&
        r.motion.extra==.02f && r.motion.cap==.4,"F157 defaults and native locomotor step");
    Verify(r.attack[2]==-1 && r.resistance[2]==12 && r.wall==8 && r.crusher==5 &&
        r.omni==10,"F001 live capability and wall");
    bind(YR_TECHNO_INFANTRY,"P05Deployed");
    Verify(r.motion.flags==(YR_CRUSH_LEVELS|YR_CRUSH_NATIVE_MOTION) && r.resistance[2]==2 &&
        r.deployed[0]==12 && r.deployed[1]==7 && r.deployed[2]==7,"F001 deployed resistance");
    bind(YR_TECHNO_BUILDING,"T");
    Verify(r.resistance[0]==12 && r.resistance[2]==12,"F001 building inherits resistant");
    p05ShortCrush=true;
    bind(YR_TECHNO_UNIT,"P05Crush");
    Verify(p05CrushCalls==2 && r.motion.struct_size==sizeof(YR_CrushV1) &&
        r.motion.flags==(YR_CRUSH_OVERLAY|YR_CRUSH_CUSTOM_STEP),"F157 motion prefix fallback");
    bind(YR_TECHNO_INFANTRY,"P05Deployed");
    Verify(p05CrushCalls==1,"F001 never send infantry motion");
    p05ShortCrush=false;
    const auto old=actions.crush;
    actions.crush=nullptr;bind(YR_TECHNO_UNIT,"T");
    Verify(!p05CrushCalls,"F001 optional service");
    actions.crush=old;
}
