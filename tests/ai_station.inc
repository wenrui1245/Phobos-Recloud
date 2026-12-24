// SPDX-License-Identifier: GPL-3.0-or-later
{
    static int reads,live,result,owner;
    static uint32_t flags;
    reads=0;live=10;result=YR_TECHNO_OK;owner=2;flags=0;
    const auto savedRead=reader.read;
    reader.read=[](const YR_TechnoRefV1* ref,int type,YR_TechnoSnapshotV1* out)->int32_t {
        ++reads;
        Verify(ref->kind==YR_TECHNO_BUILDING && type==YR_TECHNO_ANY_TYPE,"station only");
        *out={ref->id-100,owner,live,flags};
        return result;
    };
    YR_SidebarConfigV2 plan{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t n)->int32_t {
        if (strcmp(key,"AI.AutoRepair")) return 0;
        if (layer==YR_INI_MAP && !strcmp(section,"Override")) return std::snprintf(buf,n,"yes");
        if (layer==YR_INI_RULES && strcmp(section,"Default")) return std::snprintf(buf,n,"no");
        return 0;
    }};
    YR_BEventV1 ev{sizeof(ev)};
    ev.stage=YR_B_ECONOMY;ev.kind=YR_B_ECON_STATION;ev.original=ev.current=1;
    ev.actor={19,199,34,YR_TECHNO_UNIT};ev.owner={1,2,19};ev.type_index=34;
    ev.target={19,200,135,YR_TECHNO_BUILDING};
    const auto blocked=[&] {
        YR_BReplyV1 r{sizeof(r),1};
        int code=air[46](module.user,&ev,&r);
        Verify((code==YR_B_SET && !r.value) || (code==YR_B_PASS && r.value==1),"veto or preserve");
        return code==YR_B_SET;
    };
    const auto bind=[&](int i,const char* name) {
        module.configure(module.user,&plan,YR_TECHNO_BUILDING,i,name);
    };
    module.configure(module.user,&plan,YR_TECHNO_UNIT,34,"Closed");
    bind(35,"Default");
    Verify(!blocked() && !reads,"no station lookup for defaults or vehicle keys");
    bind(35,"Closed");
    Verify(blocked() && reads==1,"reject nearest building by snapshot type");
    ev.target.id=136;
    Verify(!blocked(),"continue to allowed dock");
    bind(36,"Closed");
    Verify(blocked(),"all facilities excluded");
    bind(36,"Override");
    Verify(!blocked(),"map override removes veto");
    ev.target.id=135;
    owner=3;Verify(!blocked(),"captured dock");owner=2;
    flags=YR_TECHNO_IN_LIMBO;Verify(!blocked(),"limbo dock");flags=0;
    live=0;Verify(!blocked(),"removed dock");live=10;
    result=YR_TECHNO_EXPIRED;Verify(!blocked(),"retired station handle");result=YR_TECHNO_OK;
    const auto count=reads;
    ev.target.generation=20;Verify(!blocked(),"different world");ev.target.generation=19;
    ev.actor.kind=YR_TECHNO_INFANTRY;Verify(!blocked(),"wrong caller");ev.actor.kind=YR_TECHNO_UNIT;
    ev.current=0;Verify(!blocked(),"prior veto");ev.current=1;
    ev.kind=YR_B_ECON_ANGER;Verify(!blocked(),"do not alter combat anger");ev.kind=YR_B_ECON_STATION;
    --ev.struct_size;Verify(!blocked() && reads==count,"short event and invalid inputs do not resolve");++ev.struct_size;
    Verify(blocked(),"valid replacement after expiry");
    module.configure(module.user,nullptr,0,-1,nullptr);
    bind(36,"Closed");
    Verify(!blocked(),"scenario reset removes old station rules");
    reader.read=savedRead;
}
