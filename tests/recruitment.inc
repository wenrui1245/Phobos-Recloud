// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(recruitMatch && recruitCheck && recruitRelease,"recruitment subscriptions");
    struct Input {const char* map;const char* general;const char* team;const char* overrideTeam;};
    Input values{nullptr,"2",nullptr,nullptr};
    YR_SidebarConfigV2 cfg{"",&values,
        [](void* raw,uint32_t layer,const char* section,const char* key,char* out,uint32_t cap)->int32_t {
            const auto& v=*static_cast<const Input*>(raw);
            const char* text=nullptr;
            if (!strcmp(section,"E1") && !strcmp(key,"TeamMember.ConsideredAs"))
                text=layer==YR_INI_RULES ? "E1,e2, E2,T,Missing" : layer==YR_INI_MAP ? v.map : nullptr;
            if (!strcmp(key,"SetRecruitableOnLiberate")) {
                if (!strcmp(section,"General") && layer==YR_INI_RULES) text=v.general;
                if (!strcmp(section,"MAPTEAM")) text=layer==YR_INI_AI ? v.team :
                    layer==YR_INI_MAP ? v.overrideTeam : nullptr;
            }
            return text ? std::snprintf(out,cap,"%s",text) : 0;
        },nullptr};
    auto bind=[&] {
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,0,"E1");
    };
    bind();
    YR_BEventV1 e{sizeof(e)};
    YR_BReplyV1 r{sizeof(r)};
    auto match=[&](int kind,int actual,int requested) {
        e.stage=YR_B_RECRUIT_MATCH;e.kind=kind;e.type_index=actual;e.data.match.requested=requested;
        r.value=42;
        const auto code=recruitMatch(module.user,&e,&r);
        Verify(code==YR_B_SET ? r.value==1 : code==YR_B_PASS && r.value==42,"alias additive only");
        return code==YR_B_SET;
    };
    const int before=indexed;
    Verify(match(0,0,1) && !match(0,1,0) && !match(0,0,0) && !match(1,0,1) &&
        !match(0,-1,1) && !match(0,0,-1) && !match(3,0,1) && indexed==before,"direct aliases, no scan");
    --e.struct_size;Verify(!match(0,0,1),"short alias event");++e.struct_size;
    --r.struct_size;Verify(!match(0,0,1),"short alias reply");++r.struct_size;
    values.map="T";bind();Verify(!match(0,0,1),"map replaces rules; no cross-kind alias");
    values.map="E1,,E2";bind();Verify(match(0,0,1),"malformed layer cannot partially replace");
    values.map="none";module.configure(module.user,&cfg,0,0,"E1");
    Verify(!match(0,0,1),"same type rebound without aliases");
    e.stage=YR_B_RECRUIT;e.actor.registration=5;e.instance=1;
    e.data.action={YR_B_SCRIPT_ID,-1,0,-1,4,0};
    auto release=[&] {
        r.value=-7;
        const auto code=recruitRelease(module.user,&e,&r);
        Verify(code==YR_B_SET || (code==YR_B_PASS && r.value==-7),"release fallback untouched");
        return r.value;
    };
    Verify(release()==1,"positive liberate");
    values.general="0";bind();Verify(release()==0,"force not recruitable");
    values.team="1";bind();Verify(release()==-7,"no type ordinal in .31");
    values.overrideTeam="0";bind();Verify(release()==0,"map overrides aimd");
    values.general="-9";values.team=values.overrideTeam=nullptr;bind();
    Verify(release()==-7,"negative keeps original");
    e.stage=YR_B_RECRUIT_CHECK;
    const auto check=[&](int active,int hp,int sinking,int recruitable,int entering,int drain,int bunker,int loco) {
        e.data.recruit={active,hp,sinking,recruitable,entering,drain,bunker,loco};
        r.value=42;
        const auto code=recruitCheck(module.user,&e,&r);
        Verify(code==YR_B_SET ? r.value==0 : code==YR_B_PASS && r.value==42,"veto only");
        return code==YR_B_PASS;
    };
    Verify(check(1,1,0,1,0,0,0,0) && !check(0,1,0,1,0,0,0,0) &&
        !check(1,0,0,1,0,0,0,0) && !check(1,1,1,1,0,0,0,0) &&
        !check(1,1,0,0,0,0,0,0) && !check(1,1,0,1,1,0,0,0) &&
        !check(1,1,0,1,0,1,0,0) && !check(1,1,0,1,0,0,1,0) &&
        !check(1,1,0,1,0,0,0,1),"inactive candidates cannot consume demand");
    values.general="1";values.map=nullptr;bind();
    module.configure(module.user,nullptr,0,-1,nullptr);
    e.stage=YR_B_RECRUIT;e.data.action={YR_B_SCRIPT_ID,-1,0,-1,4,0};
    Verify(release()==-7 && !match(0,0,1),"no stale aliases or release on clear");
}
