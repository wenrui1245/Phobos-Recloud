// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto saved=actions.firing_ports;
    static int copies;
    copies=0;
    actions.firing_ports=[](const YR_FiringPortV1* v,uint32_t n,uint32_t flags)->int32_t {
        Verify(flags==(YR_PORT_ON_BODY|YR_PORT_VEHICLES) && n==3 && v[0].slot==0 && !v[0].forward &&
            v[1].slot==5 && v[1].lateral==-9 && v[2].slot==6 && v[2].forward==-32768 && v[2].height==32767,
            "sparse ports stop at first extension gap");
        ++copies;return 1;
    };
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,57,"FLHUNIT");
    Verify(copies==1,"bind port table once");
    actions.firing_ports=saved;
    YR_BEventV1 ev{sizeof(ev)};ev.stage=YR_B_MUZZLE;ev.actor={19,71,57,YR_TECHNO_INFANTRY};
    auto& v=ev.data.scene;v={};v.palette=2;
    auto axis=[&](int axis) {
        ev.kind=axis;YR_BReplyV1 r{sizeof(r)};
        return flhHooks[0](module.user,&ev,&r)==YR_B_SET ? r.value : INT_MIN;
    };
    Verify(axis(0)==2 && axis(1)==5 && axis(2)==-2 && axis(3)==10,"elite burst override");
    v.frame=1;
    Verify(axis(0)==2 && axis(2)==-3,"explicit odd burst preserves lateral sign");
    v.flags=1;
    Verify(axis(0)==1 && axis(1)==-6 && axis(2)==12,"bad prone burst falls back to simple mirrored offset");
    v.frame=0;
    Verify(axis(0)==2 && axis(1)==3,"prone burst normal to elite fallback");
    v.flags=3;
    Verify(axis(0)==1 && axis(1)==5,"deployed takes precedence");
    ev.actor.generation=18;
    Verify(axis(0)==INT_MIN,"expired shooter");
    ev.actor={19,71,57,YR_TECHNO_UNIT};
    Verify(axis(0)==INT_MIN,"same slot another type");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,57,"FLHMULTI");v.resource=3;
    Verify(axis(0)==2 && axis(3)==8,"numbered weapon");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,57,"EMPTY");
    Verify(axis(0)==INT_MIN,"type rebind clears table");
    ev.actor.kind=YR_TECHNO_INFANTRY;v.resource=126;v.flags=0;v.frame=0;v.palette=0;
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,57,"FLHLIMIT");
    Verify(axis(0)==2 && axis(1)==2,"explicit last numbered muzzle outside automatic selection");
    v.palette=2;
    Verify(axis(1)==-2 && axis(2)==-3,"elite numbered override");
    v.flags=1;
    Verify(axis(1)==15,"elite prone falls back to normal pose");
    v.flags=3;
    Verify(axis(1)==27 && axis(2)==-2,"numbered deployment precedes prone");
    v.frame=1;
    Verify(axis(0)==2 && axis(2)==-7,"elite odd burst carries its own sign");
    v.palette=0;
    // Mix stores FLH.Get() even for an elite-only slot. A zero burst
    // suppresses the ordinary muzzle fallback without leaking elite values.
    Verify(axis(0)==2 && axis(1)==0 && axis(2)==0 && axis(3)==0,"elite-only burst supplies zero to rookie");
    v.frame=2;
    Verify(axis(0)==INT_MIN,"missing both ranks ends burst");
    v.flags=0;v.resource=125;v.frame=4096;v.palette=2;
    Verify(axis(0)==2 && axis(1)==13 && axis(2)==-8 && axis(3)==23,"burst 4096 inherits normal FLH");
    v.frame=4098;
    Verify(axis(0)==INT_MIN,"burst after first gap is unreachable");
    v.resource=127;v.frame=0;v.flags=3;v.palette=0;
    Verify(axis(0)==INT_MIN,"reject slot past the host maximum");
    v.resource=0;v.flags=0;
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,57,"FLHZERO");
    Verify(axis(0)==INT_MIN,"zero numbered weapons cannot read a primary burst");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,57,"EMPTY");
}
