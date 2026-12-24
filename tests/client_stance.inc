// SPDX-License-Identifier: GPL-3.0-or-later
{
    using Policy=PhobosClient::Stance;
    Policy::Selection group;
    group.observe(false,false);
    Verify(group.desired()==-1,"no eligible subjects");
    group.observe(true,true);
    Verify(group.desired()==0,"all enabled switch off");
    group.observe(true,false);
    Verify(group.desired()==1,"mixed group switches on, no per-unit inversion");
    Verify(Policy::eligible(true,-1,false,true,false,false,true,false,true) &&
        !Policy::eligible(true,-1,true,false,true,false,true,false,true) &&
        !Policy::eligible(true,-1,true,false,false,true,true,false,true) &&
        Policy::eligible(true,1,false,false,true,false,true,false,true) &&
        !Policy::eligible(true,1,true,false,false,false,true,true,true) &&
        !Policy::eligible(true,1,true,false,false,false,true,false,false) &&
        !Policy::eligible(false,1,true,false,false,false,true,false,true),
        "open topped, specialist/EMP defaults, opt-in, berserk, control, global");
    Verify(Policy::change(1,3,Policy::CeaseFire,1)==2 && Policy::change(2,3,Policy::Aggressive,1)==1 &&
        Policy::change(1,2,Policy::CeaseFire,1)==3 && Policy::change(2,1,Policy::CeaseFire,0)==2,
        "only editable stances can be displaced");
    const auto oldRead=reader.read;
    const auto oldActor=ops.actor;
    static int mode{},calls{};
    mode=calls=0;
    reader.read=[](const YR_TechnoRefV1* actor,int,YR_TechnoSnapshotV1* data)->int32_t {
        ++calls;
        if (actor->generation!=19 || mode==1) return YR_TECHNO_EXPIRED;
        *data={mode==2?8:7,mode==3?20:17,50,0};
        return YR_TECHNO_OK;
    };
    const auto fullOps=ops.struct_size;
    ops.actor=[](const YR_TechnoRefV1*,int slot,YR_BActorV1* b)->int32_t {
        Verify(slot==-1 && b->struct_size==sizeof(YR_BActorStateV1),"stance uses no weapon slot");
        auto& actor=*reinterpret_cast<YR_BActorStateV1*>(b);
        b->owner={1,17,19};actor.active=1;actor.transported=mode==4;
        if (mode==5) b->struct_size=sizeof(*b);
        return 1;
    };
    struct Rule {const char* map;} rule{};
    YR_SidebarConfigV2 choices{"",&rule,[](void* data,uint32_t layer,const char*,const char* name,
        char* dest,uint32_t cap)->int32_t {
        if (strcmp(name,"CeaseFireStance")) return 0;
        const auto text=layer==YR_INI_RULES ? "yes" : layer==YR_INI_MAP ?
            static_cast<Rule*>(data)->map : nullptr;
        return text ? std::snprintf(dest,cap,"%s",text) : 0;
    },nullptr};
    const auto before=word(module.user);
    YR_BEventV1 q{sizeof(q),YR_B_STANCE};
    q.owner={1,17,19};q.actor={19,60,51,YR_TECHNO_UNIT};q.original=q.current=1;
    const auto checkPolicy=[&](int kind) {
        q.kind=kind;
        YR_BReplyV1 out{sizeof(out)};
        return stanceQuery(module.user,&q,&out)==YR_B_SET ? out.value : -1;
    };
    Verify(stanceQuery && checkPolicy(YR_B_STANCE_SCAN)==-1 && !calls,"empty stance bypasses reader");
    module.configure(module.user,&choices,YR_TECHNO_UNIT,7,"A");
    Verify(checkPolicy(YR_B_STANCE_SCAN)==0 && checkPolicy(YR_B_STANCE_RETALIATE)==0 &&
        checkPolicy(YR_B_STANCE_STRUCTURE)==-1,"static cease fire suppresses automatic scans and retaliation only");
    mode=1;Verify(checkPolicy(YR_B_STANCE_SCAN)==-1,"retired");
    mode=2;Verify(checkPolicy(YR_B_STANCE_SCAN)==-1,"in place conversion");
    mode=3;Verify(checkPolicy(YR_B_STANCE_SCAN)==-1,"owner mismatch");
    mode=4;Verify(checkPolicy(YR_B_STANCE_SCAN)==-1,"do not impose passenger stance");
    mode=5;Verify(checkPolicy(YR_B_STANCE_SCAN)==-1,"short actor state");
    mode=0;ops.struct_size=offsetof(YR_BOperationsV1,actor);
    Verify(checkPolicy(YR_B_STANCE_SCAN)==-1,"short operation table");
    ops.struct_size=fullOps;
    q.actor.kind=YR_TECHNO_BUILDING;
    Verify(checkPolicy(YR_B_STANCE_SCAN)==-1,"same type number other category");
    module.configure(module.user,&choices,YR_TECHNO_BUILDING,7,"B");
    Verify(checkPolicy(YR_B_STANCE_SCAN)==0,"building default");
    rule.map="no";module.configure(module.user,&choices,YR_TECHNO_BUILDING,7,"B");
    Verify(checkPolicy(YR_B_STANCE_SCAN)==-1,"map override replaces type");
    module.configure(module.user,nullptr,0,-1,nullptr);
    q.actor.kind=YR_TECHNO_UNIT;
    Verify(checkPolicy(YR_B_STANCE_SCAN)==-1 && word(module.user)==before,"clear stance and no private actor state");
    reader.read=oldRead;ops.actor=oldActor;
}
