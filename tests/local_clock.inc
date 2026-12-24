// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 ev{sizeof(ev)};ev.stage=YR_B_UI_OPTION;
    const auto run=[&](int kind) {
        ev.kind=kind;
        YR_BReplyV1 result{sizeof(result)};
        return ui(module.user,&ev,&result)==YR_B_SET ? result.value:-1;
    };
    int flags=0;
    YR_SidebarConfigV2 prefs{"",&flags,[](void* ctx,uint32_t layer,const char* section,const char* key,
            char* dest,uint32_t cap)->int32_t {
        const int f=*static_cast<int*>(ctx);
        if ((layer==YR_INI_PLAYER && !strcmp(section,"Phobos") &&
             (!strcmp(key,"RealTimeTimers") || ((f&1) && !strcmp(key,"RealTimeTimers.Adaptive")) ||
             !strcmp(key,"PreserveCSFWhitespace"))) ||
            (layer==YR_INI_UI && ((!strcmp(section,"Sidebar") && !strcmp(key,"CenterPauseMenuBackground")) ||
             (!strcmp(section,"LoadingScreen") && !strcmp(key,"DisableEmptySpawnPositions")))) ||
            ((f&2) && layer==YR_INI_RULES && !strcmp(section,"General") && !strcmp(key,"CustomGS")))
            return snprintf(dest,cap,"yes");
        return 0;
    },nullptr};
    const auto seconds=[&](int speed,int mp,int fps,int n=60) {
        ev.instance=speed;ev.position.x=mp;ev.type_index=fps;ev.original=n;
        return run(YR_B_UI_TIMER_SECONDS);
    };
    Verify(seconds(1,0,5)==-1,"native timer by default");
    hud.input_options(&prefs,"Phobos",&input,sizeof(input));
    Verify(run(YR_B_UI_CSF_SPACES)==1 && run(YR_B_UI_CENTER_PAUSE)==1 &&
        run(YR_B_UI_HIDE_EMPTY)==1,"local formatting and preview flags");
    constexpr int solo[]={180,15,30,45,60,75,90},net[]={15,20,30,45,60,75,90};
    for (int i=0;i<7;++i) Verify(seconds(i,0,5)==solo[i] && seconds(i,1,5)==net[i],"all clock rates");
    Verify(seconds(3,0,1,7)==5 && seconds(7,0,5)==-1 && seconds(1,2,3)==-1 &&
        seconds(6,1,1,INT_MAX)==INT_MAX && seconds(0,1,1,-1)==-1,"truncate, saturate and preserve sentinel");
    flags=2;hud.input_options(&prefs,"Phobos",&input,sizeof(input));
    Verify(seconds(1,0,30)==30 && seconds(1,1,30)==20,"custom speed solo only");
    flags=1;hud.input_options(&prefs,"Phobos",&input,sizeof(input));
    Verify(seconds(2,1,0)==900 && seconds(2,1,10)==90 && seconds(2,1,-1)==-1,"adaptive FPS floor");
    hud.input_options(nullptr,"Phobos",&input,sizeof(input));
    Verify(seconds(0,1,15)==-1 && run(YR_B_UI_CSF_SPACES)==-1 &&
        run(YR_B_UI_CENTER_PAUSE)==-1 && run(YR_B_UI_HIDE_EMPTY)==-1,"clear UI options");
}
