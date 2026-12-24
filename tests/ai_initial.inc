// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct Layers {const char* base;const char* map;} layers{"",""};
    YR_SidebarConfigV2 ini{"",&layers,[](void* ctx,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t n)->int32_t {
        const auto& values=*static_cast<const Layers*>(ctx);
        if (strcmp(section,"General") || strcmp(key,"AIAngerOnAlly")) return 0;
        return std::snprintf(buf,n,"%s",layer==YR_INI_MAP ? values.map:values.base);
    }};
    Verify(!PhobosAI::FirstAlly(nullptr) && PhobosAI::FirstAlly(&ini),"initial ally default and no config");
    layers={"no",""};
    Verify(!PhobosAI::FirstAlly(&ini),"exclude allies at initial pick");
    layers.map=" YeS ";
    Verify(PhobosAI::FirstAlly(&ini),"map enables last resort");
    layers={"on","off"};
    Verify(!PhobosAI::FirstAlly(&ini),"map disables last resort");
    layers={"0","not-a-boolean"};
    Verify(!PhobosAI::FirstAlly(&ini),"malformed override cannot enable allies");
    layers={"true","invalid"};
    Verify(PhobosAI::FirstAlly(&ini),"valid base survives malformed override");
    ini.read=nullptr;
    Verify(!PhobosAI::FirstAlly(&ini),"missing initial policy reader");
}
