// SPDX-License-Identifier: GPL-3.0-or-later
{
    using YRpp::Ini::Result;
    const char* local=" no, yes, 0 ";
    YR_SidebarConfigV2 cfg{"",&local,[](void* ctx,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t n)->int32_t {
        Check(layer==YR_INI_MAP && !strcmp(key,"RepairBaseNodes"));
        if (strcmp(section,"Red House")) return 0;
        return std::snprintf(buf,n,"%s",*static_cast<const char**>(ctx));
    }};
    PhobosAI::NodeRepair policy;
    const auto bind=[&] {return policy.bind(cfg,"Red House");};
    Check(bind()==Result::Applied && !policy.enabled(0,true) && policy.enabled(1,false) &&
        !policy.enabled(2,true) && policy.enabled(-1,true) && !policy.enabled(3,false));
    Check(policy.grant(1,false,0,0,0,0,0) && !policy.grant(1,false,0,1,0,0,0) &&
        !policy.grant(1,false,0,0,1,0,0) && !policy.grant(1,false,5,0,0,0,0));
    local="true,false";
    Check(bind()==Result::Applied && policy.enabled(0,false) && !policy.enabled(1,true) &&
        policy.enabled(2,true) && !policy.enabled(2,false));
    local="true,0,yes,no";Check(bind()==Result::Invalid && !policy.enabled(0,false));
    local="yes,,no";Check(bind()==Result::Invalid && policy.enabled(2,true));
    local="no,";Check(bind()==Result::Invalid && policy.enabled(0,true));
    local="true";Check(bind()==Result::Applied && policy.enabled(0,false));
    Check(policy.bind(cfg,"Another House")==Result::Missing && !policy.enabled(0,false));
    Check(policy.bind(cfg,nullptr)==Result::Missing && policy.enabled(0,true));
}
