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
    // A stale vanilla Inviso flag may only be overridden with native binding.
    {
        YR_SidebarConfigV2 cfg{"",nullptr,[](void*,uint32_t layer,const char*,const char* key,char* buf,uint32_t cap)->int32_t {
            if (layer!=YR_INI_RULES) return 0;
            return (!std::strcmp(key,"Inviso") || !std::strcmp(key,"ApplyRangeModifiers") ||
                !std::strcmp(key,"Trajectory.Straight.PassThrough")) ? std::snprintf(buf,cap,"yes"):0;
        },nullptr};
        StraightPath pierce;
        auto query=[](int32_t id,int32_t base,int32_t* distance,int32_t* same)->int32_t {
            *distance=id==4 ? -1024 : 0;*same=id==1 || id==4;return base==-1;
        };
        Verify(!pierce.read({cfg,"Test"},false,true),"Old hosts preserve vanilla flags");
        Verify(pierce.read({cfg,"Test"},false,true,false,query),"Native trajectory priority");
        auto shot=[&](int id,int dz,double slope) {
            YR_BOperationsV1 ops{};StraightPath::Pending ticket{};
            YR_BEventV1 launch{};YR_BReplyV1 reply{};
            launch.stage=YR_B_INITIAL;launch.instance=id;launch.position={1024,1024,400};
            launch.data.flight.destination={2048,1024,400+dz};launch.data.flight.warhead=1;
            Verify(pierce.decide(launch,reply,ops,ticket) && std::abs(reply.vz/reply.vx-slope)<1.e-9,"Launch slope");
            launch.stage=YR_B_PATH;
            launch.data.path={launch.position,{2048,1024,400+dz},reply.vx,reply.vy,reply.vz};
            Verify(pierce.decide(launch,reply,ops,ticket) && reply.value==YR_B_MANAGED,"Keep launch slope");
        };
        shot(1,33,0.);shot(2,32,0.);shot(2,33,33./1024);shot(3,-256,-.25);shot(4,256,.125);
    }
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

#include "../src/parabola_path.h"

