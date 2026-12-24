// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/team_decisions.h"
inline void CheckTeamDecisions(void (*check)(bool,const char*)) {
    using namespace PhobosTeams;
    Patrol decoded{};
    check(DecodePatrol(-38,decoded) && decoded.mask==38 && decoded.list==-1 && !decoded.allies &&
        !decoded.attackable && !decoded.mode,"patrol direct mask");
    check(DecodePatrol(-15615,decoded) && decoded.mask==-1 && decoded.list==255 && decoded.allies &&
        decoded.attackable && decoded.mode==4,"patrol list/keep-alive/allies/leader");
    check(!DecodePatrol(INT32_MIN,decoded) && !DecodePatrol(0,decoded) && !DecodePatrol(12,decoded) &&
        !DecodePatrol(-41,decoded) && !DecodePatrol(-1281,decoded) && decoded.list==255,
        "invalid patrol fields preserve output");
    int calls=0,x=6,y=7;
    auto answer=Pick::Unavailable;
    auto resolve=[&](const Patrol&,int32_t& dx,int32_t& dy) {++calls;dx=10;dy=12;return answer;};
    check(PatrolCell(3,resolve,x,y)==0 && !calls && PatrolCell(-1,resolve,x,y)==0 &&
        calls==1 && x==6 && y==7,"missing picker does not end patrol");
    answer=Pick::Empty;
    check(PatrolCell(-1,resolve,x,y)==2 && x==6 && y==7,"empty keeps destination");
    answer=Pick::Found;
    check(PatrolCell(-1,resolve,x,y)==1 && x==10 && y==12 && calls==3,"resolved cell once");
    calls=0;
    int inner=5,outer=24;
    auto slots=[&](int radius) {++calls;return radius==256 ? inner:outer;};
    check(!CloseEnough(false,true,true,256,512,slots) && !CloseEnough(true,true,false,256,512,slots) &&
        !CloseEnough(true,false,false,256,3073,slots) && !CloseEnough(true,true,true,0,5,slots) &&
        !calls,"stray bounded, disabled or object target");
    check(!CloseEnough(true,true,true,256,512,slots) && calls==1,"no expansion for available space");
    inner=6;
    check(CloseEnough(true,false,false,256,512,slots) && calls==3 &&
        OccupancyThreshold(1)==3 && OccupancyThreshold(3072)==864,"stray thresholds");
    --outer;
    check(!CloseEnough(true,true,true,256,512,slots) && calls==5,"expanded circle has space");
    check(Admit({0,1,0,-1,100,100}) && !Admit({0,1,1,2,100,100}) &&
        !Admit({-1,-1,0,1,0,1}) && !Admit({0,-1,0,0,0,1}) &&
        !Admit({0,1,0,2,301,300}) && !Admit({0,1,0,2,0,5,false,true}),
        "two slots, explicit zero, cooling and pending type");
    Tier tier{};
    check(tier.consider(INT32_MIN,0.9,1)==Tier::Skip && tier.consider(-3,5000.2,2)==Tier::Append &&
        tier.consider(-3,3,5000)==Tier::Skip && tier.consider(-2,1,1)==Tier::Replace &&
        tier.consider(-2,5000,7)==Tier::Replace && tier.consider(-2,5000,5)==Tier::Append &&
        tier.consider(-3,5000,5)==Tier::Skip && tier.consider(1,1e30,5)==Tier::Skip,
        "signed priority and native-only special pool");
    Preparation p{1,100,130,30,1,2};
    check(Timeout(p,3)==Update::Release && Timeout(p,4)==Update::Wait &&
        CoolUntil(INT32_MAX-7)==INT32_MAX,"global release cap and cooldown saturation");
    p.dirty=true;check(Timeout(p,0)==Update::Native,"wait for native recomputation");
    p.total=0;check(Timeout(p,4)==Update::Release,"empty team does not spend a release");
    p.total=2;check(Timeout(p,0)==Update::Native,"full count before flag");
    p.total=0;p.origin=-1;check(Timeout(p,0)==Update::Native,"map teams never time out");
    check(ReviewAction(0,11,0,-1) && !ReviewAction(0,8,0,-1) &&
        !ReviewAction(10009,1,2,2) && ReviewAction(10004,0,2,0) &&
        !ReviewAction(10050,1,1,0),"no redraw of random list or base defense");
    Exchange old{100,20,0,2,100,true,true,false};
    Exchange best{130,20,0,2,100,true,true,false};
    auto choose=[&](int elapsed,double movement) {
        return Review(old,&best,500,1,0.3,elapsed,150,movement,0);
    };
    check(choose(150,512)==Choice::Switch && choose(149,0)==Choice::Keep &&
        choose(150,513)==Choice::Stale,"improved exchange, hold and movement");
    old.inRange=true;old.health=60;
    check(choose(200,0)==Choice::Keep,"finish engagement");
    old.eligible=false;check(choose(1,0)==Choice::Switch,"invalid focus bypasses hold");
    old.eligible=true;old.inRange=false;old.travel=200;best.known=false;
    check(choose(200,0)==Choice::Keep,"travel alone never pauses pursuit");
    old.loss=101;check(choose(200,0)==Choice::Hold,"negative exchange while out of range");
    old.known=false;check(choose(200,0)==Choice::Keep,"unknown status keeps focus");
}
