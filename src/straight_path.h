// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "bombard_turn.h"
#include "bombard_roll.h"
#include "yrpp_b_api.h"
#include "yrpp_a_actions_api.h"
#include <cmath>
#include <numbers>
#include <algorithm>
#include <climits>
#include <cstring>

namespace PhobosSimulation {
// Mix StraightTrajectory::FireTrajectory and OnDetonateUpdate.
// Direct fire locks its aim once, after an optional two-sample lead.
struct StraightPath {
    using Point=YR_BPointV1;
    using Metrics=int32_t (__cdecl *)(int32_t,int32_t,int32_t*,int32_t*);
    static bool parse(const PhobosRules::Rules& c,const char* key,Point& v) {
        using namespace PhobosRules;
        return YRpp::Ini::Read<128>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view text) {
                auto component=[&](int& n) {
                    auto comma=text.find(',');
                    if (!Text::ParseInt(text.substr(0,comma),n) || n< -32767 || n>32767) return false;
                    text=comma==text.npos ? std::string_view{} : text.substr(comma+1);
                    return true;
                };
                if (text.empty() || text.back()==',' || !component(v.x) || !component(v.y)) return false;
                return text.empty() || (component(v.z) && text.empty());
            })!=Result::Invalid;
    }
    // Preserve the firing slot before the owner advances to another shot.
    struct Burst {
        int index{},count=1;
        // Ordinary shots use parity. A dispersed salvo keeps its parent's
        // side independently of each child's position in the fan.
        bool flip{};
        bool mirrored() const {return bool(index&1)!=flip;}
        int packed() const {return flip ? -1-index:index;}
    };
    bool shotBurst(int id,Burst& slot) const {
        Burst value{};
        if (!metrics || metrics(id,YR_SHOT_BURST,&value.index,&value.count)!=1 ||
            value.index<0 || value.count<1) return false;
        int side{},port{};
        if (metrics(id,YR_SHOT_DISPERSE,&side,&port)==1) {
            if (unsigned(side)>1 || unsigned(port)>1 || value.count>4096 || value.index>=value.count) return false;
            value.flip=bool(side)!=value.mirrored();
        }
        slot=value;
        return true;
    }
    Point aimOffset{},axis{0,0,1};
    double rotation{};
    bool mirror=true,local{},cliffs{};
    int confine{};
    bool shifted() const {return aimOffset.x || aimOffset.y || aimOffset.z;}
    bool inaccurate{};
    bool geometry() const {return !height && (shifted() || rotation!=0.);}
    uint32_t launchFlags() const {
        return (inaccurate ? YR_SHOT_SCATTER : height && rotation ? YR_SHOT_BOMBARD_FAN : 0) |
            (dropLead ? YR_SHOT_DROP_LEAD : 0) |
            (detonate<0 && !through ? YR_SHOT_GROUND_FOOT : 0);
    }
    bool spread(int id,Point& target) const {
        if (!inaccurate) return true;
        Point delta{};
        return metrics && metrics(id,YR_SHOT_GEOMETRY,&delta.x,&delta.y)==1 && translate(target,delta);
    }
    bool apex(int id,int& z,int& roll) const {
        int32_t high{},draw{};
        if (!metrics || metrics(id,YR_SHOT_APEX,&high,&draw)!=1) return true;
        if (high< -32767 || high>32767 || draw<0 || draw>int(scatter.shift*200.)) return false;
        z=high;roll=draw;
        return true;
    }
    bool fan(int id,Burst& slot,double& angle) const {
        if (!rotation) return true;
        int x{},y{};
        if (!shotBurst(id,slot) || metrics(id,YR_SHOT_GEOMETRY,&x,&y)!=1) return false;
        angle=std::atan2(double(y),double(x));
        return true;
    }
    bool ascent(BombardTurn& turn,Point start,Point middle,Burst slot,double bearing) const {
        return turn.calculate(start,middle,riseSpeed,[&](double& x,double& y,double& z) {
            if (rotation) spin(x,y,z,std::cos(bearing),std::sin(bearing),slot);
        });
    }
    bool capture(const YR_BEventV1& e,const YR_BOperationsV1& ops,Burst& slot) const {
        if (!rotation && !(mirror && aimOffset.y)) return true;
        if (shotBurst(e.instance,slot) || !e.actor.registration) return true;
        YR_BLauncherV1 launcher{{sizeof(launcher)}};
        if (e.actor.generation!=e.owner.generation || !ops.actor || ops.actor(&e.actor,-1,&launcher.base)!=1 ||
            launcher.base.struct_size<sizeof(launcher)) return false;
        slot={(std::max)(0,launcher.burst),(std::max)(1,launcher.weapon_burst)};
        return true;
    }
    Point displacement(double angle,Burst slot) const {
        const double c=std::cos(angle),s=std::sin(angle);
        const double side=mirror && slot.mirrored() ? -double(aimOffset.y):aimOffset.y;
        return {int(aimOffset.x*c+side*s),int(aimOffset.x*s-side*c),aimOffset.z};
    }
    static bool translate(Point& p,Point delta) {
        const int64_t x=int64_t(p.x)+delta.x,y=int64_t(p.y)+delta.y,z=int64_t(p.z)+delta.z;
        if (x<0 || y<0 || x>INT_MAX-32767 || y>INT_MAX-32767 || z< -32767 || z>32767) return false;
        p={int(x),int(y),int(z)};
        return true;
    }
    void spin(double& dx,double& dy,double& dz,double co,double si,Burst slot) const {
        if (!rotation || slot.count<=1) return;
        const int burst=slot.index;
        const bool odd=mirror && slot.mirrored();
        // Mix DisperseBurstSubstitution: paired mirror bursts share
        // their half-index. The inherited side reverses the rotation axis.
        double ax=axis.x*co+axis.y*si,ay=axis.x*si-axis.y*co,az=axis.z;
        const double norm=std::sqrt(ax*ax+ay*ay+az*az)*(odd ? -1.:1.);
        ax/=norm;ay/=norm;az/=norm;
        const double theta=rotation*(double(mirror ? burst/2:burst)/(slot.count-1.)-.5)*std::numbers::pi/180.;
        const double cs=std::cos(theta),sn=std::sin(theta),dot=ax*dx+ay*dy+az*dz;
        const double rx=dx*cs+(ay*dz-az*dy)*sn+ax*dot*(1.-cs);
        const double ry=dy*cs+(az*dx-ax*dz)*sn+ay*dot*(1.-cs);
        const double rz=dz*cs+(ax*dy-ay*dx)*sn+az*dot*(1.-cs);
        dx=rx;dy=ry;dz=rz;
    }
    Metrics metrics{};
    bool modifyRange{};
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
    bool early{},through{},lead{},turnLead{},dropLead{};
    int leadLimit{};
    int riseSpeed{};
    BombardRoll scatter;
    bool read(const PhobosRules::Rules& c,bool bombard,bool direct=false,bool homing=false,Metrics query=nullptr,bool parabola=false) {
        metrics=query;
        modifyRange=c.flag("ApplyRangeModifiers",0)!=0;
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
        mirror=c.flag("Trajectory.MirrorCoord",1)!=0;
        if ((!bombard && !parse(c,"Trajectory.OffsetCoord",aimOffset)) ||
            !parse(c,"Trajectory.AxisOfRotation",axis) ||
            !real("Trajectory.RotateCoord",rotation) || std::abs(rotation)>360. ||
            (rotation && ((!axis.x && !axis.y && !axis.z) || (bombard && !metrics)))) return false;
        inaccurate=!bombard && c.flag("Inaccurate",0)!=0;
        through=c.flag("Trajectory.Straight.PassThrough",0)!=0;
        lead=!bombard && !homing && c.flag("Trajectory.LeadTimeCalculate",0);
        if (lead) leadLimit=c.number("Trajectory.LeadTimeMaximum",0,0,INT_MAX);
        if (direct) {
            confine=c.number("Trajectory.Straight.ConfineAtHeight",0,0,32767);
            local=c.flag("PassDetonateLocal",0)!=0;
            cliffs=c.flag("SubjectToCliffs",0)!=0;
        }
        if ((through && !direct) || (direct && modifyRange && !query) ||
            c.flag("Parachuted",0) || (!query && (inaccurate || c.flag("FlakScatter",0) || c.flag("Inviso",0) ||
            c.flag("Arcing",0) || c.flag("Vertical",0) || c.number("ROT",0,INT_MIN,INT_MAX)))) return false;
        if (!real("Trajectory.Speed",speed) || !distance("Trajectory.DetonationDistance",detonate,through || bombard || parabola) ||
            !distance("Trajectory.TargetSnapDistance",snap)) return false;
        if (speed>=256.) confine=0;
        if (bombard) {
            // Do not approximate ranged
            // integer draws with uniform doubles or synthesize animations.
            auto& shift=scatter.shift;
            if (!c.flag("Trajectory.Bombard.NoLaunch",0)) {
                if (speed<2. || speed>32767. || speed!=std::trunc(speed)) return false;
                riseSpeed=int(speed);
                turnLead=c.flag("Trajectory.LeadTimeCalculate",0)!=0;
                if (turnLead) leadLimit=c.number("Trajectory.LeadTimeMaximum",0,0,INT_MAX);
            } else dropLead=query && c.flag("Trajectory.LeadTimeCalculate",0);
            if (!real("Trajectory.Bombard.Height",height) || height<1. || height>32767. ||
                !real("Trajectory.Bombard.FallPercent",percent) || percent<0. || percent>1. ||
                !real("Trajectory.Bombard.FallPercentShift",shift) || shift<0. || shift>1.) return false;
            trigger=c.number("Trajectory.DetonationHeight",-1,-1,32767);
            early=c.flag("Trajectory.EarlyDetonation",0)!=0;
            if (!distance("Trajectory.Bombard.FallScatter.Min",scatter.minimum) ||
                !distance("Trajectory.Bombard.FallScatter.Max",scatter.maximum) || scatter.minimum>scatter.maximum) return false;
            scatter.linear=c.flag("Trajectory.Bombard.FallScatter.Linear",0)!=0;
            if (!query && scatter.linear && shift>0. && percent<=shift) return false;
            if (c.flag("Trajectory.Bombard.FreeFallOnTarget",1)) {
                gravity=Rules{c.ini,"AudioVisual"}.number("Gravity",3,1,32767);
                if (!real("Gravity",gravity)) return false;
                if (c.flag("Floater",0)) gravity*=.5;
                return gravity>=1. && gravity<=32767.;
            }
            if (!real("Trajectory.Bombard.FallSpeed",speed)) return false;
        }
        // Missile carriers may deliberately disperse at the muzzle with
        // Speed=0. Mix gives these a tiny positive speed, not native flight.
        if (homing) speed=(std::max)(.001,speed);
        return speed>=(homing ? .001 : direct ? 1. : 2.) && speed<=32767.;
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
        Burst slot{};double angle=0.;
        if (!fan(e.instance,slot,angle)) return false;
        Point origin=t.middle;
        if (riseSpeed) {
            BombardTurn turn;
            if (!ascent(turn,t.muzzle,t.middle,slot,angle) || !valid(turn.end) || turn.end.z<=t.target.z) return false;
            origin=t.muzzle;
            pending.vx=turn.x;pending.vy=turn.y;pending.vz=turn.z;
        } else if (!gravity) {
            const double d=std::sqrt(squared(origin,t.target));
            if (d<1. || d>=INT_MAX-1.) return false;
            const double scale=speed/d;
            pending.vx=(t.target.x-origin.x)*scale;
            pending.vy=(t.target.y-origin.y)*scale;
            pending.vz=(t.target.z-origin.z)*scale;
            if (rotation) spin(pending.vx,pending.vy,pending.vz,std::cos(angle),std::sin(angle),slot);
        }
        t.accepted=true;pending.origin=origin;
        out.value=riseSpeed ? YR_B_MANAGED : YR_B_MANAGED_ORIGIN;
        out.dx=origin.x;out.dy=origin.y;out.count=uint32_t(origin.z);
        out.vx=pending.vx;out.vy=pending.vy;out.vz=pending.vz;
        return true;
    }
    // Propose a snap before the host clips fuel and barriers. TERMINAL
    // must never move an accepted collision to the other side of a wall.
    void snapEnd(const YR_BEventV1& e,YR_BReplyV1& out,const YR_BOperationsV1& ops,const Point* adjusted=nullptr) const {
        if (through || !snap || out.value!=YR_B_END_SEGMENT) return;
        Point target=adjusted ? *adjusted:e.data.path.destination;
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
    void finish(const YR_BEventV1& e,YR_BReplyV1& out,const YR_BOperationsV1& ops,Point aim) const {
        if (out.value!=YR_B_END_SEGMENT) return;
        if (local && ops.surface) {
            YR_BSurfaceV1 tile{sizeof(tile)};
            const Point end{out.dx,out.dy,int32_t(out.count)};
            if (ops.surface(e.owner.generation,end,&tile)==1 && tile.struct_size>=sizeof(tile) &&
                std::abs(double(tile.height))<=32767.) out.count=uint32_t(tile.height);
        }
        snapEnd(e,out,ops,&aim);
    }
    bool decide(const YR_BEventV1& e,YR_BReplyV1& out,const YR_BOperationsV1& ops,Pending& pending,const Point* sampled=nullptr,
                const Point* lockedAim=nullptr,bool launchingLead=false,
                const Burst* saved=nullptr,int travelled=0,int* progress=nullptr) const {
        const auto here=e.position;
        if (!valid(here)) return false;
        const bool launch=e.stage==YR_B_INITIAL;
        if (!launch && e.stage!=YR_B_PATH) return false;
        if (launch && e.data.flight.warhead<0) return false;
        const auto muzzle=launch ? here : e.data.path.source;
        auto from=muzzle;
        auto to=launch ? e.data.flight.destination : lockedAim ? *lockedAim : e.data.path.destination;
        if (!valid(from) || !valid(to)) return false;
        Burst slot{};
        double angle=0.;
        if (geometry()) {
            if (saved) slot=*saved;
            else if (!capture(e,ops,slot)) return false;
            angle=std::atan2(double(to.y)-from.y,double(to.x)-from.x);
            if (shifted() && !translate(to,displacement(angle,slot))) return false;
        }
        if (!spread(e.instance,to) || (height && !fan(e.instance,slot,angle))) return false;
        bool turning=false;
        if (height) {
            int high=INT_MIN,draw=-1;
            if (!sampled && !apex(e.instance,high,draw)) return false;
            if (launch && scatter.needed()) {
                if (e.original<0 || !(e.original&YR_B_HAS_RANGED)) return false;
                pending={e.owner.generation,e.instance,e.type_index,e.tick};
                pending.ticket.apex=high;
                return scatter.request(pending.ticket,muzzle,to,percent,gravity!=0. && !riseSpeed,out,draw);
            }
            const double z=sampled ? double(sampled->z) : high!=INT_MIN ? double(high) : height+std::lerp(double(muzzle.z),double(to.z),percent);
            if (z>32767. || z<-32767.) return false;
            from.z=int(z);
            if (gravity) {
                int apex=from.z;
                if (riseSpeed) {
                    Point middle=sampled ? *sampled : Point{muzzle.x+int((to.x-muzzle.x)*percent),
                        muzzle.y+int((to.y-muzzle.y)*percent),from.z};
                    BombardTurn turn;
                    if (!ascent(turn,muzzle,middle,slot,angle) || !valid(turn.end) || turn.end.z<=to.z) return false;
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
                if (!ascent(turn,muzzle,from,slot,angle) || !valid(turn.end) || turn.end.z<=to.z) return false;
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
        int32_t limit=detonate,levelMatch=0;
        if (through && (std::abs(dz)>32. || modifyRange)) {
            if (!metrics || metrics(e.instance,-1,&limit,&levelMatch)!=1 || limit==INT_MIN) return false;
        }
        if (through) {
            // Mix GetVelocityZ keeps the actual rise when crossing decks.
            // Compare launch levels, never the current moving target's tile.
            if (levelMatch || std::abs(dz)<=32.) {
                const double dx=to.x-from.x,dy=to.y-from.y;
                const double flat=std::sqrt(dx*dx+dy*dy);
                const double reach=limit<0 ? flat-limit : double(limit);
                const double adjusted=reach ? dz*(flat/reach) : 0.;
                if (std::abs(adjusted)>INT_MAX) return false;
                dz=int(adjusted);
                length=std::sqrt(flat*flat+dz*dz);
                if (length<1.) return false;
            }
            budget=limit>0 ? 1LL+limit : limit<0 ? budget-limit : INT_MAX;
            if (budget>INT_MAX) return false;
        }
        if (confine && local) {
            dz=0.;
            const double dx=to.x-from.x,dy=to.y-from.y;
            length=std::sqrt(dx*dx+dy*dy);
            if (length<1.) return false;
        }
        const double ratio=speed/length;
        double x=(to.x-from.x)*ratio,y=(to.y-from.y)*ratio,z=dz*ratio;
        if (rotation) spin(x,y,z,std::cos(angle),std::sin(angle),slot);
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
        int64_t remaining=budget;
        double rate=speed;
        if (confine) {
            // Only accepted horizontal movement consumes the confinement budget.
            // Predict a fixed horizontal distance even while climbing a ramp.
            if (!launchingLead) {x=p.vx;y=p.vy;z=p.vz;}
            const double planar=std::sqrt(x*x+y*y);
            if (!(planar>1.e-10 && planar<=32767. && std::abs(z)<=32767.) || !ops.surface) return false;
            const double forward=speed/planar;
            const Point probe{here.x+int(int(x)*forward),here.y+int(int(y)*forward),here.z+int(z)};
            YR_BSurfaceV1 tile{sizeof(tile)};
            if (!valid(probe) || ops.surface(e.owner.generation,probe,&tile)!=1 || tile.struct_size<sizeof(tile) ||
                std::abs(double(tile.height))>32767 || (tile.bridge && std::abs(double(tile.deck))>32767)) return false;
            int diff=tile.height-probe.z;
            if (tile.bridge && std::abs(tile.deck-probe.z)<std::abs(diff)) diff=tile.deck-probe.z;
            if (cliffs && std::abs(diff)>=384) {
                out.dx=here.x;out.dy=here.y;out.count=uint32_t(here.z);
                out.vx=x;out.vy=y;out.vz=z;out.value=YR_B_END_SEGMENT;
                finish(e,out,ops,to);
                return true;
            }
            z+=diff+confine;
            if (!local) {
                z=std::clamp(z,-8.*planar,8.*planar);
                const double k=speed/std::sqrt(planar*planar+z*z);
                x*=k;y*=k;z*=k;
            }
            rate=std::sqrt(x*x+y*y);
            if (!(rate>0.) || (!int(x) && !int(y))) return false;
            remaining-=travelled;
            if (progress) *progress=int((std::min)(int64_t(INT_MAX),int64_t(travelled)+int(rate)));
        } else {
            if (!turning && !launchingLead && (p.vx!=x || p.vy!=y || p.vz!=z)) return false;
            // Fixed vectors require no persistent odometer.
            const int dx=int(x),dy=int(y),stepZ=int(z);
            const int64_t steps=dx ? (here.x-from.x)/dx : dy ? (here.y-from.y)/dy : (here.z-from.z)/stepZ;
            if (steps<0 || from.x+dx*steps!=here.x || from.y+dy*steps!=here.y || from.z+stepZ*steps!=here.z) return false;
            remaining-=steps*int(speed);
        }
        if (remaining<0) return false;
        const bool last=double(remaining)<rate;
        const double scale=last ? double(remaining)/rate : 1.;
        Point next{here.x+int(x*scale),here.y+int(y*scale),here.z+int(z*scale)};
        if (!valid(next)) return false;
        out.vx=x*scale;out.vy=y*scale;out.vz=z*scale;
        out.dx=next.x;out.dy=next.y;out.count=uint32_t(next.z);
        out.value=last || heightLimit(next,muzzle) || (!through && squared(next,to)<double(detonate)*detonate) ?
            YR_B_END_SEGMENT : YR_B_MANAGED;
        finish(e,out,ops,to);
        return true;
    }
};
}
