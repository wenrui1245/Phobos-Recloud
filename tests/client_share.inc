// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct Layer {const char* rules;const char* map;} layer{};
    YR_SidebarConfigV2 subject{"",&layer,[](void* data,uint32_t source,const char* section,
        const char* key,char* dest,uint32_t size)->int32_t {
        if (strcmp(section,"General") || strcmp(key,"AllyShareControl")) return 0;
        const auto& v=*static_cast<const Layer*>(data);
        const auto text=source==YR_INI_RULES ? v.rules : source==YR_INI_MAP ? v.map : nullptr;
        return text ? std::snprintf(dest,size,"%s",text) : 0;
    },nullptr};
    const auto bind=[&](Layer next) {
        layer=next;
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&subject,YR_TECHNO_UNIT,2,"A");
    };
    YR_BEventV1 q{sizeof(q),YR_B_ECONOMY};
    q.kind=YR_B_ECON_SHARE;q.type_index=-1;q.instance=31;
    q.owner={0,11,19};q.actor={19,81,208,YR_TECHNO_INFANTRY};
    const auto grant=[&] {
        YR_BReplyV1 out{sizeof(out)};
        return air[46](module.user,&q,&out)==YR_B_SET ? out.value : -1;
    };
    bind({});
    Verify(grant()==-1,"ally control opt-in only");
    bind({"yes","no"});
    Verify(grant()==-1,"map may deny ally control");
    bind({"no","yes"});
    const auto before=word(module.user);
    Verify(grant()==1,"permitted infantry, issuer slot and no type index");
    q.actor.kind=YR_TECHNO_UNIT;Verify(grant()==1,"unit");
    q.actor.kind=YR_TECHNO_AIRCRAFT;Verify(grant()==1,"aircraft");
    q.actor.kind=YR_TECHNO_BUILDING;Verify(grant()==-1,"building not foot");
    q.actor.kind=YR_TECHNO_UNIT;q.actor.generation=18;Verify(grant()==-1,"stale actor");
    q.actor.generation=19;q.actor.registration=0;Verify(grant()==-1,"retired actor");
    q.actor.registration=81;q.owner.id=0;Verify(grant()==-1,"unresolved owner");
    q.owner.id=11;q.instance=0;Verify(grant()==-1,"self commands stay native");
    q.instance=-1;Verify(grant()==-1,"no sender");
    q.instance=32;Verify(grant()==-1,"out of range sender");
    q.instance=1;q.current=1;Verify(grant()==-1,"preserve existing reduction");
    q.current=0;q.kind=YR_B_ECON_RESCAN;Verify(grant()==-1,"other policies still require type");
    q.kind=YR_B_ECON_SHARE;
    Verify(grant()==1 && before==word(module.user),"fresh preview and execution queries have no side effects");
    bind({"invalid",nullptr});Verify(grant()==-1,"bad rules retain native denial");
    bind({"true",nullptr});Verify(grant()==1,"rules only");
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(grant()==-1,"scenario rebind revokes prior grant");
}
