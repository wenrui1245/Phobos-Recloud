// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "bombard_turn.h"
#include "bombard_roll.h"
#include "yrpp_b_api.h"
#include <cmath>
#include <climits>
#include <cstring>

namespace PhobosSimulation {
// Mix StraightTrajectory::FireTrajectory and OnDetonateUpdate.
// Direct fire locks its aim once, after an optional two-sample lead.
struct StraightPath {
    using Point=YR_BPointV1;
    double speed=100.;
    int detonate=102,snap=128;
    struct Pending {
        uint64_t generation{};
        int id{},type{},tick{};
        Point origin{};
        double vx{},vy{},vz{};
        bool ascent{};
        BombardRoll::Ticket ticket{};
    };
    double height{},percent=1.,gravity{};
    int trigger=-1;
    bool early{},through{},lead{};
    int leadLimit{};
    int riseSpeed{};
    BombardRoll scatter;
    bool read(const PhobosRules::Rules& c,bool bombard,bool direct=false,bool homing=false) {
        using namespace PhobosRules;
        auto real=[&](const char* key,double& number) {
            return YRpp::Ini::Read<80>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view v){return Text::ParseReal(v,number) && std::isfinite(number);})!=Result::Invalid;
        };
        auto distance=[&](const char* key,int& out,bool signedRange=false) {
            double cells=double(out)/256.;
            if (!real(key,cells) || cells<(signedRange ? -32767. : 0.) || cells>32767.) return false;
            out=int(cells*256.);
            return true;
        };
        double rotate=0.;
        char offset[96]{};
        const auto result=c.text("Trajectory.OffsetCoord",offset);
        if (result==Result::Invalid || (!bombard && result==Result::Applied && std::strcmp(offset,"0,0,0"))) return false;
        through=c.flag("Trajectory.Straight.PassThrough",0)!=0;
        lead=direct && !bombard && !homing && c.flag("Trajectory.LeadTimeCalculate",0);
        if (lead) leadLimit=c.number("Trajectory.LeadTimeMaximum",0,0,INT_MAX);
        if ((through && (!direct || c.flag("ApplyRangeModifiers",0))) ||
            (!direct && !bombard && !homing && c.flag("Trajectory.LeadTimeCalculate",0)) ||
            c.number("Trajectory.Straight.ConfineAtHeight",0,INT_MIN,INT_MAX)>0 ||
            (!bombard && c.flag("Inaccurate",0)) || c.flag("Parachuted",0) ||
            c.flag("FlakScatter",0) || c.flag("Inviso",0) ||
            c.flag("Arcing",0) || c.flag("Vertical",0) || c.number("ROT",0,INT_MIN,INT_MAX) ||
            !real("Trajectory.RotateCoord",rotate) || (!bombard && !homing && rotate!=0.)) return false;
        if (!real("Trajectory.Speed",speed) || !distance("Trajectory.DetonationDistance",detonate,through) ||
            !distance("Trajectory.TargetSnapDistance",snap)) return false;
        if (bombard) {
            // Do not approximate ranged
            // integer draws with uniform doubles or synthesize animations.
            auto& shift=scatter.shift;
            if (!c.flag("Trajectory.Bombard.NoLaunch",0)) {
                if (speed<2. || speed>32767. || speed!=std::trunc(speed)) return false;
                riseSpeed=int(speed);
            }
            if (!real("Trajectory.Bombard.Height",height) || height<1. || height>32767. ||
                !real("Trajectory.Bombard.FallPercent",percent) || percent<0. || percent>1. ||
                !real("Trajectory.Bombard.FallPercentShift",shift) || shift<0. || shift>1.) return false;
            trigger=c.number("Trajectory.DetonationHeight",-1,-1,32767);
            early=c.flag("Trajectory.EarlyDetonation",0)!=0;
            if (!distance("Trajectory.Bombard.FallScatter.Min",scatter.minimum) ||
                !distance("Trajectory.Bombard.FallScatter.Max",scatter.maximum) || scatter.minimum>scatter.maximum) return false;
            scatter.linear=c.flag("Trajectory.Bombard.FallScatter.Linear",0)!=0;
            if (scatter.linear && shift>0. && percent<=shift) return false;
            if (c.flag("Trajectory.Bombard.FreeFallOnTarget",1)) {
                gravity=Rules{c.ini,"AudioVisual"}.number("Gravity",3,1,32767);
                if (!real("Gravity",gravity)) return false;
                if (c.flag("Floater",0)) gravity*=.5;
                return gravity>=1. && gravity<=32767.;
            }
            if (!real("Trajectory.Bombard.FallSpeed",speed) ||
                !distance("Trajectory.Bombard.FallScatter.Min",scatter.minimum) ||
                !distance("Trajectory.Bombard.FallScatter.Max",scatter.maximum) ||
                scatter.minimum>scatter.maximum) return false;
            scatter.linear=c.flag("Trajectory.Bombard.FallScatter.Linear",0)!=0;
            if (scatter.linear && shift>0. && percent<=shift) return false;
        }
        return speed>=(direct ? 1. : 2.) && speed<=32767.;
    }
    static double squared(Point a,Point b) {
        const double x=double(a.x)-b.x,y=double(a.y)-b.y,z=double(a.z)-b.z;
        return x*x+y*y+z*z;
    }
    static bool valid(Point p) {
        return p.x>=0 && p.y>=0 && p.x<=INT_MAX-32767 && p.y<=INT_MAX-32767 &&
            p.z>=-32767 && p.z<=32767;
    }
    bool heightLimit(Point next,Point muzzle) const {
        return height && trigger>=0 && (early ? next.z-muzzle.z>trigger : next.z-muzzle.z<trigger);
    }
    static bool resume(const YR_BEventV1& e,YR_BReplyV1& out,Pending& pending) {
        const auto p=pending;
        pending={};
        const auto& rolls=e.data.rolls;
        if (e.stage!=YR_B_INITIAL || p.generation!=e.owner.generation || p.id!=e.instance ||
            p.type!=e.type_index || p.tick!=e.tick || rolls.count!=1 || !rolls.samples ||
            !(rolls.samples[0]>=0. && rolls.samples[0]<=1.)) return false;
        out.value=p.ascent ? YR_B_MANAGED : YR_B_MANAGED_ORIGIN;
        out.dx=p.origin.x;out.dy=p.origin.y;out.count=uint32_t(p.origin.z);
        out.vx=p.vx;out.vy=p.vy;out.vz=p.vz;
        return true;
    }
    bool rolled(const YR_BEventV1& e,YR_BReplyV1& out,Pending& pending) const {
        auto& t=pending.ticket;
        const auto& rolls=e.data.rolls;
        if (!t.count || t.accepted || e.stage!=YR_B_INITIAL || pending.generation!=e.owner.generation ||
            pending.id!=e.instance || pending.type!=e.type_index || pending.tick!=e.tick ||
            rolls.count!=t.count || !scatter.choose(t,rolls.samples,percent,height,gravity!=0. && !riseSpeed)) return false;
        Point origin=t.middle;
        if (riseSpeed) {
            BombardTurn turn;
            if (!turn.calculate(t.muzzle,t.middle,riseSpeed) || !valid(turn.end) || turn.end.z<=t.target.z) return false;
            origin=t.muzzle;
            pending.vx=turn.x;pending.vy=turn.y;pending.vz=turn.z;
        } else if (!gravity) {
            const double d=std::sqrt(squared(origin,t.target));
            if (d<1. || d>=INT_MAX-1.) return false;
            const double scale=speed/d;
            pending.vx=(t.target.x-origin.x)*scale;
            pending.vy=(t.target.y-origin.y)*scale;
            pending.vz=(t.target.z-origin.z)*scale;
        }
        t.accepted=true;pending.origin=origin;
        out.value=riseSpeed ? YR_B_MANAGED : YR_B_MANAGED_ORIGIN;
        out.dx=origin.x;out.dy=origin.y;out.count=uint32_t(origin.z);
        out.vx=pending.vx;out.vy=pending.vy;out.vz=pending.vz;
        return true;
    }
    // Propose a snap before the host clips fuel and barriers. TERMINAL
    // must never move an accepted collision to the other side of a wall.
    void snapEnd(const YR_BEventV1& e,YR_BReplyV1& out,const YR_BOperationsV1& ops) const {
        if (through || !snap || out.value!=YR_B_END_SEGMENT) return;
        Point target=e.data.path.destination;
        if (e.target.id>0) {
            YR_BActorV1 current{sizeof(current)};
            if (!e.target.registration || e.target.generation!=e.owner.generation ||
                !ops.actor || ops.actor(&e.target,-1,&current)!=1 || current.struct_size<sizeof(current) ||
                current.strength<=0) return;
            target=current.position;
        }
        if (!valid(target) || squared({out.dx,out.dy,int32_t(out.count)},target)>double(snap)*snap) return;
        out.dx=target.x;out.dy=target.y;out.count=uint32_t(target.z);
    }
    bool decide(const YR_BEventV1& e,YR_BReplyV1& out,const YR_BOperationsV1& ops,Pending& pending,const Point* sampled=nullptr,
                const Point* lockedAim=nullptr,bool launchingLead=false) const {
        const auto here=e.position;
        if (!valid(here)) return false;
        const bool launch=e.stage==YR_B_INITIAL;
        if (!launch && e.stage!=YR_B_PATH) return false;
        if (launch && e.data.flight.warhead<0) return false;
        const auto muzzle=launch ? here : e.data.path.source;
        auto from=muzzle;
        const auto to=launch ? e.data.flight.destination : lockedAim ? *lockedAim : e.data.path.destination;
        if (!valid(from) || !valid(to)) return false;
        bool turning=false;
        if (height) {
            if (launch && scatter.needed()) {
                if (e.original<0 || !(e.original&YR_B_HAS_RANGED)) return false;
                pending={e.owner.generation,e.instance,e.type_index,e.tick};
                return scatter.request(pending.ticket,muzzle,to,percent,gravity!=0. && !riseSpeed,out);
            }
            const double z=sampled ? double(sampled->z) : height+std::lerp(double(muzzle.z),double(to.z),percent);
            if (z>32767. || z<-32767.) return false;
            from.z=int(z);
            if (gravity) {
                int apex=from.z;
                if (riseSpeed) {
                    Point middle=sampled ? *sampled : Point{muzzle.x+int((to.x-muzzle.x)*percent),
                        muzzle.y+int((to.y-muzzle.y)*percent),from.z};
                    BombardTurn turn;
                    if (!turn.calculate(muzzle,middle,riseSpeed) || !valid(turn.end) || turn.end.z<=to.z) return false;
                    apex=turn.end.z;
                    if (launch) {
                        // CalculateMiddleCoords consumes its angle draw even when scatter is zero.
                        pending={e.owner.generation,e.instance,e.type_index,e.tick,muzzle,turn.x,turn.y,turn.z,true};
                        out.value=YR_B_REQUEST_ROLLS;out.count=1;out.selection=nullptr;return true;
                    }
                    const auto& p=e.data.path;
                    if (p.vx==turn.x && p.vy==turn.y && p.vz==turn.z) {
                        if (!turn.rising(here,muzzle,out)) return false;
                        Point next{out.dx,out.dy,int32_t(out.count)};
                        if (!valid(next)) return false;
                        out.value=(early && heightLimit(next,muzzle)) || squared(next,to)<double(detonate)*detonate ?
                            YR_B_END_SEGMENT:YR_B_MANAGED;
                        snapEnd(e,out,ops);return true;
                    }
                    if (here.x==turn.end.x && here.y==turn.end.y && here.z==turn.end.z &&
                        p.vx==turn.x*turn.tail && p.vy==turn.y*turn.tail && p.vz==turn.z*turn.tail) {
                        out.value=YR_B_MANAGED_ORIGIN;out.dx=to.x;out.dy=to.y;out.count=uint32_t(apex);
                        out.vx=out.vy=out.vz=0.;return true;
                    }
                }
                // BombardTrajectory::BulletVelocityChange accelerates before
                // moving. The remaining budget is height above aim + 1.
                if (apex<=to.z) return false;
                if (launch) {
                    out.value=YR_B_MANAGED_ORIGIN;out.dx=to.x;out.dy=to.y;out.count=uint32_t(apex);
                    out.vx=out.vy=out.vz=0.;return true;
                }
                const auto& path=e.data.path;
                if (here.x!=to.x || here.y!=to.y || here.z>apex || here.z<to.z-1 ||
                    path.vx!=0. || path.vy!=0. || !(path.vz<=0. && path.vz>=-32767.) ||
                    (path.vz==0.)!=(here.z==apex)) return false;
                const int remaining=here.z-to.z+1;
                const double fall=gravity-path.vz;
                const double step=fall>remaining ? double(remaining) : fall;
                Point next{here.x,here.y,here.z-int(step)};
                if (step>32767. || !valid(next)) return false;
                out.dx=next.x;out.dy=next.y;out.count=uint32_t(next.z);
                out.vx=out.vy=0.;out.vz=-step;
                out.value=fall>remaining || squared(next,to)<double(detonate)*detonate || heightLimit(next,muzzle)
                    ? YR_B_END_SEGMENT : YR_B_MANAGED;
                snapEnd(e,out,ops);
                return true;
            }
            if (sampled) from=*sampled;
            else {
                from.x+=int((to.x-muzzle.x)*percent);
                from.y+=int((to.y-muzzle.y)*percent);
            }
            if (riseSpeed) {
                BombardTurn turn;
                if (!turn.calculate(muzzle,from,riseSpeed) || !valid(turn.end) || turn.end.z<=to.z) return false;
                if (launch) {
                    pending={e.owner.generation,e.instance,e.type_index,e.tick,muzzle,turn.x,turn.y,turn.z,true};
                    out.value=YR_B_REQUEST_ROLLS;out.count=1;out.selection=nullptr;
                    return true;
                }
                const auto& p=e.data.path;
                if (p.vx==turn.x && p.vy==turn.y && p.vz==turn.z) {
                    if (!turn.rising(here,muzzle,out)) return false;
                    Point next{out.dx,out.dy,int32_t(out.count)};
                    if (!valid(next)) return false;
                    out.value=(early && heightLimit(next,muzzle)) || squared(next,to)<double(detonate)*detonate
                        ? YR_B_END_SEGMENT : YR_B_MANAGED;
                    snapEnd(e,out,ops);
                    return true;
                }
                from=turn.end;
                turning=here.x==from.x && here.y==from.y && here.z==from.z &&
                    p.vx==turn.x*turn.tail && p.vy==turn.y*turn.tail && p.vz==turn.z*turn.tail;
            }
        }
        const double distance=std::sqrt(squared(from,to));
        if (!(distance>=1. && distance<INT_MAX-1.)) return false;
        int64_t budget=1+int64_t(distance);
        double dz=to.z-from.z, length=distance;
        if (through) {
            // Above 32 the original needs launch-time bridge and cell levels.
            if (std::abs(dz)>32.) return false;
            const double dx=to.x-from.x,dy=to.y-from.y;
            const double flat=std::sqrt(dx*dx+dy*dy);
            const double reach=detonate<0 ? flat-detonate : double(detonate);
            const double adjusted=reach ? dz*(flat/reach) : 0.;
            if (std::abs(adjusted)>INT_MAX) return false;
            dz=int(adjusted);
            length=std::sqrt(flat*flat+dz*dz);
            if (length<1.) return false;
            budget=detonate>0 ? 1LL+detonate : detonate<0 ? budget-detonate : INT_MAX;
            if (budget>INT_MAX) return false;
        }
        const double ratio=speed/length;
        const double x=(to.x-from.x)*ratio,y=(to.y-from.y)*ratio,z=dz*ratio;
        if (!int(x) && !int(y) && !int(z)) return false;
        if (launch) {
            if (height) {
                // CalculateMiddleCoords draws its angle even with zero
                // scatter radius. Only the derived scalars survive reentry.
                pending={e.owner.generation,e.instance,e.type_index,e.tick,from,x,y,z};
                out.value=YR_B_REQUEST_ROLLS;out.count=1;out.selection=nullptr;
                return true;
            }
            out.vx=x;out.vy=y;out.vz=z;out.value=YR_B_MANAGED;
            return true;
        }
        const auto& p=e.data.path;
        if (!turning && !launchingLead && (p.vx!=x || p.vy!=y || p.vz!=z)) return false;
        // Each accepted full step adds the same integer delta. Invert it
        // from the host's saved position, validating all components. Any
        // deflection or foreign velocity relinquishes control immediately.
        const int dx=int(x),dy=int(y),stepZ=int(z);
        const int64_t steps=dx ? (here.x-from.x)/dx : dy ? (here.y-from.y)/dy : (here.z-from.z)/stepZ;
        if (steps<0 || from.x+dx*steps!=here.x || from.y+dy*steps!=here.y || from.z+stepZ*steps!=here.z) return false;
        const int64_t remaining=budget-steps*int(speed);
        if (remaining<0) return false;
        const bool last=double(remaining)<speed;
        const double scale=last ? double(remaining)/speed : 1.;
        Point next{here.x+int(x*scale),here.y+int(y*scale),here.z+int(z*scale)};
        if (!valid(next)) return false;
        out.vx=x*scale;out.vy=y*scale;out.vz=z*scale;
        out.dx=next.x;out.dy=next.y;out.count=uint32_t(next.z);
        out.value=last || heightLimit(next,muzzle) || (!through && squared(next,to)<double(detonate)*detonate) ?
            YR_B_END_SEGMENT : YR_B_MANAGED;
        snapEnd(e,out,ops);
        return true;
    }
};
}
