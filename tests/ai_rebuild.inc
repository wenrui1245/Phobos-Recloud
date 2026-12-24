// SPDX-License-Identifier: GPL-3.0-or-later
{
    bool customized=true;
    YR_SidebarConfigV2 plan{"",&customized,[](void* ctx,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t n)->int32_t {
        if (!*static_cast<bool*>(ctx)) return 0;
        if (layer==YR_INI_RULES) {
            if (!strcmp(section,"General") && !strcmp(key,"AIAllToHunt")) return std::snprintf(buf,n,"no");
            if (!strcmp(section,"AI") && (!strcmp(key,"AI.BasePlan.Rebuild") ||
                !strcmp(key,"AISetBaseCenter"))) return std::snprintf(buf,n,"no");
        }
        if (layer==YR_INI_MAP && !strcmp(section,"Exception") && !strcmp(key,"AI.BasePlan.Rebuild"))
            return std::snprintf(buf,n,"yes");
        return 0;
    }};
    module.configure(module.user,nullptr,0,-1,nullptr);
    const auto bind=[&](const char* id){module.configure(module.user,&plan,YR_TECHNO_BUILDING,33,id);};
    YR_BEventV1 ev{sizeof(ev)};
    ev.owner={1,2,19};ev.stage=YR_B_NODE;ev.type_index=-1;ev.original=ev.current=1;
    auto& p=ev.data.plan;
    p.node=3;p.candidate=33;p.kind=YR_TECHNO_BUILDING;
    const auto changes=[&](YR_BCallbackV1 cb) {
        YR_BReplyV1 r{sizeof(r),ev.original};
        const auto code=cb(module.user,&ev,&r);
        Verify((code==YR_B_SET && r.value==1-ev.original) ||
            (code==YR_B_PASS && r.value==ev.original),"preserve prior policy or change once");
        return code==YR_B_SET;
    };
    bind("NoRebuild");
    Verify(nodePolicy && upgradePolicy && !changes(nodePolicy),"initial build remains legal");
    p.reserved=1;
    Verify(changes(nodePolicy),"campaign preplaced node");
    p.mode=3;
    Verify(changes(nodePolicy),"noncampaign placed node");
    p.candidate=-1;Verify(!changes(nodePolicy),"negative base instruction");p.candidate=33;
    p.kind=YR_TECHNO_UNIT;Verify(!changes(nodePolicy),"not building");p.kind=YR_TECHNO_BUILDING;
    bind("Exception");
    Verify(!changes(nodePolicy),"map building can rebuild");
    bind("NoRebuild");
    ev.stage=YR_B_UPGRADE_NODE;ev.type_index=33;ev.current=ev.original=0;
    Verify(!changes(upgradePolicy),"already completed");
    p.reserved=0;
    Verify(changes(upgradePolicy),"successful upgrade marks exact node once");
    ev.type_index=32;Verify(!changes(upgradePolicy),"different upgrade");
    ev.stage=YR_B_ECONOMY;ev.kind=YR_B_ECON_KEEP_CENTER;ev.type_index=-1;
    ev.actor={19,234,33,YR_TECHNO_BUILDING};
    Verify(changes(air[46]),"keep center after additional yard");
    ev.actor.generation=20;Verify(!changes(air[46]),"expired yard");
    ev.actor={};ev.kind=YR_B_ECON_HUNT;ev.current=ev.original=1;
    Verify(changes(air[46]),"independent hunt switch without type");
    ev.owner.generation=0;Verify(!changes(air[46]),"invalid house");ev.owner.generation=19;
    customized=false;
    module.configure(module.user,nullptr,0,-1,nullptr);
    bind("NoRebuild");
    Verify(!changes(air[46]),"hunt default restored");
    ev.stage=YR_B_NODE;p.reserved=1;
    Verify(!changes(nodePolicy),"rebuild defaults restored");
}
