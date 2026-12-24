// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(tables.hud->struct_size>=sizeof(YR_ClientFactoryV1),"save preview HUD tail");
    auto save=reinterpret_cast<const YR_ClientFactoryV1*>(tables.hud)->save_shot;
    int pass=0;
    YR_SidebarConfigV2 cfg{"",&pass,[](void* ctx,uint32_t source,const char* section,
            const char* key,char* out,uint32_t cap)->int32_t {
        const int mode=*static_cast<int*>(ctx);
        if (source!=YR_INI_PLAYER || strcmp(section,"Phobos.SaveShot") || !mode) return 0;
        return std::snprintf(out,cap,"%s",!strcmp(key,"Enable") ? "no" :
            !strcmp(key,"Width") ? "1200" : mode==2 ? "bad" : "-4");
    },nullptr};
    YR_SaveShotPlanV1 p{};
    Verify(save && save(&cfg,&p,sizeof(p)) && p.enabled && p.width==320 && p.preview==200,"preview defaults");
    pass=1;
    Verify(save(&cfg,&p,sizeof(p)) && !p.enabled && p.width==640 && p.preview==120,"preview bounds");
    pass=2;p={1,301,217};
    Verify(!save(&cfg,&p,sizeof(p)) && p.enabled && p.width==301 && p.preview==217,"invalid preview atomic fallback");
    Verify(!save(nullptr,&p,sizeof(p)) && !save(&cfg,nullptr,sizeof(p)) &&
        !save(&cfg,&p,sizeof(p)-1),"preview short ABI");
}
