// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(loadSettings && campaign,"mission subscriptions");
    YR_BEventV1 e{sizeof(e)};
    YR_BReplyV1 r{sizeof(r)};
    e.stage=YR_B_LOAD_SETTINGS;
    e.kind=640;
    auto& load=e.data.load;
    load.mission="A.MAP";
    load.read=[](int scope,const char* key,char* dst,uint32_t cap)->int32_t {
        const char* v=nullptr;
        if (scope) {
            if (!strcmp(key,"DefaultLS640BriefLocX")) v="98";
            if (!strcmp(key,"DefaultLS640BriefLocY")) v="-15";
            if (!strcmp(key,"DefaultLS800BkgdName")) v="a.pcx";
            if (!strcmp(key,"DefaultLS800BkgdPal")) v="a.pal";
        } else {
            if (!strcmp(key,"LS640BriefLocX")) v="0";
            if (!strcmp(key,"LS800BriefLocX")) v="6000";
            if (!strcmp(key,"LS640BkgdName")) v="../bad.pcx";
            if (!strcmp(key,"Ranking.ParTimeEasy")) v="01:02:03";
            if (!strcmp(key,"Ranking.ParTimeMedium")) v="00:99:20";
            if (!strcmp(key,"Ranking.ParTimeHard")) v="0:00:00";
            if (!strcmp(key,"Ranking.UnderParTitle")) v="GUI:FAST";
            if (!strcmp(key,"Ranking.OverParTitle")) v="0123456789012345678901234567890";
            if (!strcmp(key,"ShowBriefing")) v="yes";
        }
        if (!v) return 0;
        std::snprintf(dst,cap,"%s",v);
        return 1;
    };
    Verify(loadSettings(module.user,&e,&r)==YR_B_STOP && !r.dx && r.dy==-15 && !r.layout,
        "explicit zero, default offset and unsafe filename");
    e.kind=800;load.x=7;
    Verify(loadSettings(module.user,&e,&r)==YR_B_STOP && r.dx==7 && r.layout &&
        !strcmp(r.layout->background,"a.pcx") && !strcmp(r.layout->palette,"a.pal"),
        "800 fallback includes palette");
    e.kind=1024;
    Verify(loadSettings(module.user,&e,&r)==YR_B_PASS,"unknown width");
    YR_BEventV1 ev{sizeof(ev)};
    ev.stage=YR_B_CAMPAIGN;ev.kind=1;
    ev.data.campaign.mission="a.map";
    static int keyWrites{};
    ev.data.campaign.set_key=[](const char* v)->int32_t {
        ++keyWrites;
        return !strcmp(v,"GUI:FAST");
    };
    const auto send=[&](int item) {
        ev.instance=item;
        return campaign(module.user,&ev,&r)==YR_B_SET ? r.value:-1;
    };
    Verify(send(0)==3723*60 && send(1)==-1 && !send(2),"rank times, invalid fallback, explicit zero");
    Verify(!send(3) && send(4)==-1 && send(5)==-1 && send(6)==-1 && keyWrites==1,
        "bounded ranking text keys");
    Verify(send(0)==-1,"rankings consumed once");
    ev.kind=2;
    Verify(send(-1)==1 && send(-1)==-1,"briefing consumed once");
    e.kind=640;
    loadSettings(module.user,&e,&r);
    hud.input_options(&local,"Phobos",&input,sizeof(input));
    Verify(send(-1)==-1 && !word(module.user),"player setting never writes simulation state");
    hud.input_options(nullptr,"Phobos",&input,sizeof(input));
    loadSettings(module.user,&e,&r);
    ev.kind=1;ev.data.campaign.mission="B.MAP";
    Verify(send(0)==-1,"do not reuse another mission");
    ev.data.campaign.mission="A.MAP";
    Verify(send(0)==-1,"aborted load discards rankings");
    loadSettings(module.user,&e,&r);
    module.clear(module.user);
    Verify(send(0)==-1,"clear removes stale mission");
}
