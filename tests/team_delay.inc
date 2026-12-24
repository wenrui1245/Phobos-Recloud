// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(teamDelay,"team delay watcher");
    YR_BEventV1 e{sizeof(e)};
    e.stage=YR_B_TEAM_DELAY;e.owner={0,60,19};
    auto& p=e.data.plan;
    p.mode=5;p.starting_points=8;p.participants=31;p.alive=11;p.allies=7;
    YR_SidebarConfigV2 config{"",nullptr,
        [](void* raw,uint32_t layer,const char* name,const char* key,char* dst,uint32_t cap)->int32_t {
            if (strcmp(name,"General")) return 0;
            if (layer==YR_INI_MAP && !strcmp(key,"TeamDelays.DynamicType") && raw)
                return std::snprintf(dst,cap,"%s",static_cast<const char*>(raw));
            if (layer!=YR_INI_RULES || strncmp(key,"TeamDelays.Count",16)) return 0;
            const int n=key[16]-'0';
            return std::snprintf(dst,cap,"%d,%d,%d",10*n,10*n+1,n==1 ? 0:10*n+2);
        },nullptr};
    const auto run=[&](const char* mode,int difficulty) {
        config.context=const_cast<char*>(mode);
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&config,YR_TECHNO_INFANTRY,0,"E1");
        p.difficulty=difficulty;
        YR_BReplyV1 r{sizeof(r)};
        return teamDelay(module.user,&e,&r)==YR_B_SET ? r.value:-1;
    };
    Verify(run(nullptr,0)==80 && run("startingpoint",2)==82,"starting points and difficulty order");
    Verify(run("PlayerCount",1)==51 && run("alivecount",2)==32,"include self in total only");
    Verify(run("ally",1)==21 && run("AliveAllies",0)==10,"exclude self and defeated ally");
    Verify(run("Enemies",1)==21 && run("AliveEnemy",2)==-1,"nonpositive falls back");
    Verify(run("None",0)==-1 && run("allies",3)==-1,"disabled and invalid difficulty");
    p.mode=0;
    Verify(run("enemies",0)==-1,"campaign fallback");
    p.mode=5;p.starting_points=1;
    Verify(run("playercount",0)==-1,"requires two start locations");
    module.configure(module.user,nullptr,0,-1,nullptr);
}
