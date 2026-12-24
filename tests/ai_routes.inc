// SPDX-License-Identifier: GPL-3.0-or-later
inline void CheckAIRoutes(const YR_AIPlansV1& a,void (*check)(bool,const char*)) {
    check(a.weight && a.route && a.root_rank && !a.allow,"native whitelist preserved");
    int32_t v=-1;
    const auto parse=[&](const char* text){return a.weight("COUNTRY","ROUTE",text,&v);};
    check(parse(" 59.999999 % ") && v==59999999 && parse(".000001") && v==1 &&
        parse("100.0000000") && v==100000000 && parse("0") && !v,"fixed-point route weights");
    check(!parse(".") && !parse("1e2") && !parse("1.0000001") && !parse("100.000001%") &&
        !parse("-1") && !parse("999999999999999999") && !parse(nullptr) && !v,"reject invalid entire token");
    constexpr int32_t ends[]={0,60000000,60000000,100000000,100000000};
    const auto pick=[&](int roll){return a.route("COUNTRY",ends,5,roll,&v);};
    check(pick(0) && v==1 && pick(59999999) && v==1 && pick(60000000) && v==3 &&
        pick(99999999) && v==3,"route half-open intervals and zero weight");
    check(!pick(-1) && !pick(100000000) && !a.route("A",ends,3,1,&v) &&
        !a.route("A",nullptr,1,1,&v) && v==3,"route invalid no replacement");
    check(a.root_rank(2,40,0,&v) && !v && a.root_rank(2,1,6,&v) && v==6 &&
        !a.root_rank(2,1,-1,&v) && !a.root_rank(-1,1,0,&v) && v==6,"buildconst order only");
}
#include "ai_conditions_api.h"
#include <climits>
inline void CheckAIGates(const YR_TeamPlansV1& a,void (*check)(bool,const char*)) {
    check(a.condition && a.levels,"AI gate callbacks");
    uint32_t k=0,s=0,c=0;
    constexpr const char* tags[]={"ALL","ANY","NOT","COUNT","PREREQUISITE","MONEY","POWERSURPLUS",
        "LOWPOWER","SUPERWEAPON","TECHROUTE","CAPTURERAIDS"};
    for (uint32_t i=0;i<11;++i) check(a.condition(tags[i],"","",&k,&s,&c) && k==i+1 &&
        s==PH_AI_SELF && c==(i<3 ? 0:PH_AI_GREATER_EQUAL),"AI condition vocabulary");
    constexpr const char* ops[]={"<","<=","==",">=",">","!="};
    for (uint32_t i=0;i<6;++i) check(a.condition("COUNT","ENEMY",ops[i],&k,&s,&c) &&
        s==PH_AI_ENEMY && c==i,"AI comparison mapping");
    check(a.condition("TECHROUTE","NEUTRAL","==",&k,&s,&c) && s==PH_AI_NEUTRAL &&
        !a.condition("COUNT","OWNER",">",&k,&s,&c) && !a.condition("ALLIES","","",&k,&s,&c) &&
        !a.condition("MONEY","SELF","=",&k,&s,&c) && k==PH_AI_TECH_ROUTE && s==PH_AI_NEUTRAL &&
        c==PH_AI_EQUAL,"reject unsupported tokens atomically");
    int lo=-9,hi=-9;
    const auto gate=[&](int raw,int global,const char* respect,const char* low,const char* high) {
        return a.levels(raw,global,respect,low,high,&lo,&hi);
    };
    check(gate(INT_MIN,0,nullptr,nullptr,nullptr) && !lo && hi==-1,"raw omitted when disabled");
    check(gate(8,1,"NO","2","9") && lo==8 && hi==9,"local false cannot relax global");
    check(gate(2,0,"1","4","-1") && lo==4 && hi==-1,"local minimum wins");
    check(!gate(INT_MIN,1,nullptr,"0","9") && !gate(6,0,"YES","2","5") &&
        !gate(1,0,"",nullptr,nullptr) && !gate(1,0,"NO","2.0","9") &&
        !gate(1,0,nullptr,"0","-2") && !gate(1,0,nullptr,"2147483648",nullptr) &&
        lo==4 && hi==-1,"invalid gate leaves outputs untouched");
}
inline void CheckAITeamPolicy(const YR_TeamPlansV1& t,void (*check)(bool,const char*)) {
    check(t.target && t.sample && t.retry_frames && !t.arrived && t.reward && t.enemy,"team policy callbacks");
    YR_TargetPlanV1 p{sizeof(p)};
    for (int i=1;i<=40;++i) {
        const int neutral=i==27 ? 2 : i==8 || i==10 || i==11 || i==33 || i==37;
        check(t.target(i,&p) && p.predicate==i && p.neutral==neutral &&
            p.threat_scale==2 && p.weapon_scale==4,"team mask and passive target");
    }
    check(!t.target(0,&p) && !t.target(41,&p) && !t.target(1,nullptr),"unknown mask");
    --p.struct_size;
    check(!t.target(1,&p) && p.predicate==40,"short target plan");
    int v=-1,w=-1;
    for (int i=0;i<30;++i) {
        const int id=i<18 ? 10000+i : 10050+i-18;
        const bool random=id==10004 || id==10009 || id==10052 || id==10055 || id==10058 || id==10061;
        check(t.sample(id,7,random,&v) && v==(random ? YR_B2_SAMPLE_TYPE:YR_B2_SCORE_ALL) &&
            t.retry_frames(id,i%2 ? -1:1,&w) && w==30,"action sampling and retry");
    }
    check(!t.retry_frames(10050,0,&w) && !t.sample(10018,0,1,&v) &&
        !t.sample(10000,1,2,&v) && !t.retry_frames(10062,1,&w),"invalid action");
    check(t.reward(8,&v,&w) && v==8 && !w && t.reward(w,&v,&w) && !v && !w &&
        !t.reward(9,&v,&v),"reward per kill consumed once");
    check(t.enemy(2,&v) && v==2 && !t.enemy(3,&v) && t.enemy(-1,&v) && v==-1,"host owns enemy draw");
}
inline void CheckAIExpansion(const YR_AIPlansV1& a,void (*check)(bool,const char*)) {
    int layer=0;
    YR_SidebarConfigV2 cfg{"",&layer,[](void* user,uint32_t source,const char* section,
        const char* key,char* dst,uint32_t size)->int32_t {
        const int mode=*static_cast<int*>(user);
        if (!mode || strcmp(section,"AI")) return 0;
        const bool map=source==YR_INI_MAP;
        const char* v="";
        if (!strcmp(key,"AI.BuildingPlanner.ExpansionStallDelay")) v=map ? "1":"500";
        if (!strcmp(key,"AI.BuildingPlanner.RetryDelay")) v=mode==2 ? "invalid" : map ? "99999":"120";
        if (!strcmp(key,"AI.BuildingPlanner.ExpansionRetryDelay")) v="457";
        if (!strcmp(key,"AI.BuildingPlanner.Compact")) v=map ? "no":"yes";
        return std::snprintf(dst,size,"%s",v);
    },nullptr};
    YR_ExpansionPlanV1 p{sizeof(p)};
    check(a.expansion && a.expansion(&cfg,&p) && p.stall==900 && p.retry==300 && p.compact &&
        p.order[0]==YR_B2_SUPER && p.order[1]==YR_B2_WEAPONS && p.order[2]==YR_B2_HELIPAD &&
        p.order[3]==YR_B2_BARRACKS && p.order[4]==YR_B2_NAVAL,"idle construction priority and defaults");
    layer=1;
    check(a.expansion(&cfg,&p) && p.stall==150 && p.retry==3600 && !p.compact,"planner map override");
    layer=2;
    check(!a.expansion(&cfg,&p) && p.retry==3600 && !a.expansion(nullptr,&p),"decline invalid planner");
    --p.struct_size;
    check(!a.expansion(&cfg,&p),"short expansion plan");
}
