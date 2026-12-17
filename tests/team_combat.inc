// SPDX-License-Identifier: GPL-3.0-or-later
#include "team_combat_api.h"
template<class CheckCombat>
static void CheckCombatService(const PhobosTeamCombatV1* api, CheckCombat check)
{
    check(api && api->struct_size==sizeof(*api) && api->semantics==1 && api->plan && api->score,"combat service");
    if (!api) return;
    PH_CombatPlanV1 p{};
    check(!api->plan(10018,0,&p) && !api->plan(10062,0,&p) && !api->plan(20000,0,&p)
        && !api->plan(10000,0,nullptr),"combat reserved ids and null output");
    for (int i=0; i<18; ++i) {
        const auto bit = 1u<<i;
        check(api->plan(10000+i,9,&p) && p.kind==PH_COMBAT_ATTACK && p.value==9 && !p.friendly &&
            p.single==!!(bit&0x2a94a) && p.list==!!(bit&0x3339c) && p.random==(i==4 || i==9) &&
            p.threat==(i>=10) && p.farther==((i>=5 && i<=9) || i>=14),"attack command matrix");
    }
    for (int i=0;i<12;++i)
        check(api->plan(10050+i,7,&p) && p.kind==PH_COMBAT_MOVE && !p.single && !p.threat &&
            p.friendly==!!((1<<i)&0xe38) && p.list==!!((1<<i)&0xdb6) && p.random==!!((1<<i)&0x924)
            && p.farther==(i>=6),"movement command matrix");
    check(api->plan(12000,0,&p) && p.value==-1 && api->plan(12001,-1,&p) && p.value==-1 &&
        api->plan(12002,3,&p) && !p.kind && api->plan(14000,-50,&p) && !p.kind &&
        api->plan(14004,3,&p) && p.value==-1,"invalid setup and reset values");
    PH_CombatTargetV1 a{256,10,100,100,100,1,0,0}, b{768,10,100,100,100,1,0,0};
    api->plan(10000,1,&p);
    check(api->score(&p,&a)>api->score(&p,&b),"closer distance");
    api->plan(10010,1,&p);
    check(api->score(&p,&a)==640 && api->score(&p,&b)==320,"threat distance scaling");
    b.special=5; b.enemy_bonus=5; b.estimated=50;
    check(api->score(&p,&b)==1280,"threat bonus and predicted health");
    api->plan(10017,1,&p);
    check(api->score(&p,&a)>api->score(&p,&b),"farther threat reverses comparison");
}
