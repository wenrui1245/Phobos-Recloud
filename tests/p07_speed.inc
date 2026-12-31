// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/parabola_path.h"

// A negative distance keeps its radius and only changes the launch target.
// Straight pass-through has an independent signed-distance convention.
static void CheckGroundLockedArc()
{
    const YR_SidebarConfigV2 cfg{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer!=YR_INI_MAP) return 0;
        const char* value=!std::strcmp(key,"Trajectory.DetonationDistance") ? "-1" :
            !std::strcmp(key,"Trajectory.TargetSnapDistance") ? "0" :
            !std::strcmp(key,"Trajectory.Parabola.OpenFireMode") ? "Angle" :
            !std::strcmp(key,"Trajectory.Parabola.LaunchAngle") ? "65" :
            !std::strcmp(key,"Trajectory.Parabola.DetonationAngle") ? "0" :
            !std::strcmp(section,"Through") && !std::strcmp(key,"Trajectory.Straight.PassThrough") ? "yes" :
            !std::strcmp(key,"Trajectory.Bombard.Height") ? "500" : nullptr;
        return value ? std::snprintf(buf,cap,"%s",value) : 0;
    },nullptr};
    PhobosSimulation::ParabolaPath arc;
    Verify(arc.read({cfg,"Artillery"}) && arc.detonate==-256 && !arc.snap &&
        (arc.launchFlags()&YR_SHOT_GROUND_FOOT),"negative Parabola distance locks the initial target cell");
    PhobosSimulation::StraightPath shot,through,rise;
    Verify(!shot.read({cfg,"Straight"},false,true),"ordinary Straight validation stays strict");
    Verify(through.read({cfg,"Through"},false,true) && through.detonate==-256 &&
        !(through.launchFlags()&YR_SHOT_GROUND_FOOT),"pass-through has no cell lock");
    Verify(rise.read({cfg,"Bombard"},true) && (rise.launchFlags()&YR_SHOT_GROUND_FOOT),
        "Bombard shares the mobile-target rule");
}

// S66/V78. The first sampled position is after the first displacement.
// Keep the measured muzzle and configured speed, including the fractional part.
static void CheckP07ArcCoordinate()
{
    using PhobosSimulation::ParabolaPath;
    YR_SidebarConfigV2 cfg{"",nullptr,[](void*,uint32_t layer,const char* section,
            const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer!=YR_INI_MAP || std::strcmp(section,"Cannon")) return 0;
        const char* value=!std::strcmp(key,"Gravity") ? "0.000002" :
            !std::strcmp(key,"Floater") ? "yes" :
            !std::strcmp(key,"Trajectory.Speed") ? "6.160154" :
            !std::strcmp(key,"Trajectory.DetonationDistance") ? "0.125" :
            !std::strcmp(key,"Trajectory.TargetSnapDistance") ? "2" :
            !std::strcmp(key,"Trajectory.Parabola.OpenFireMode") ? "Speed" : nullptr;
        return value ? std::snprintf(buf,cap,"%s",value) : 0;
    },nullptr};
    ParabolaPath arc;
    // These shots do not bounce. Keep one live book across their launch and path ticks.
    PhobosSimulation::MissileBook flights{};
    YR_BOperationsV1 ops{};
    ops.surface=[](uint64_t,YR_BPointV1,YR_BSurfaceV1* tile)->int32_t {tile->height=832;return 1;};
    ops.actor=[](const YR_TechnoRefV1* target,int32_t,YR_BActorV1* state)->int32_t {
        if (target->id!=1040417) return 0;
        state->position={10112,16512,832};state->strength=751;return 1;
    };
    constexpr YR_BPointV1 from{10731,16512,932},to{10112,16512,832};
    YR_BEventV1 e{sizeof(e)};
    e.owner.generation=1;e.target={1,1,1040417,1};e.instance=1040500;
    e.stage=YR_B_INITIAL;e.position=from;e.data.flight.destination=to;e.data.flight.warhead=1009439;
    YR_BReplyV1 v{sizeof(v)};
    const bool launched=arc.read({cfg,"Cannon"}) && arc.decide(e,v,ops,flights,nullptr,nullptr) && v.value==YR_B_MANAGED;
    Verify(launched && std::abs(v.vx+6.160154)<1.e-13 && std::abs(v.vz+.9951276099305)<1.e-13,
        "P07 arc launch over 619 leptons");
    if (!launched) return;
    e.stage=YR_B_PATH;
    e.data.path={from,to,v.vx,v.vy,v.vz};
    auto move=[&]() {
        v={sizeof(v)};
        if (!arc.decide(e,v,ops,flights,nullptr,nullptr)) return false;
        e.position={v.dx,v.dy,int(v.count)};
        e.data.path.vx=v.vx;e.data.path.vy=v.vy;e.data.path.vz=v.vz;
        return true;
    };
    Verify(move() && v.value==YR_B_MANAGED && v.dx==10724 && v.dy==16512 && v.count==931,
        "P07 arc adds negative fractional components before truncation");
    // Feed the live velocity back for each of the 84 nonterminal steps.
    bool moving=true;
    for (int n=2;n<=84 && moving;++n) {
        moving=move() && v.value==YR_B_MANAGED;
        if (n==6) Verify(moving && v.dx==10689 && v.count==926 &&
            std::abs(v.vz+.995133609930499)<1.e-13,"P07 arc retains measured step six velocity");
    }
    Verify(moving && v.dx==10143 && v.count==848 && move() && v.value==YR_B_END_SEGMENT &&
        v.dx==10112 && v.dy==16512 && v.count==832,"P07 arc enters 32-lepton radius on step 85 and snaps");
}