static void CheckPhysicalGeometry()
{
    using namespace PhobosSimulation;
    using Point=YR_BPointV1;
    static int index,side;
    side=-1;
    auto metrics=[](int32_t,int32_t op,int32_t* slot,int32_t* count)->int32_t {
        if (op==YR_SHOT_DISPERSE && side>=0) {*slot=side;*count=0;return 1;}
        if (op!=YR_SHOT_BURST) return 0;
        *slot=index;*count=4;return 1;
    };
    YR_SidebarConfigV2 ini{"",nullptr,[](void*,uint32_t layer,const char*,const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer!=YR_INI_RULES) return 0;
        const char* value=!std::strcmp(key,"Trajectory.OffsetCoord") ? "0, 40, 0" :
            !std::strcmp(key,"Trajectory.RotateCoord") ? "60" :
            !std::strcmp(key,"Trajectory.AxisOfRotation") ? "0,0,1" :
            !std::strcmp(key,"Trajectory.Straight.ConfineAtHeight") ? "32" :
            !std::strcmp(key,"Trajectory.LeadTimeMaximum") ? "3" :
            !std::strcmp(key,"Trajectory.Missile.IgnoreWaterSurface") ||
            !std::strcmp(key,"PassDetonateLocal") || !std::strcmp(key,"Trajectory.LeadTimeCalculate") ? "yes" : nullptr;
        return value ? std::snprintf(buf,cap,"%s",value) : 0;
    },nullptr};
    StraightPath direct;
    MissilePath missile;
    ParabolaPath arc;
    Verify(direct.read({ini,"Test"},false,true,false,metrics) && direct.confine==32 && direct.local,"Confine settings");
    Verify(missile.read({ini,"Test"},metrics) && missile.ignoreWater,"Water filter");
    Verify(arc.read({ini,"Test"},metrics) && arc.lead && arc.leadLimit==3,"Arc lead settings");
    YR_BOperationsV1 ops{};
    static Point sample;
    const Point from{1024,1024,400},aim{2024,1024,400};
    sample=aim;
    ops.actor=[](const YR_TechnoRefV1* r,int32_t,YR_BActorV1* a)->int32_t {
        a->position=r->id==101 ? Point{1024,1024,400}:sample;a->strength=100;return 1;
    };
    ops.surface=[](uint64_t,Point,YR_BSurfaceV1* s)->int32_t {
        s->height=0;s->bridge=1;s->deck=416;return 1;
    };
    YR_ReferencesV1 refs{sizeof(refs)};
    refs.find=[](uint32_t kind,int32_t id,YR_ObjectRefV1* r)->int32_t {*r={7,11,id,kind};return 1;};
    refs.persist=[](const YR_ObjectRefV1* r,YR_SavedObjectV1* k)->int32_t {*k={r->kind,0,r->id};return 1;};
    refs.bind=[](const YR_SavedObjectV1* k,YR_ObjectRefV1* r)->int32_t {*r={7,11,k->identity,k->kind};return 1;};
    YR_BEventV1 e{sizeof(e)};
    e.owner.generation=7;e.actor={7,3,101,YR_TECHNO_UNIT};e.target={7,4,102,YR_TECHNO_UNIT};e.instance=123;
    e.stage=YR_B_INITIAL;e.position=from;e.data.flight.destination=aim;e.data.flight.warhead=1;
    YR_BReplyV1 v{sizeof(v)};
    {
        YR_SidebarConfigV2 shots{"",nullptr,[](void*,uint32_t layer,const char* section,const char* key,char* buf,uint32_t cap)->int32_t {
            if (layer!=YR_INI_RULES) return 0;
            const bool carrier=!std::strcmp(section,"ShotgunInvisibleLow");
            const bool stinger=!std::strcmp(section,"StingerHeatSeeker");
            const char* value=!std::strcmp(key,"Trajectory.Speed") ? (carrier ? "0":stinger ? "200.0":"100") :
                !std::strcmp(key,"Trajectory.Missile.LaunchSpeed") ? (carrier ? "0":"20") :
                !std::strcmp(key,"Trajectory.Missile.Acceleration") ? (carrier ? "0":stinger ? "6":"12") :
                !std::strcmp(key,"Acceleration") && stinger ? "6" :
                !std::strcmp(key,"Trajectory.Missile.TurningSpeed") ? (carrier ? "0":"10") :
                !std::strcmp(key,"Trajectory.Missile.LockDirection") && carrier ? "yes" :
                !std::strcmp(key,"Trajectory.Missile.ReduceCoord") && !carrier ? "no" :
                !std::strcmp(key,"Trajectory.Missile.PreAimCoord") && !carrier ? (stinger ? "125,0,220":"200,0,200") :
                !std::strcmp(key,"Gravity") && !std::strcmp(section,"AudioVisual") ? "6" : nullptr;
            return value ? std::snprintf(buf,cap,"%s",value) : 0;
        },nullptr};
        MissilePath carrier,missile;
        MissileBook journal;
        Verify(carrier.read({shots,"ShotgunInvisibleLow"},metrics) && carrier.locked &&
            carrier.speed==.001 && carrier.launch==.001 && carrier.birth(e,v,journal,refs,ops) &&
            std::abs(v.vx-.001)<1.e-12,"Zero-speed missile stays at the muzzle for its disperse volley");
        Verify(missile.read({shots,"AAMammothTusk"},metrics) && missile.birth(e,v,journal,refs,ops) &&
            missile.gravity==6. && v.vx>14. && v.vx<15. && v.vx==v.vz,"Diagonal missile pre-aim");
        auto born=e;
        born.stage=YR_B_CREATE;born.data.flight.vx=v.vx;born.data.flight.vy=v.vy;born.data.flight.vz=v.vz;
        missile.birth(born,v,journal,refs,ops);
        auto round=e;
        round.stage=YR_B_PATH;round.data.path={from,aim,v.vx,v.vy,v.vz};
        const double angle=std::atan2(v.vz-6.,v.vx)+std::numbers::pi/18.;
        sample.y+=12;
        Verify(missile.step(round,v,journal,refs,ops) && v.value==YR_B_MANAGED &&
            std::abs(std::atan2(v.vz,v.vx)-angle)<1.e-9 && v.vy==0. &&
            journal.shots.at(123).proposed.aim.y==aim.y,"Pre-aim steers back toward the pre-gravity vector");
        auto& saved=journal.shots.at(123).data;
        saved.preaim=0.;
        missile.turn=180.;
        round.data.path={from,aim,20.,0.,0.};
        const int leadY=int(12.*std::sqrt(1000.*1000.+12.*12.)/60.);
        Verify(missile.step(round,v,journal,refs,ops) &&
            std::abs(v.vy/v.vx-(12.+leadY)/1000.)<1.e-9,"Lead uses the previous 20 and final 100, before acceleration");
        sample=aim;
        missile.reduce=true;
        journal.clear();
        Verify(missile.birth(e,v,journal,refs,ops),"Reduced missile launches");
        born.data.flight.vx=v.vx;born.data.flight.vy=v.vy;born.data.flight.vz=v.vz;
        missile.birth(born,v,journal,refs,ops);
        Verify(journal.shots.at(123).data.preaim==0.,"Close reduced missiles steer immediately");
        // Long shot to exercise cruise speed as well as the real short-range
        // Stinger in the host scene. Keep both native and trajectory Acceleration.
        MissilePath stinger;
        sample={18024,1024,400};
        auto longShot=e;longShot.data.flight.destination=sample;
        journal.clear();
        Verify(stinger.read({shots,"StingerHeatSeeker"},metrics) && stinger.birth(longShot,v,journal,refs,ops) &&
            v.vz>17. && v.vx>9.,"Stinger launches up and forward");
        longShot.stage=YR_B_CREATE;longShot.data.flight.vx=v.vx;longShot.data.flight.vy=v.vy;longShot.data.flight.vz=v.vz;
        stinger.birth(longShot,v,journal,refs,ops);
        longShot.data.path={from,sample,v.vx,v.vy,v.vz};
        int atCap=0;
        for (int tick=1;tick<=60;++tick) {
            const double expected=(std::min)(200.,std::hypot(v.vx,v.vy,v.vz-6.)+6.);
            longShot.stage=YR_B_PATH;longShot.tick=tick;
            Verify(stinger.step(longShot,v,journal,refs,ops) && v.value==YR_B_MANAGED &&
                std::abs(std::hypot(v.vx,v.vy,v.vz)-expected)<1.e-8,"Stinger applies exactly one acceleration and cap");
            if (expected==200.) ++atCap;
            longShot.stage=YR_B_PATH_RESULT;
            longShot.position={v.dx,v.dy,int(v.count)};
            longShot.data.path.vx=v.vx;longShot.data.path.vy=v.vy;longShot.data.path.vz=v.vz;
            Verify(journal.accept(longShot),"Stinger accepts one step per tick");
        }
        Verify(atCap>5,"Stinger reaches and sustains the 200-lepton speed cap");
        sample=aim;
    }
    StraightPath::Pending rolls{};
    index=0;
    Verify(direct.decide(e,v,ops,rolls) && v.vy< -50. && v.vz==0.,"Even slot spread");
    const double first=v.vy;
    index=1;
    Verify(direct.decide(e,v,ops,rolls) && std::abs(first+v.vy)<1.e-9,"Mirror both axis and offset");
    MissileBook bookForChild;
    side=0;
    Verify(direct.decide(e,v,ops,rolls) && std::abs(first-v.vy)<1.e-9,"Odd child keeps unmirrored parent");
    Verify(missile.birth(e,v,bookForChild,refs,ops) && v.vy<0.,"Missile child ignores launcher parity");
    auto orphan=e;orphan.actor={};
    side=1;index=0;
    Verify(direct.decide(orphan,v,ops,rolls) && std::abs(first+v.vy)<1.e-9,"Orphan keeps mirrored parent");
    StraightPath::Burst inherited{};
    index=2;
    Verify(arc.capture(orphan,ops,inherited) && inherited.index==2 && inherited.count==4 &&
        inherited.mirrored() && inherited.flip,"Arc child separates fan slot and mirror side");
    double sx=1.,sy=0.,sz=0.;
    direct.spin(sx,sy,sz,1.,0.,inherited);
    Verify(std::abs(sy-std::sin(std::numbers::pi/18.))<1.e-9,"Mirrored third of four uses half-index");
    index=4;
    Verify(!direct.shotBurst(123,inherited),"Reject excess disperse slot");
    side=-1;index=1;
    Verify(direct.decide(e,v,ops,rolls) && std::abs(first+v.vy)<1.e-9,"Legacy metrics retain odd parity");
    auto step=e;
    step.stage=YR_B_PATH;step.data.path={from,aim,v.vx,v.vy,v.vz};
    int progress=0;
    StraightPath::Burst slot{1,4};
    index=2;
    Verify(direct.decide(step,v,ops,rolls,nullptr,nullptr,false,&slot,0,&progress) &&
        v.count==448 && v.vy>50. && progress==int(std::sqrt(v.vx*v.vx+v.vy*v.vy)),"Track nearest deck, consume XY");
    direct.cliffs=true;
    auto ground=ops;
    ground.surface=[](uint64_t,Point,YR_BSurfaceV1* s)->int32_t {s->height=0;return 1;};
    Verify(direct.decide(step,v,ground,rolls,nullptr,nullptr,false,&slot) &&
        v.value==YR_B_END_SEGMENT && v.dx==from.x && v.count==0,"Cliff barrier and local detonation");
    MissileBook book;
    index=1;
    Verify(missile.birth(e,v,book,refs,ops) && v.vy>0.,"Missile lateral aim");
    auto create=e;
    create.stage=YR_B_CREATE;create.data.flight.vx=v.vx;create.data.flight.vy=v.vy;create.data.flight.vz=v.vz;
    missile.birth(create,v,book,refs,ops);
    Verify(book.shots.at(123).data.drift.y==40,"Store launch offset");
    step.data.path={from,aim,v.vx,v.vy,v.vz};
    sample.y+=20;
    Verify(missile.step(step,v,book,refs,ops) && book.shots.at(123).proposed.aim.y==sample.y+40,"Moving missile aim shifts once");
    {
        auto seek=missile;
        auto cursor=book.shots.at(123).data;
        cursor.flags=0;
        Verify(!seek.searchFlags(cursor),"Pre-aim seeks at original destination");
        cursor.flags=2;
        Verify(seek.searchFlags(cursor)==YR_B_SEEK_FORWARD,"Tracking seeks ahead");
        seek.locked=true;
        Verify(seek.searchFlags(cursor)==(YR_B_SEEK_FORWARD|YR_B_SEEK_LOCKED),"Preserve a locked bearing");
        seek.unique=true;
        Verify(!seek.searchFlags(cursor),"Unique climb is not tracking");
        cursor.flags=64;
        Verify(seek.searchFlags(cursor)&YR_B_SEEK_FORWARD,"Unique descent transitions to tracking");

        auto swap=step;
        swap.target.id=103;
        swap.original=YR_B_PATH_NEW_TARGET;
        seek=missile;seek.speed=200.;seek.turn=180.;seek.lead=true;
        auto& stored=book.shots.at(123);
        const auto saved=stored.data;
        stored.data.flags|=8;
        sample.y+=300;
        Verify(seek.step(swap,v,book,refs,ops) && !(stored.proposed.flags&8),"Retarget resets cruise completion");
        const auto vx=v.vx,vy=v.vy;
        seek.lead=false;
        Verify(seek.step(swap,v,book,refs,ops) && v.vx==vx && v.vy==vy,"Target switch does not extrapolate across identities");
        seek.locked=true;
        stored.data.flags|=2;
        Verify(seek.step(swap,v,book,refs,ops) && stored.proposed.aim.y==saved.aim.y,"LockDirection keeps the old aim");
        stored.data=saved;
        sample.y-=300;
    }
    MissileBook::Cursor confined{MissileBook::Locked,aim,MissileBook::straightLead};
    confined.burst=inherited;confined.travelled=progress;
    Verify(book.add({7,11,124,YR_REF_BULLET},confined),"Add confined round");
    std::vector<uint8_t> combined(MissileBook::bytes);
    const auto before=book.digest;
    Verify(book.save(combined.data(),&refs),"Save displacement and distance");
    book.clear();
    Verify(MissileBook::read(combined.data(),&book,&refs) && book.digest==before &&
        book.shots.at(123).data.drift.y==40 && book.shots.at(124).data.travelled==progress,"Restore distinct variants");
    const auto restored=book.shots.at(124).data.burst;
    Verify(restored.index==2 && restored.count==4 && restored.mirrored(),"Restore inherited side with child ordinal");
    book.clear();
    combined[0]=12;
    Verify(!MissileBook::read(combined.data(),&book,&refs),"Reject pre-disperse save version");
    arc.rotation=0.;
    for (int mode=0;mode<=int(ParabolaPath::SpeedAndAngle);++mode) {
        arc.mode=ParabolaPath::Mode(mode);
        Point intercept=aim,delta{0,10,0};
        Verify(arc.solve(from,intercept,slot,v,&delta) && intercept.y==aim.y+40+30 && v.vy>0.,"Lead before arc launch");
    }
    arc.mode=ParabolaPath::Speed;
    sample=aim;
    Verify(arc.decide(e,v,ops,book,&refs,nullptr),"Arc launch");
    create.data.flight.vx=v.vx;create.data.flight.vy=v.vy;create.data.flight.vz=v.vz;
    arc.decide(create,v,ops,book,&refs,nullptr);
    step.data.path={from,aim,v.vx,v.vy,v.vz};
    step.tick=100;
    Verify(arc.decide(step,v,ops,book,&refs,nullptr) && v.dx==from.x && book.accept(step),"Sample once at muzzle");
    Verify(book.shots.at(123).data.phase==MissileBook::Sampled,"First sample committed");
    const auto digest=book.digest;
    std::vector<uint8_t> bytes(MissileBook::bytes);
    Verify(book.save(bytes.data(),&refs),"Persist arc while sampling");
    book.clear();
    Verify(MissileBook::read(bytes.data(),&book,&refs) && book.digest==digest,"Restore sample and slot");
    ++step.tick;sample.y+=10;index=2;
    Verify(arc.decide(step,v,ops,book,&refs,nullptr) && v.dx>from.x,"Launch on second sample");
    // A 10-lepton change in Y turns the launch frame. Truncation
    // projects the mirrored 40-lepton offset to 39, then adds 3 * 10.
    Verify(book.shots.at(123).proposed.aim.y==sample.y+69,"Snapshot burst survives owner advancing");
    step.data.path.vx=v.vx;step.data.path.vy=v.vy;step.data.path.vz=v.vz;
    Verify(book.accept(step) && book.shots.at(123).data.phase==MissileBook::Locked,"Commit arc lead");
}

