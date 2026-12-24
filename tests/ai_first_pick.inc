// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 e{sizeof(e)};
    e.owner={0,8,19};e.stage=YR_B_ECONOMY;e.type_index=e.instance=-1;
    const auto permit=[&](int kind) {
        e.kind=kind;
        YR_BReplyV1 r{sizeof(r),-7};
        const int code=air[46](module.user,&e,&r);
        Verify((code==YR_B_PASS && r.value==-7) || (code==YR_B_SET && r.value==1),
            "house decisions do not leak writes");
        return code==YR_B_SET;
    };
    Verify(permit(YR_B_ECON_FIRST_ALLY) && permit(YR_B_ECON_DROP_NODE),"default initial ally and campaign node");
    e.current=1;Verify(!permit(YR_B_ECON_FIRST_ALLY),"preserve prior choice");e.current=0;
    e.original=1;Verify(!permit(YR_B_ECON_DROP_NODE),"unexpected input");e.original=0;
    e.owner.generation=0;Verify(!permit(YR_B_ECON_DROP_NODE),"no active house");e.owner.generation=19;
    --e.struct_size;Verify(!permit(YR_B_ECON_FIRST_ALLY),"short event");++e.struct_size;
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(!permit(YR_B_ECON_FIRST_ALLY) && !permit(YR_B_ECON_DROP_NODE),"no config");
    YR_SidebarConfigV2 disabled{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t n)->int32_t {
        if (strcmp(section,"General") || strcmp(key,"AIAngerOnAlly")) return 0;
        return std::snprintf(buf,n,"%s",layer==YR_INI_MAP ? "no":"yes");
    }};
    module.configure(module.user,&disabled,YR_TECHNO_INFANTRY,2,"First");
    Verify(!permit(YR_B_ECON_FIRST_ALLY) && permit(YR_B_ECON_DROP_NODE),"ally opt-out independent of campaign failures");
    e.type_index=1;e.instance=2;e.original=e.current=1;
    Verify(!permit(YR_B_ECON_ANGER),"ordinary allied anger still native");
}
