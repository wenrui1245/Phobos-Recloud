// SPDX-License-Identifier: GPL-3.0-or-later
{
    static const char* mapOption{};
    static int readCount{};
    YR_SidebarConfigV2 config{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t cap)->int32_t {
        if (strcmp(section,"General") || strcmp(key,"Temporal.KillPoweredAnim")) return 0;
        ++readCount;
        const char* v=layer==YR_INI_RULES ? "yes" : layer==YR_INI_MAP ? mapOption : nullptr;
        return v ? std::snprintf(buf,cap,"%s",v) : 0;
    },nullptr};
    YR_BEventV1 e{sizeof(e)};
    e.stage=YR_B_SPECIAL_RULE;e.kind=6;e.actor={19,43,8,YR_TECHNO_BUILDING};
    e.type_index=5;e.instance=8;e.owner={1,51,19};e.data.scene.frame=0;
    const auto ask=[&](bool disable) {
        YR_BReplyV1 r{sizeof(r)};r.value=1;
        Verify(air[11](module.user,&e,&r)==(disable ? YR_B_SET : YR_B_PASS) &&
            r.value==int(!disable),"F004 only skip powered animation pause");
    };
    module.configure(module.user,nullptr,0,-1,nullptr);ask(false);
    mapOption="no";readCount=0;
    module.configure(module.user,&config,YR_TECHNO_INFANTRY,0,"E1");
    module.configure(module.user,&config,YR_TECHNO_BUILDING,5,"B");
    ask(true);e.data.scene.frame=3;ask(true);
    e.owner.generation=20;ask(false);e.owner.generation=19;
    e.instance=7;ask(false);e.instance=8;
    e.actor.kind=YR_TECHNO_UNIT;ask(false);e.actor.kind=YR_TECHNO_BUILDING;
    Verify(readCount==2,"F004 read each layer once per session");
    module.configure(module.user,nullptr,0,-1,nullptr);ask(false);
    mapOption="bad";
    module.configure(module.user,&config,YR_TECHNO_BUILDING,5,"B");
    ask(false);
    mapOption=nullptr;
}
