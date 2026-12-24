// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "straight_path.h"
#include <numbers>

namespace PhobosSimulation {
// Mix ParabolaTrajectory::CalculateBulletVelocityRightNow. This branch
// uses the host's persistent velocity and does not own bounce history.
struct ParabolaPath : StraightPath {
    enum Mode {Speed,Height,Angle,SpeedAndHeight,HeightAndAngle,SpeedAndAngle} mode=Speed;
    double radians{},threshold{};
    int rise{};
    bool read(const PhobosRules::Rules& c) {
        using namespace PhobosRules;
        if (!StraightPath::read(c,false) || c.number("Trajectory.Parabola.BounceTimes",0,INT_MIN,INT_MAX) ||
            !c.flag("PassThroughBuilding",1) || !c.flag("PassThroughVehicles",1)) return false;
        char key[64]{};
        const auto result=c.text("Trajectory.Parabola.OpenFireMode",key);
        if (result==Result::Invalid) return false;
        if (result==Result::Applied) {
            if (!_stricmp(key,"Height")) mode=Height;
            else if (!_stricmp(key,"Angle")) mode=Angle;
            else if (!_stricmp(key,"SpeedAndHeight")) mode=SpeedAndHeight;
            else if (!_stricmp(key,"HeightAndAngle")) mode=HeightAndAngle;
            else if (!_stricmp(key,"SpeedAndAngle")) mode=SpeedAndAngle;
            else if (_stricmp(key,"Speed")) return false;
        }
        gravity=Rules{c.ini,"AudioVisual"}.number("Gravity",3,0,32767);
        if (YRpp::Ini::Read<80>(c.ini,c.section,"Gravity",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v){return Text::ParseReal(v,gravity);})==Result::Invalid) return false;
        if (c.flag("Floater",0)) gravity*=.5;
        rise=c.number("Trajectory.Parabola.ThrowHeight",600,1,32767);
        double angle=c.real("Trajectory.Parabola.LaunchAngle",30.,-360.,360.);
        if ((mode==HeightAndAngle && (angle<=0. || angle>=90.)) ||
            (mode==SpeedAndAngle && std::abs(angle)>=90.)) angle=30.;
        radians=angle*std::numbers::pi/180.;
        threshold=c.real("Trajectory.Parabola.DetonationAngle",-90.,-360.,360.);
        trigger=c.number("Trajectory.DetonationHeight",-1,-1,32767);
        early=c.flag("Trajectory.EarlyDetonation",0)!=0;
        // All three fixed horizontal speed modes bypass SolveFixedAngleVelocity.
        // Leave the existing bounds for variable horizontal speeds unchanged.
        const bool fixedSpeed=mode==Speed || mode==SpeedAndHeight || mode==SpeedAndAngle;
        return gravity>(fixedSpeed ? 1.e-10 : 1.e-6) && gravity<=32767.;
    }
    bool launch(const YR_BEventV1& e,YR_BReplyV1& out) const {
        const auto a=e.position,b=e.data.flight.destination;
        if (e.data.flight.warhead<0 || !valid(a) || !valid(b)) return false;
        const double x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
        const double d=std::sqrt(x*x+y*y);
        if (d<1.) return false;
        const double peak=rise+(std::max)(0.,z);
        double mult=speed/d,up=0.;
        switch (mode) {
        case Height:
        case SpeedAndHeight:
        case HeightAndAngle:
            up=std::sqrt(2.*gravity*peak);
            if (mode==Height)
                mult=1./(std::sqrt(2.*peak/gravity)+std::sqrt(2.*(peak-z)/gravity));
            if (mode==HeightAndAngle) mult=(up/std::tan(radians))/d;
            break;
        case Angle: {
            const double cos=std::cos(radians),term=d*std::tan(radians)-z;
            if (cos<1.e-6 || term<=1.e-6) return false;
            const double v=std::sqrt(gravity*d*d/(2.*cos*cos*term));
            up=v*std::sin(radians);mult=v*cos/d;
            break;
        }
        case SpeedAndAngle: up=speed*std::tan(radians);break;
        case Speed: up=z*mult+gravity*d/(2.*speed);break;
        }
        // Gravity is applied before each committed movement, including
        // the first, so compensate by half a tick at launch.
        up+=gravity*.5;
        if (!(mult>0. && mult*d<256. && std::abs(up)<=32767.)) return false;
        out.value=YR_B_MANAGED;out.vx=x*mult;out.vy=y*mult;out.vz=up;
        return true;
    }
    bool decide(const YR_BEventV1& e,YR_BReplyV1& out,const YR_BOperationsV1& ops) const {
        if (e.stage==YR_B_INITIAL) return launch(e,out);
        if (e.stage!=YR_B_PATH) return false;
        const auto& p=e.data.path;
        const auto at=e.position;
        if (!valid(at) || !valid(p.source) || !valid(p.destination)) return false;
        double x=p.vx,y=p.vy,z=p.vz-gravity;
        const double horizontal=std::sqrt(x*x+y*y);
        if (!(horizontal>0. && horizontal<256. && std::abs(z)<=32767.)) return false;
        // OnVelocityUpdate supplies a double displacement to the native move.
        // Truncate the new position, or a descending fraction can stall above aim.
        Point next{int(at.x+x),int(at.y+y),int(at.z+z)};
        YR_BSurfaceV1 tile{sizeof(tile)};
        if (!valid(next) || ops.surface(e.owner.generation,next,&tile)!=1 || tile.struct_size<sizeof(tile) ||
            tile.height < -32767 || tile.height>32767) return false;
        const int dz=next.z-p.source.z;
        const bool byHeight=trigger>=0 && (early ? dz>trigger : z<1.e-10 && dz<trigger);
        const bool byAngle=std::abs(threshold)<1.e-10 ? z<1.e-10 :
            std::abs(threshold)<90. && z/horizontal<std::tan(threshold*std::numbers::pi/180.);
        // No bounce: clamp a descending crossing instead of submitting
        // a point below the floor. Keep the old 16-lepton test on ascent.
        const bool ground=tile.height>=next.z+16 || (z<0. && next.z<=tile.height);
        if (ground) next.z=tile.height;
        out.vx=x;out.vy=y;out.vz=z;
        out.dx=next.x;out.dy=next.y;out.count=uint32_t(next.z);
        out.value=ground || byHeight || byAngle || squared(next,p.destination)<double(detonate)*detonate ?
            YR_B_END_SEGMENT : YR_B_MANAGED;
        if (!ground) snapEnd(e,out,ops);
        return true;
    }
};
}