static void CheckP07SpeedGravity()
{
    CheckGroundLockedArc();
    CheckP07ArcCoordinate();
    using PhobosSimulation::ParabolaPath;
    // Same geometry as ARC0. Only the projectile gravity and Floater change.
    struct Input {const char* gravity;const char* mode="Speed";} input{"0.000002"};
    YR_SidebarConfigV2 cfg{"",&input,[](void* user,uint32_t layer,const char* section,
            const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer!=YR_INI_RULES || std::strcmp(section,"ARC0")) return 0;
        const auto& row=*static_cast<const Input*>(user);
        const char* value=!std::strcmp(key,"Gravity") ? row.gravity :
            !std::strcmp(key,"Floater") ? "yes" :
            !std::strcmp(key,"Trajectory.Parabola.OpenFireMode") ? row.mode : nullptr;
        return value ? std::snprintf(buf,cap,"%s",value) : 0;
    },nullptr};
    const PhobosRules::Rules rules{cfg,"ARC0"};
    input.mode="Angle";
    Verify(!ParabolaPath{}.read(rules),"P07 fixed-angle solver keeps its strict 1e-6 bound");
    input={"0.0000000002"};
    Verify(!ParabolaPath{}.read(rules),"P07 effective gravity at BulletExt epsilon rejected");
    input={"0"};
    Verify(!ParabolaPath{}.read(rules),"P07 zero gravity does not register an arc");
    input={"0.0000000004"};
    ParabolaPath tinyGravity;
    Verify(tinyGravity.read(rules) && tinyGravity.gravity==2.e-10,"P07 Speed accepts gravity above BulletExt epsilon");
    input={"0.000002"};
    ParabolaPath plan;
    const bool bound=plan.read(rules);
    Verify(bound && plan.gravity==1.e-6,"P07 Speed at solver bound halves Floater once");
    if (!bound) return;

    // These shots do not bounce. Keep one live book across their launch and path ticks.
    PhobosSimulation::MissileBook flights{};
    YR_BOperationsV1 ops{};
    ops.surface=[](uint64_t,YR_BPointV1,YR_BSurfaceV1* tile)->int32_t {tile->height=700;return 1;};
    YR_BEventV1 e{sizeof(e)};
    e.stage=YR_B_INITIAL;e.position={10,10,1000};
    const YR_BPointV1 aim{410,10,1000};
    e.data.flight.destination=aim;e.data.flight.warhead=90;
    YR_BReplyV1 v{sizeof(v)};
    auto checkCombined=[&](const char* mode,double up) {
        input={"0.000002",mode};
        ParabolaPath combined;
        YR_BReplyV1 reply{sizeof(reply)};
        Verify(combined.read(rules) && combined.decide(e,reply,ops,flights,nullptr,nullptr) &&
            reply.value==YR_B_MANAGED && reply.vx==100. && !reply.vy &&
            std::abs(reply.vz-(up+5.e-7))<1.e-12,mode);
        input.gravity="0.0000000002";
        Verify(!ParabolaPath{}.read(rules),"P07 combined mode rejects effective epsilon");
    };
    checkCombined("SpeedAndHeight",std::sqrt(2.e-6*600.));
    checkCombined("SpeedAndAngle",100./std::sqrt(3.));
    input={"0.000002"};
    Verify(plan.decide(e,v,ops,flights,nullptr,nullptr) && v.value==YR_B_MANAGED && v.vx==100 && !v.vy &&
        std::abs(v.vz-2.5e-6)<1.e-18,"P07 Speed launch includes half a tick");
    e.stage=YR_B_PATH;e.data.path={e.position,aim,v.vx,v.vy,v.vz};
    auto advance=[&](const ParabolaPath& current) {
        v={sizeof(v)};
        if (!current.decide(e,v,ops,flights,nullptr,nullptr)) return false;
        e.position={v.dx,v.dy,int(v.count)};
        e.data.path.vz=v.vz;
        return true;
    };
    Verify(advance(plan) && v.value==YR_B_MANAGED && v.dx==110 && std::abs(v.vz-1.5e-6)<1.e-18,
        "P07 first arc step preserves fractional gravity");
    ParabolaPath fresh;
    Verify(fresh.read(rules) && advance(fresh) && v.value==YR_B_MANAGED && v.dx==210 &&
        std::abs(v.vz-5.e-7)<1.e-18,"P07 fresh plan resumes with host velocity");
    Verify(advance(fresh) && v.value==YR_B_END_SEGMENT && v.dx==410 && v.dy==10 && v.count==1000 &&
        std::abs(v.vz+5.e-7)<1.e-18,"P07 downward speed and terminal snap");
}
