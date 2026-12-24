// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto* d=tables.debug;
    Verify(d && d->key && d->delay && d->inspect && d->delay(1,2,1)==-1,"optional session service");
    YR_SidebarConfigV2 cfg{"",nullptr,[](void*,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        const char* value=nullptr;
        if (layer==YR_INI_PLAYER && !strcmp(section,"Hotkey")) {
            if (!strcmp(key,"FrameByFrame")) value="66";
            if (!strcmp(key,"Step60Frames")) value="67";
            if (!strcmp(key,"Dump ObjectInfo")) value="68";
            if (!strcmp(key,"CrimViewerEx")) value="69";
        }
        if (layer==YR_INI_PLAYER && !strcmp(key,"CampaignDefaultGameSpeed")) value="5";
        if (layer==YR_INI_RULES && (!strcmp(key,"DebugKeysEnabled") || !strcmp(key,"CustomGS"))) value="yes";
        if (layer==YR_INI_RULES && !strcmp(key,"CustomGS5.DefaultDelay")) value="0";
        if (layer==YR_INI_RULES && !strcmp(key,"CustomGS5.ChangeDelay")) value="6";
        if (layer==YR_INI_RULES && !strcmp(key,"CustomGS5.ChangeInterval")) value="3";
        return value ? std::snprintf(out,n,"%s",value) : 0;
    },nullptr};
    PH_InputOptionsV1 in{};
    Verify(reinterpret_cast<const PhobosHudRulesV1*>(tables.hud)->input_options(&cfg,"Phobos",&in,sizeof(in))>=0,"debug settings");
    Verify(d->key(66,0,0)==YR_LOCAL_TOGGLE && !d->key(66,256,0) && !d->key(67,0,0) && d->key(67,0,1)==60,"held step only");
    Verify(d->delay(3,2,1)==0 && d->delay(4,2,1)==6 && d->delay(3,2,0)==2 && d->delay(4,7,0)==-1,"speed mapping");
    YR_LocalObjectV1 view{sizeof(view),{19,43,1,YR_TECHNO_UNIT},"Tank",2,3,50,75,2,1,100,200,0,30,1};
    Verify(!d->key(69,0,0) && !d->inspect(YR_LOCAL_TOOL,&view),"debug tool not enabled");
    Verify(d->key(68,0,0)==YR_LOCAL_INSPECT && d->inspect(YR_LOCAL_INSPECT,&view)==1 &&
        strstr(debugLog,"Tank") && strstr(debugLog,"hp=50/75"),"borrowed snapshot logged");
    view.struct_size--;
    Verify(!d->inspect(YR_LOCAL_INSPECT,&view) && d->inspect(YR_LOCAL_INSPECT,nullptr),"short and missing debug view");
}
