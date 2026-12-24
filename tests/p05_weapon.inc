// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto originalReader=reader;
    auto oldActor=ops.actor;
    auto oldCandidate=ops.candidate;
    static int distance=0,reads=0,primary=300;
    static bool flying=false;
    static uint32_t flags=0;
    reader.read_pose=[](const YR_TechnoRefV1* t,int,YR_ObjectPoseV1* pose)->int32_t {
        pose->techno.type_index=t->id;pose->techno.strength=1;
        pose->center_x=distance;pose->flags=flying ? YR_POSE_AIRBORNE : 0;
        return YR_TECHNO_OK;
    };
    reader.read_condition=[](const YR_TechnoRefV1*,int,YR_ActorConditionV1* c)->int32_t {
        c->flags=flags;return YR_TECHNO_OK;
    };
    ops.actor=[](const YR_TechnoRefV1*,int slot,YR_BActorV1* a)->int32_t {
        a->strength=10;
        if(slot>=0){++reads;a->weapon=80+slot;a->range=slot ? 600 : primary;}
        return 1;
    };
    ops.candidate=[](int slot,int check,YR_BCandidateV1* w)->int32_t {
        if(slot!=1 || check) return 0;
        w->weapon=81;w->maximum_range=700;return 1;
    };
    YR_BEventV1 d{sizeof(d),YR_B_WEAPON};
    d.actor={19,53,72,YR_TECHNO_UNIT};
    d.target={19,54,73,YR_TECHNO_UNIT};
    auto choose=[&](int at) {
        distance=at;d.position.x=at;answer.value=-101;
        auto cb=d.stage==YR_B_WEAPON ? p05Techno : p05Point;
        const int code=cb ? cb(module.user,&d,&answer) : -1;
        return code==YR_B_SET ? answer.value : code==YR_B_PASS && answer.value==-101 ? -1 : -2;
    };
    auto bind=[&](const char* name){module.configure(module.user,&cfg,YR_TECHNO_UNIT,72,name);};
    bind("P05Choice");
    Verify(choose(256)==-1 && choose(257)==1 && choose(640)==1 && choose(641)==0,"N093 native fence and ranges");
    Verify(choose(769)==2,"N093 unit fallback");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,73,"P05Boat");
    Verify(choose(769)==3,"N093 naval priority");
    flying=true;
    Verify(choose(512)==10 && choose(513)==4,"N093 distinct AA list and air type");
    flags=YR_CONDITION_EMP;
    Verify(choose(512)==6,"N093 EMP before range");
    flags|=YR_CONDITION_CLOAKED;
    Verify(choose(512)==7,"N093 cloak before EMP");
    flying=false;flags=0;
    d.target.kind=YR_TECHNO_BUILDING;
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,73,"P05Defense");
    Verify(choose(1024)==9,"N093 defense overrides building");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,73,"P05Off");
    Verify(choose(1024)==8,"N093 remove defense on rebind");
    d.target.generation=20;
    Verify(choose(256)==-1,"N093 old target");
    d.target={};d.stage=YR_B_WEAPON_POINT;
    Verify(choose(512)==1 && choose(900)==-1 && !reads,"N093 ground override without slot enumeration");
    bind("P05Dynamic");
    Verify(choose(512)==-1,"N093 TechnoOnly default");
    d.stage=YR_B_WEAPON;d.target={19,54,73,YR_TECHNO_INFANTRY};
    Verify(choose(400)==1 && reads==2,"N093 current slot range");
    primary=500;
    Verify(choose(400)==0 && reads==3,"N093 promotion changes first match");
    reader.struct_size=offsetof(YR_TechnoReaderV1,read_pose);
    Verify(choose(400)==-1,"N093 short reader");
    reader.struct_size=sizeof(reader);
    bind("P05Modifiers");
    const auto opsSize=ops.struct_size;
    ops.struct_size=sizeof(ops);
    Verify(choose(700)==1 && choose(701)==-1,"N093 live modifier probe");
    ops.struct_size=offsetof(YR_BOperationsV1,candidate);
    Verify(choose(660)==-1,"N093 no candidate prefix");
    ops.struct_size=opsSize;
    bind("P05Off");
    Verify(choose(400)==-1,"N093 removed on type rebind");
    ops.actor=oldActor;ops.candidate=oldCandidate;reader=originalReader;
}
