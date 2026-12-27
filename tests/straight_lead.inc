// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/straight_lead.h"

static void CheckStraightLead()
{
    using namespace PhobosSimulation;
    using Point=YR_BPointV1;
    YR_SidebarConfigV2 ini{"",nullptr,[](void*,uint32_t layer,const char* section,const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer!=YR_INI_RULES || std::strcmp(section,"InvisibleLow")) return 0;
        const char* value=!std::strcmp(key,"Trajectory.LeadTimeCalculate") ? "yes" :
            !std::strcmp(key,"Trajectory.Speed") ? "200.0" :
            !std::strcmp(key,"Trajectory.DetonationDistance") ? "0" :
            !std::strcmp(key,"Trajectory.TargetSnapDistance") ? "1" :
            !std::strcmp(key,"Trajectory.LeadTimeMaximum") ? "3" : nullptr;
        return value ? std::snprintf(buf,cap,"%s",value) : 0;
    },nullptr};
    StraightPath plan;
    Verify(plan.read({ini,"InvisibleLow"},false,true) && plan.lead && plan.leadLimit==3 &&
        plan.speed==200. && plan.detonate==0 && plan.snap==256,"Straight with prediction must not select native gravity");
    constexpr Point from{1000,1000,0},aim{2000,1000,0};
    const auto still=StraightLead::predict(plan,from,aim,aim,aim);
    Verify(!StraightPath::squared(still,aim),"Stationary target stays on launch line");
    const auto limited=StraightLead::predict(plan,from,aim,{2000,985,-4},aim);
    Verify(limited.x==2000 && limited.y==1045 && limited.z==12,"LeadTimeMaximum clamps three axes");
    plan.leadLimit=0;
    Verify(StraightLead::predict(plan,from,aim,{2000,990,0},aim).y==1050,"Crossing target");
    Verify(StraightLead::predict(plan,from,aim,{1990,1000,0},aim).x==2060,"Receding target");
    Verify(StraightLead::predict(plan,from,aim,{2010,1000,0},aim).x==1950,"Approaching target");
    YR_BOperationsV1 ops{};
    static Point sample{};
    sample=aim;
    ops.actor=[](const YR_TechnoRefV1*,int32_t,YR_BActorV1* a)->int32_t {
        a->position=sample; a->strength=2000; return 1;
    };
    YR_ReferencesV1 refs{sizeof(refs)};
    refs.find=[](uint32_t kind,int32_t id,YR_ObjectRefV1* r)->int32_t {*r={7,11,id,kind};return 1;};
    refs.persist=[](const YR_ObjectRefV1* r,YR_SavedObjectV1* k)->int32_t {*k={r->kind,0,r->id};return 1;};
    refs.bind=[](const YR_SavedObjectV1* k,YR_ObjectRefV1* r)->int32_t {*r={7,11,k->identity,k->kind};return 1;};
    YR_BEventV1 e{sizeof(e)};
    e.owner.generation=7;e.target={7,4,102,YR_TECHNO_BUILDING};e.instance=123;
    e.stage=YR_B_INITIAL;e.position=from;e.data.flight.destination=aim;e.data.flight.warhead=1;
    Verify(!StraightLead::mobile(e),"Buildings launch immediately");
    e.target.kind=YR_TECHNO_UNIT;
    YR_BReplyV1 v{sizeof(v)};
    StraightPath::Pending rolls{};
    Verify(StraightLead::mobile(e) && plan.decide(e,v,ops,rolls) && v.vx==200. && v.vz==0.,"Straight launch");
    MissileBook shots;
    StraightLead::start(e,refs,shots);
    Verify(shots.shots.size()==1,"Lead bookkeeping");
    e.stage=YR_B_PATH;e.tick=100;
    e.data.path={from,aim,v.vx,v.vy,v.vz};
    auto move=[&] {
        v={sizeof(v)};
        if (!StraightLead::step(plan,e,v,ops,refs,shots.shots.at(e.instance),rolls)) return false;
        e.position={v.dx,v.dy,int(v.count)};
        auto& p=e.data.path;
        p.vx=v.vx;p.vy=v.vy;p.vz=v.vz;
        // Locked updates propose no cursor change. Only a sample or a
        // newly selected aim needs a corresponding PATH_RESULT commit.
        auto& live=shots.shots.at(e.instance);
        if (live.data.remaining==MissileBook::Locked) return live.tick==-1 && !shots.accept(e);
        return shots.accept(e);
    };
    Verify(move() && !StraightPath::squared(e.position,from),"First update samples the target at the muzzle");
    auto reload=[&] {
        const auto digest=shots.digest;
        std::vector<uint8_t> bytes(MissileBook::bytes);
        Verify(shots.save(bytes.data(),&refs),"Save lead data");
        shots.clear();
        Verify(MissileBook::read(bytes.data(),&shots,&refs) && shots.digest==digest,"Restore committed lead data and CRC");
    };
    reload();
    ++e.tick;sample.y+=10;
    Verify(move() && v.vy>0. && v.vz==0. && v.vx<200. && shots.shots.at(123).data.remaining==MissileBook::Locked,
        "Second update predicts a straight heading");
    reload();
    const double dx=v.vx,dy=v.vy;
    ++e.tick;sample.y+=500;
    Verify(move() && v.vx==dx && v.vy==dy && v.vz==0.,"No mid-flight homing or gravity");
    ++e.tick;
    refs.find=[](uint32_t kind,int32_t id,YR_ObjectRefV1* r)->int32_t {*r={7,12,id,kind};return 1;};
    Verify(!move(),"A recycled projectile cannot inherit a previous lead");
    shots.retire(123);
    Verify(!shots.digest && shots.shots.empty(),"Release prediction at retirement");
}
