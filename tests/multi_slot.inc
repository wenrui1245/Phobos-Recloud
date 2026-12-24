// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto oldCandidate=ops.candidate;
    static int probes=0;
    static bool airborne=false;
    static int suitable=2;
    ops.candidate=[](int slot,int check,YR_BCandidateV1* out)->int32_t {
        Verify(slot>=0 && slot<4 && check==0 && out->struct_size==sizeof(*out),"N100 live prefix only");
        ++probes;
        out->weapon=80;out->warhead=90;out->has_ammo=out->anti_air=out->anti_ground=1;
        out->can_fire=slot>=suitable;out->never_use=slot==1;
        out->versus=1.;out->target_air=airborne;
        return 1;
    };
    YR_BEventV1 q{sizeof(q),YR_B_WEAPON};
    q.actor={19,1,100,YR_TECHNO_UNIT};q.target={19,2,110,YR_TECHNO_UNIT};q.owner={1,0,19};
    q.original=q.current=-1;
    const auto bindSlots=[&](const char* id){module.configure(module.user,&cfg,YR_TECHNO_UNIT,100,id);};
    auto choose=[&] {
        probes=0;
        YR_BReplyV1 result{sizeof(result)};
        return p05Techno(module.user,&q,&result)==YR_B_SET ? result.value:-1;
    };
    bindSlots("P06Slot");
    Verify(p05Techno && choose()==2 && probes==3,"N100 first eligible");
    suitable=0;
    Verify(choose()==0 && probes==1,"N100 stop early");
    airborne=true;
    Verify(choose()==2 && probes==3,"N100 explicit secondary priority");
    suitable=4;
    Verify(choose()==-1 && probes==4,"N100 SelectCount cap");
    auto oldSize=ops.struct_size;
    ops.struct_size=offsetof(YR_BOperationsV1,candidate);
    Verify(choose()==-1 && !probes,"N100 truncated operations");
    ops.struct_size=oldSize;
    auto secondary=[&](int slot) {
        auto e=q;e.stage=YR_B_SPECIAL_RULE;e.kind=21;e.instance=e.actor.id;e.type_index=100;
        e.data.scene.frame=slot;e.data.scene.resource=80;
        YR_BReplyV1 result{sizeof(result)};
        return air[11](module.user,&e,&result)==YR_B_SET ? result.value:-1;
    };
    Verify(secondary(1)==0 && secondary(2)==1 && secondary(4)==1 && secondary(7)==-1,"N100 zero based mask survives malformed override");
    bindSlots("P06SlotForce");
    Verify(choose()==5 && !probes,"N093 explicit slot remains outside N100 prefix");
    bindSlots("P06SlotGat");
    Verify(choose()==-1 && !probes && secondary(1)==1 && secondary(2)==0,"N100 gattling parity");
    bindSlots("SlotOff");
    Verify(choose()==-1 && !probes && secondary(1)==-1,"N100 rebind off");
    ops.candidate=oldCandidate;
}
