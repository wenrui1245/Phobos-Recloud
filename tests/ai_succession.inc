// SPDX-License-Identifier: GPL-3.0-or-later
{
    constexpr uint32_t self=1,ally=8,ai=32,human=0x80000000u,valid=self|ally|ai|human;
    const auto mask=PhobosAI::Succession::candidates;
    Verify(mask(0,0,valid,human,ally)==0 && mask(1,0,valid,human,ally)==self,"none and self ticket");
    Verify(mask(2,0,valid,human,self|ally)==ally && mask(3,0,valid,human,ally)==(self|ally),
        "allies exclude owner, team includes it");
    Verify(mask(4,0,valid,human,ally)==human && mask(4,0,valid,ally,ally)==(ai|human),
        "only eligible humans take precedence");
    Verify(mask(15,0,valid,ally|human|16,ally)==(ally|human) &&
        mask(1,31,valid,0,0)==human && !mask(15,32,valid,human,ally),"native high slot and invalid slot");
    YR_SidebarConfigV2 settings{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t n)->int32_t {
        if (layer!=YR_INI_RULES) return 0;
        if (!strcmp(section,"General") && !strcmp(key,"ReorganizeToWhenDefeated"))
            return std::snprintf(buf,n,"team");
        if (!strcmp(section,"Stay") && !strcmp(key,"ReorganizeToWhenDefeated.Excluded"))
            return std::snprintf(buf,n,"yes");
        return 0;
    }};
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&settings,YR_TECHNO_UNIT,3,"Stay");
    YR_BEventV1 e{sizeof(e)};
    e.owner={1,2,19};e.stage=YR_B_ECONOMY;e.kind=YR_B_ECON_INHERIT;
    e.actor={19,78,2,YR_TECHNO_UNIT};e.type_index=3;e.instance=2;e.original=e.current=1;
    const auto blocked=[&] {
        YR_BReplyV1 r{sizeof(r),1};
        const int value=air[46](module.user,&e,&r);
        Verify((value==YR_B_SET && !r.value) || (value==YR_B_PASS && r.value==1),"no forced transfer");
        return value==YR_B_SET;
    };
    const auto originalReader=reader.read;
    static int calls,code;
    static uint64_t ticket;
    static YR_TechnoSnapshotV1 live;
    calls=0;code=YR_TECHNO_OK;ticket=78;live={3,2,60,0};
    reader.read=[](const YR_TechnoRefV1* actor,int type,YR_TechnoSnapshotV1* out)->int32_t {
        ++calls;
        Verify(actor->kind==YR_TECHNO_UNIT && type==3,"only excluded type is read");
        *out=live;
        return actor->registration==ticket ? code:YR_TECHNO_EXPIRED;
    };
    Verify(blocked() && calls==1,"excluded vehicle");
    live.owner_id=8;Verify(!blocked(),"captured since registration");live.owner_id=2;
    live.type_index=4;Verify(!blocked(),"type changed since discovery");live.type_index=3;
    live.strength=0;Verify(!blocked(),"retired actor");live.strength=60;
    live.flags=YR_TECHNO_IN_LIMBO;Verify(!blocked(),"temporary removal");live.flags=0;
    code=YR_TECHNO_WRONG_PHASE;Verify(!blocked(),"restore pending");code=YR_TECHNO_OK;
    ++ticket;Verify(!blocked(),"same ID with a different registration");
    e.actor.registration=ticket;Verify(blocked(),"restored actor must be read again");
    e.current=0;Verify(!blocked() && calls==8,"respect prior veto");e.current=1;
    e.actor.kind=YR_TECHNO_INFANTRY;Verify(!blocked(),"same slot infantry");
    e.actor.kind=YR_TECHNO_UNIT;e.actor.generation=20;Verify(!blocked(),"stale unit");
    e.actor.generation=19;e.instance=1;Verify(!blocked(),"no self transfer");
    e.instance=3;e.kind=YR_B_ECON_SUCCESSOR;Verify(!blocked(),"no fake draw on count-only API");
    e.kind=YR_B_ECON_INHERIT;
    module.configure(module.user,&settings,YR_TECHNO_UNIT,3,"Others");
    Verify(!blocked(),"updated type can transfer");
    module.configure(module.user,&settings,YR_TECHNO_UNIT,3,"Stay");
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(!blocked() && calls==8,"world reset");
    reader.read=originalReader;
}