#include "../src/virtual_path.h"

static void CheckTrajectoryLinks()
{
    using namespace PhobosSimulation;
    using Point=YR_BPointV1;
    const Point from{1024,1024,0},aim{2024,1024,0};
    static Point moving;
    moving=aim;
    static bool facing;
    facing=true;
    YR_BOperationsV1 ops{};
    ops.tactics=[](const YR_TechnoRefV1* r,const YR_TechnoRefV1*,uint32_t,int32_t,YR_BTacticsV1* q)->int32_t {
        auto* row=reinterpret_cast<YR_BRouteFactsV1*>(q);
        q->unit_id=r->id;
        row->origin=r->id==101 ? Point{1024,1024,0}:moving;
        return 1;
    };
    ops.surface=[](uint64_t,Point,YR_BSurfaceV1* s)->int32_t {s->height=0;return 1;};
    YR_BBounceV1 axes{sizeof(axes)};
    axes.facing=[](const YR_TechnoRefV1*,int32_t turret,YR_BFacingV1* frame)->int32_t {
        frame->x=facing ? 1.:0.;frame->y=facing ? 0.:1.;return turret;
    };
    YR_ReferencesV1 refs{sizeof(refs)};
    refs.find=[](uint32_t kind,int32_t id,YR_ObjectRefV1* r)->int32_t {*r={7,11,id,kind};return 1;};
    refs.persist=[](const YR_ObjectRefV1* r,YR_SavedObjectV1* k)->int32_t {*k={r->kind,0,r->id};return 1;};
    refs.bind=[](const YR_SavedObjectV1* k,YR_ObjectRefV1* r)->int32_t {*r={7,11,k->identity,k->kind};return 1;};
    YR_BEventV1 e{sizeof(e)};
    e.owner.generation=7;e.actor={7,3,101,YR_TECHNO_UNIT};e.target={7,4,102,YR_TECHNO_UNIT};e.instance=123;
    e.stage=YR_B_INITIAL;e.tick=50;e.position=from;e.data.flight.destination=aim;e.data.flight.warhead=1;
    YR_BReplyV1 v{sizeof(v)};
    YR_SidebarConfigV2 ini{"",nullptr,[](void*,uint32_t layer,const char*,const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer!=YR_INI_RULES) return 0;
        const char* value=!std::strcmp(key,"Trajectory.Engrave.SourceCoord") ? "-200,0" :
            !std::strcmp(key,"Trajectory.Engrave.TargetCoord") ? "200,0" :
            !std::strcmp(key,"Trajectory.AllowFirerTurning") ? "no" :
            !std::strcmp(key,"Trajectory.Engrave.AttachToTarget") || !std::strcmp(key,"Trajectory.Engrave.UpdateDirection") ||
            !std::strcmp(key,"Inaccurate") || !std::strcmp(key,"FlakScatter") ? "yes":nullptr;
        return value ? std::snprintf(buf,cap,"%s",value) : 0;
    },nullptr};
    auto query=[](int32_t id,int32_t op,int32_t* a,int32_t* b)->int32_t {
        if (op==YR_SHOT_BURST) {*a=0;*b=2;return 1;}
        if (op!=YR_SHOT_GEOMETRY) return 0;
        *a=id==123 ? 0:1000;*b=id==123 ? 80:0;return 1;
    };
    StraightPath line;
    StraightPath::Pending pending{};
    Verify(!line.read({ini,"Test"},false,true) && line.read({ini,"Test"},false,true,false,query) &&
        line.launchFlags()==YR_SHOT_SCATTER,"Scatter requires launch service");
    Verify(line.decide(e,v,ops,pending) && std::abs(v.vy/v.vx-.08)<1.e-10,"Scatter velocity");
    auto tick=e;
    tick.stage=YR_B_PATH;tick.data.path={from,aim,v.vx,v.vy,v.vz};
    Verify(line.decide(tick,v,ops,pending) && v.dy==1031,"One stable offset on PATH");
    ParabolaPath arc;
    Verify(arc.read({ini,"Test"},query) && arc.launch(e,v) && std::abs(v.vy/v.vx-.08)<1.e-10,"Parabola scatter");
    MissilePath missile;
    MissileBook book;
    Verify(missile.read({ini,"Test"},query) && missile.birth(e,v,book,refs,ops) &&
        std::abs(v.vy/v.vx-.08)<1.e-10,"Missile scatter");
    StraightPath bomb;
    bomb.metrics=query;bomb.height=400;bomb.percent=.5;bomb.rotation=60;bomb.riseSpeed=100;
    bomb.speed=80.;bomb.snap=0;bomb.detonate=0;
    auto up=e;up.instance=124;
    Verify(bomb.decide(up,v,ops,pending) && v.value==YR_B_REQUEST_ROLLS,"Bombard rise draw");
    const double rolls[]{.5};
    up.data.rolls={{},1,rolls};
    Verify(StraightPath::resume(up,v,pending) && v.vy<0. && v.vz>0.,"Rotate ascent, preserve target");
    up.stage=YR_B_PATH;up.data.path={from,aim,v.vx,v.vy,v.vz};
    for (int n=0;n<8;++n) {
        Verify(bomb.decide(up,v,ops,pending),"Accept rotated rising path and turn");
        up.position={v.dx,v.dy,int32_t(v.count)};
        up.data.path.vx=v.vx;up.data.path.vy=v.vy;up.data.path.vz=v.vz;
    }
    Verify(v.vz<0. && std::abs(std::sqrt(v.vx*v.vx+v.vy*v.vy+v.vz*v.vz)-80.)<1.e-6,
        "Renormalize descent at the actual rotated apex");
    Verify(bomb.decide(up,v,ops,pending),"Continue rotated descent");
    // Use the same turn state for a sampled waypoint and a normal rise.
    ops.actor=[](const YR_TechnoRefV1*,int32_t,YR_BActorV1* a)->int32_t {
        a->position=moving;a->strength=100;return 1;
    };
    bomb.turnLead=true;bomb.leadLimit=3;
    for (bool gravity:{false,true}) {
        bomb.gravity=gravity ? 3.:0.;
        book.clear();moving=aim;
        const Point middle{1524,1024,400};
        auto round=e;round.instance=124;
        StraightLead::startTurn(bomb,round,ops,book,{7,11,124,YR_REF_BULLET},gravity ? &middle:nullptr);
        StraightPath::Burst pair{0,2};
        BombardTurn rise;
        Verify(bomb.ascent(rise,from,middle,pair,0.),"Fixed launch basis");
        round.stage=YR_B_PATH;round.position=rise.end;
        round.data.path={from,aim,rise.x*rise.tail,rise.y*rise.tail,rise.z*rise.tail};
        moving.y+=10;
        auto& live=book.shots.at(124);
        Verify(StraightLead::turnStep(bomb,round,v,ops,live,pending) &&
            live.proposed.drift.y==aim.y+40 && live.data.phase==MissileBook::Sampled,"Predict at actual turn only");
        round.data.path.vx=v.vx;round.data.path.vy=v.vy;round.data.path.vz=v.vz;
        Verify(book.accept(round) && live.data.phase==MissileBook::Locked,"Commit turn once");
        round.position={v.dx,v.dy,int32_t(v.count)};
        ++round.tick;moving.y+=100;
        std::vector<uint8_t> image(MissileBook::bytes);
        const auto before=book.digest;
        Verify(book.save(image.data(),&refs),"Save locked apex");
        book.clear();
        Verify(MissileBook::read(image.data(),&book,&refs) && book.digest==before,"Restore three Bombard points");
        Verify(StraightLead::turnStep(bomb,round,v,ops,book.shots.at(124),pending) && v.vz<0. &&
            book.shots.at(124).data.drift.y==aim.y+40,"Apex correction does not follow later moves");
    }
    book.clear();moving=aim;
    VirtualPath engrave;
    Verify(engrave.read({ini,"Test"},false) && engrave.attach && engrave.updateDirection &&
        !engrave.allowTurning && engrave.begin(e,v,ops,book,refs) && v.dx==1824,"Attached Engrave start");
    auto create=e;
    create.stage=YR_B_CREATE;create.position={v.dx,v.dy,int32_t(v.count)};
    create.data.flight.vx=v.vx;create.data.flight.vy=v.vy;create.data.flight.vz=v.vz;
    engrave.begin(create,v,ops,book,refs);
    auto flight=e;flight.stage=YR_B_FLIGHT;
    Verify(!engrave.update(flight,v,ops,book,refs,&axes),"Facing inside firing cone");
    facing=false;
    Verify(engrave.update(flight,v,ops,book,refs,&axes) && v.value==YR_B_REMOVE,"Turning interrupts sweep silently by default");
    tick.position=create.position;tick.data.path={from,aim,100.,0.,0.};
    moving={1024,2024,0};
    Verify(engrave.update(tick,v,ops,book,refs,&axes) && v.dx==1024 && v.dy==1924,"Rotate around moving center");
    tick.data.path.vx=v.vx;tick.data.path.vy=v.vy;tick.data.path.vz=v.vz;
    Verify(book.accept(tick),"Commit moving center");
    std::vector<uint8_t> data(MissileBook::bytes);
    const auto digest=book.digest;
    Verify(book.save(data.data(),&refs),"Save attached sweep");
    book.clear();
    Verify(MissileBook::read(data.data(),&book,&refs) && book.digest==digest,"Restore sweep phase");
    tick.position={v.dx,v.dy,0};++tick.tick;tick.target={};
    Verify(engrave.update(tick,v,ops,book,refs,&axes) && v.dx==1024 && v.dy==2024,"Keep last center after target loss");
    book.clear();
    VirtualPath trace;
    trace.trace=true;trace.follow=false;trace.life=40;trace.offset.attach={50,0,0};
    moving=aim;
    Verify(trace.begin(e,v,ops,book,refs),"Tracing launch");
    create.position=from;create.data.flight.vx=0;
    trace.begin(create,v,ops,book,refs);
    moving={1024,2024,0};tick.target=e.target;tick.position=from;
    Verify(trace.update(tick,v,ops,book,refs,&axes) && v.dx==1024 && v.dy==1074,
        "Connection rotates toward target while centered on firer");

    {
        auto child=trace;
        static int port;
        child.metrics=[](int32_t,int32_t op,int32_t* a,int32_t* b)->int32_t {
            if (op!=YR_SHOT_DISPERSE) return 0;
            *a=1;*b=port;return 1;
        };
        child.speed=2000.;child.offset.attach={};
        auto path=tick;
        path.position=path.data.path.source={1524,1024,320};
        book.shots.at(e.instance).data.chase=200;
        port=0;
        Verify(child.update(path,v,ops,book,refs,&axes) && v.dx==1324 && v.count==192,
            "Detached trace uses launch XY for range and scales height");
        port=1;
        Verify(child.update(path,v,ops,book,refs,&axes) && v.dx==1024 && !v.count,
            "UseDisperseCoord retains the live origin");
    }
    static int mode;
    mode=0;
    YR_TechnoReaderV1 links{sizeof(links)};
    links.read_link=[](const YR_TechnoRefV1* a,int relation,YR_ActorLinkV1* out)->int32_t {
        if (relation!=YR_LINK_TRANSPORTER) return YR_TECHNO_INVALID;
        *out={};
        if (a->id==101 && mode!=1) *out={{7,8,103,YR_TECHNO_UNIT},1};
        if (a->id==103) *out={{7,9,mode==2 ? 105:mode==3 ? 101:104,YR_TECHNO_UNIT},1};
        return YR_TECHNO_OK;
    };
    book.clear();
    moving=aim;
    trace.offset.attach={};
    trace.speed=64.;
    trace.continueWithoutFirer=true;
    Verify(trace.begin(e,v,ops,book,refs,-1,&links),"Nested vehicle launch");
    trace.begin(create,v,ops,book,refs,-1,&links);
    Verify(book.shots.at(123).data.firer==104,"Track outermost carrier");
    Verify(trace.update(tick,v,ops,book,refs,&axes,&links) && v.dx==1088,"Chase carrier, not passenger");
    Verify(book.save(data.data(),&refs),"Save carrier association");
    book.clear();
    Verify(MissileBook::read(data.data(),&book,&refs) && !trace.update(flight,v,ops,book,refs,&axes,&links),
        "Carrier survives restore");
    mode=1;
    Verify(trace.update(flight,v,ops,book,refs,&axes,&links) && v.value==YR_B_EXPLODE,"Disembarking ends attachment");
    mode=2;
    Verify(trace.update(flight,v,ops,book,refs,&axes,&links),"Changing outer carrier ends attachment");
    mode=3;
    Verify(!VirtualPath::surfaceFirer(e.actor,&links).registration,"Cyclic transport links rejected");
    links.struct_size=offsetof(YR_TechnoReaderV1,read_link);
    Verify(VirtualPath::surfaceFirer(e.actor,&links).id==101,"Older reader keeps direct actor");

    YR_SidebarConfigV2 combo{"",nullptr,[](void*,uint32_t layer,const char*,const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer!=YR_INI_RULES) return 0;
        const char* value=!std::strcmp(key,"RetargetRadius") ? "3" :
            !std::strcmp(key,"ProximityImpact") ? "-1" : !std::strcmp(key,"DisperseCycle") ? "2" :
            !std::strcmp(key,"Trajectory.Bombard.Height") ? "256" :
            !std::strcmp(key,"Trajectory.Bombard.NoLaunch") || !std::strcmp(key,"Trajectory.LeadTimeCalculate") ? "yes":nullptr;
        return value ? std::snprintf(buf,cap,"%s",value):0;
    },nullptr};
    VirtualPath combined;
    Verify(!combined.read({combo,"Test"},false,query,false),"Retarget requires flight service");
    Verify(combined.read({combo,"Test"},false,query,true) && combined.retarget && combined.silent,
        "Engrave can combine proximity, retarget and disperse");
    book.clear();
    Verify(combined.begin(e,v,ops,book,refs),"Engrave retarget launch");
    create.data.flight.vx=v.vx;create.data.flight.vy=v.vy;
    combined.begin(create,v,ops,book,refs);
    tick.tick=50;tick.data.path.destination={1024,2024,0};
    Verify(combined.update(tick,v,ops,book,refs,&axes) && v.dx==1024 && v.dy==1124,
        "Use host replacement destination after target loss");
    StraightPath drop;
    Verify(drop.read({combo,"Test"},true,false,false,query) && !drop.riseSpeed && !drop.turnLead &&
        drop.launchFlags()==YR_SHOT_DROP_LEAD,"NoLaunch requests postponed lead only");
    book.clear();
    const YR_ObjectRefV1 key{7,11,123,YR_REF_BULLET};
    book.start(key,50);
    const Point apex{1040,1040,300};
    Verify(!book.bindDrop({7,12,123,YR_REF_BULLET},apex),"Reject recycled drop");
    Verify(book.bindDrop(key,apex) && !book.bindDrop(key,apex),"Single deferred waypoint");
    Verify(book.save(data.data(),&refs),"Save postponed shot");
    const auto dropDigest=book.digest;
    book.clear();flight.tick=53;
    Verify(MissileBook::read(data.data(),&book,&refs) && book.digest==dropDigest &&
        book.expired(flight,3,refs) && book.shots.at(123).data.aim.z==300,"Birth time survives postponed launch");
    StraightPath fixed;
    fixed.height=400;fixed.gravity=3.;fixed.percent=.5;
    fixed.metrics=[](int32_t,int32_t op,int32_t* z,int32_t* roll)->int32_t {
        if (op!=YR_SHOT_APEX) return 0;
        *z=450;*roll=0;return 1;
    };
    auto high=e;
    high.data.flight.destination.z=200;
    Verify(fixed.decide(high,v,ops,pending) && int(v.count)==450,"Original altitude survives target correction");
    fixed.scatter.shift=.25;
    fixed.metrics=[](int32_t,int32_t op,int32_t* z,int32_t* roll)->int32_t {
        if (op!=YR_SHOT_APEX) return 0;
        *z=450;*roll=31;return 1;
    };
    high.original=YR_B_HAS_RANGED;
    Verify(fixed.decide(high,v,ops,pending) && v.value==YR_B_REQUEST_RANGES && v.count==1 &&
        v.ranges[0].low==31 && v.ranges[0].high==31,"Cached fraction consumes no second draw");
    const double samples[]{31};
    high.data.rolls={{},1,samples};
    Verify(fixed.rolled(high,v,pending) && int(v.count)==450,"Scatter shares host apex");
    BombardRoll linear;
    linear.linear=true;linear.shift=.25;linear.minimum=linear.maximum=30;
    BombardRoll::Ticket axis{};
    const double zero[]{15,30};
    Verify(linear.request(axis,from,aim,.10,false,v,15) && axis.count==2 &&
        linear.choose(axis,zero,.10,400,false) && axis.middle.x==from.x && axis.middle.y==from.y,
        "Zero axis omits the sign draw");
    const double negative[]{5,30,1};
    Verify(linear.request(axis,from,aim,.10,false,v,5) && axis.count==3 &&
        linear.choose(axis,negative,.10,400,false) && axis.middle.y==from.y-30,
        "Negative fraction still rotates the linear scatter axis");
}
