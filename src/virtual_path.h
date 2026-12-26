// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "missile_path.h"
#include "virtual_offset.h"

namespace PhobosSimulation {
// Non-attached Engrave and Connection/Global Tracing. Each virtual projectile
// remains a real host identity; the DLL does not create a second shot.
struct VirtualPath : StraightPath {
    bool trace{},follow{},atTarget{},silent{},cliffs{},stable{},continueWithoutFirer{};
    int life{};
    double range{};
    VirtualOffset offset;
    bool read(const PhobosRules::Rules& c,bool tracing) {
        using namespace PhobosRules;
        trace=tracing;
        if (!offset.read(c,tracing)) return false;
        if (!c.flag("Trajectory.AllowFirerTurning",1) || c.flag("ApplyRangeModifiers",0) ||
            c.flag("Parachuted",0) || c.flag("Inviso",0) || c.flag("Arcing",0) ||
            (!trace && (c.flag("ProximityImpact",0) || c.flag("DisperseCycle",0))) ||
            c.real("RetargetRadius",0.,-32767.,32767.)!=0.) return false;
        silent=c.flag("PeacefulVanish",0)!=0;
        life=c.number("LifeDuration",0,INT_MIN,INT_MAX);
        speed=c.real("Trajectory.Speed",100.,-32767.,32767.);
        if (speed<2.) return false;
        if (trace) {
            stable=c.flag("Trajectory.Tracing.StableRotation",0)!=0;
            follow=c.flag("Trajectory.Tracing.TrackTarget",1)!=0;
            atTarget=c.flag("Trajectory.Tracing.CreateAtTarget",0)!=0;
            const double chase=c.real("Trajectory.Tracing.ChasableDistance",0.,-32767.,32767.);
            continueWithoutFirer=chase<0.;
            range=std::abs(int(chase*256.));
            if (range) range+=32.;
        } else {
            if (c.flag("Trajectory.Engrave.AttachToTarget",0) || c.flag("Trajectory.Engrave.UpdateDirection",0)) return false;
            speed=(std::min)(128.,speed);
            cliffs=c.flag("SubjectToCliffs",0)!=0;
        }
        return true;
    }
    static bool locate(const YR_BOperationsV1& ops,YR_TechnoRefV1 actor,uint64_t generation,
                       Point& pos,bool& air,bool firer) {
        if (!actor.registration || actor.generation!=generation || actor.id<=0) return false;
        if (actor.kind==YR_TECHNO_BUILDING ? !ops.actor : !ops.tactics) return false;
        if (actor.kind==YR_TECHNO_BUILDING) {
            YR_BActorStateV1 b{};
            auto& a=b.launcher.base;
            a.struct_size=sizeof(b);
            if (ops.actor(&actor,-1,&a)!=1 || a.struct_size<sizeof(b) || !b.active || a.strength<=0 ||
                b.limbo || (firer && (b.emp || b.deactivated))) return false;
            air=false;pos=a.position;
        } else {
            YR_BRouteFactsV1 r{};
            auto& b=r.base.detail.base;
            b.struct_size=sizeof(r);
            if (ops.tactics(&actor,nullptr,0,-1,&b)!=1 || b.struct_size<sizeof(r) ||
                b.unit_id!=actor.id || b.transported || (firer && b.disabled)) return false;
            air=r.airborne!=0;pos=r.origin;
        }
        return valid(pos);
    }
    static bool floor(const YR_BOperationsV1& ops,uint64_t generation,Point& pos,int muzzle,int aim) {
        YR_BSurfaceV1 s{sizeof(s)};
        if (!ops.surface || ops.surface(generation,pos,&s)!=1 || s.struct_size<sizeof(s)) return false;
        pos.z=s.bridge && (muzzle>=s.deck || aim>=s.deck) ? s.deck : s.height;
        return valid(pos);
    }
    bool begin(const YR_BEventV1& e,YR_BReplyV1& out,const YR_BOperationsV1& ops,
               MissileBook& book,const YR_ReferencesV1& refs,int weaponOrdinal=-1) const {
        const auto& f=e.data.flight;
        const auto g=e.owner.generation;
        Point source=e.position,aim=f.destination,firer{};
        bool high=false,air=false;
        if (f.warhead<0 || e.tick<0 || !valid(source) || !valid(aim) ||
            book.shots.size()>=MissileBook::capacity || !locate(ops,e.actor,g,firer,air,true)) return false;
        if (e.target.id>0 && !locate(ops,e.target,g,aim,high,false)) return false;
        int duration=life;
        double x=0.,y=0.;
        bool odd=false;
        const bool launch=e.stage==YR_B_INITIAL;
        if (offset.mirror && (trace ? offset.create.y || offset.attach.y : offset.create.y || offset.attach.y)) {
            YR_BLauncherV1 row{{sizeof(row)}};
            if (!ops.actor || ops.actor(&e.actor,-1,&row.base)!=1 || row.base.struct_size<sizeof(row)) return false;
            odd=(row.burst&1)!=0;
        }
        if (trace) {
            if (!duration) {
                auto weapon=book.virtualWeapons.find(weaponOrdinal);
                if (f.weapon!=-1 && weapon==book.virtualWeapons.end()) return false;
                duration=weapon==book.virtualWeapons.end() ? 120:weapon->second.life;
            }
            if (launch) {
                if (atTarget) source=aim;
                if (!offset.add(source,offset.rotate(offset.create,e.position,f.destination,odd))) return false;
            }
        } else {
            aim=f.destination;
            if (offset.xy(offset.create)) {
                source=aim;
                if (!offset.add(source,offset.rotate(offset.create,firer,f.destination,odd))) return false;
                if (!launch && (source.x!=e.position.x || source.y!=e.position.y)) return false;
            }
            if (!offset.add(aim,offset.rotate(offset.attach,firer,f.destination,odd))) return false;
            if (!high && e.stage==YR_B_INITIAL && !floor(ops,g,source,e.position.z,aim.z)) return false;
            x=aim.x-source.x;y=aim.y-source.y;
            const double length=std::sqrt(x*x+y*y);
            if (length<1. || length/speed>=INT_MAX-1.) return false;
            if (duration<=0) duration=int(length/speed)+1;
            x*=speed/length;y*=speed/length;
        }
        if (duration>INT_MAX-e.tick) return false;
        if (e.stage==YR_B_CREATE) {
            YR_ObjectRefV1 ref{};
            if (f.vx==x && f.vy==y && !f.vz && refs.find(YR_REF_BULLET,e.instance,&ref)==1 &&
                ref.generation==g && ref.id==e.instance)
            {
                auto weapon=book.virtualWeapons.find(weaponOrdinal);
                const int chase=range ? int(range) : (weapon==book.virtualWeapons.end() ? 2592:weapon->second.range+32);
                book.add(ref,{duration<0 ? INT_MAX : e.tick+duration,aim,e.actor.id,int(high),0.,
                    offset.orbit && stable ? e.type_index : -1,-1,chase,int(odd)});
            }
            return false;
        }
        out.value=YR_B_MANAGED_ORIGIN;out.dx=source.x;out.dy=source.y;out.count=uint32_t(source.z);
        out.vx=x;out.vy=y;out.vz=0.;return true;
    }
    bool update(const YR_BEventV1& e,YR_BReplyV1& out,const YR_BOperationsV1& ops,
                MissileBook& book,const YR_ReferencesV1& refs,const YR_BBounceV1* axes=nullptr) const {
        auto it=book.shots.find(e.instance);
        if (it==book.shots.end() || !valid(e.position) || e.tick<0) return false;
        auto& live=it->second;
        auto& c=live.data;
        const auto g=e.owner.generation;
        YR_ObjectRefV1 ref{};
        if (!c.firer || refs.find(YR_REF_BULLET,e.instance,&ref)!=1 || ref.kind!=YR_REF_BULLET ||
            ref.id!=e.instance || ref.generation!=g || live.ref.generation!=g ||
            live.ref.registration!=ref.registration) return false;
        Point firer{};
        bool air=false;
        const bool firerAlive=e.actor.id==c.firer && locate(ops,e.actor,g,firer,air,true);
        const bool ended=e.tick>=c.remaining || (!firerAlive && (!trace || !follow || !continueWithoutFirer));
        if (e.stage==YR_B_FLIGHT) {
            if (!ended) return false;
            out.value=silent || e.data.flight.warhead<0 ? YR_B_REMOVE : YR_B_EXPLODE;
            return true;
        }
        if (ended || e.stage!=YR_B_PATH) return false;
        if (!firerAlive) firer=e.data.path.source;
        Point at=e.position,aim=c.aim,next=at;
        double x=e.data.path.vx,y=e.data.path.vy,z=0.;
        bool stop=false;
        double orbitAngle=c.preaim;
        if (trace) {
            bool nowHigh=false;
            Point current{};
            if (follow && locate(ops,e.target,g,current,nowHigh,false)) aim=current;
            const Point dest=follow ? aim : firer;
            double dx=dest.x-firer.x,dy=dest.y-firer.y,dz=dest.z-firer.z;
            const double d=std::sqrt(dx*dx+dy*dy+((air || c.airborne) ? 0. : dz*dz));
            Point goal=dest;
            const double chase=c.chase ? c.chase:range;
            if (d>=chase && d>0.) goal={firer.x+int(dx*(chase/d)),firer.y+int(dy*(chase/d)),firer.z+int(dz*(chase/d))};
            // Clamp the target first. The local offset is outside the range budget.
            Point attachment=offset.attach;
            if (offset.orbit) {
                const double radius=std::hypot(double(attachment.x),double(attachment.y));
                if (!(radius>0.)) return false;
                if (stable && c.groupType>=0) {
                    const auto group=book.orbitGroups.find({c.firer,c.groupType});
                    if (group==book.orbitGroups.end() || group->second.members.empty()) return false;
                    const auto& members=group->second.members;
                    if (!live.groupOrdinal) orbitAngle+=offset.orbit*speed/(2.*radius);
                    else {
                        const auto leader=book.shots.find(members.front());
                        if (leader==book.shots.end()) return false;
                        orbitAngle=leader->second.data.preaim+2.*std::numbers::pi*live.groupOrdinal/members.size();
                    }
                } else if (std::hypot(double(at.x)-goal.x,double(at.y)-goal.y)<radius*1.2) {
                    orbitAngle=std::atan2(double(at.y)-goal.y,double(at.x)-goal.x)+offset.orbit*speed/radius;
                }
                orbitAngle=std::remainder(orbitAngle,2.*std::numbers::pi);
                attachment.x=int(radius*std::cos(orbitAngle));
                attachment.y=int(radius*std::sin(orbitAngle));
            } else if (offset.facing) {
                const auto subject=follow ? e.target:e.actor;
                YR_BFacingV1 frame{sizeof(frame)};
                if (!subject.registration) attachment.x=attachment.y=0;
                else {
                    if (!axes || !axes->facing || axes->facing(&subject,offset.facing==2,&frame)!=1 || frame.struct_size<sizeof(frame)) return false;
                    const int xx=attachment.x,yy=attachment.y;
                    attachment.x=int(xx*frame.x+yy*frame.y);attachment.y=int(xx*frame.y-yy*frame.x);
                }
            } else if (!offset.global) attachment=offset.rotate(attachment,e.data.path.source,aim,(c.flags&1)!=0);
            if (!offset.add(goal,attachment)) return false;
            const double delta=std::sqrt(squared(goal,at));
            const double rate=delta>speed ? speed/delta : 1.;
            x=(goal.x-at.x)*rate;y=(goal.y-at.y)*rate;z=(goal.z-at.z)*rate;
            next={at.x+int(x),at.y+int(y),at.z+int(z)};
        } else {
            if (!(std::abs(x)<=128. && std::abs(y)<=128.)) return false;
            next.x+=int(x);next.y+=int(y);
            if (!valid(next) || (!c.airborne && !floor(ops,g,next,e.data.path.source.z,aim.z))) return false;
            z=next.z-at.z;
            if (std::abs(z)>=384. && cliffs) {stop=true;next=at;z=0.;}
        }
        if (!valid(next) || std::abs(z)>32767.) return false;
        out.value=stop ? YR_B_END_SEGMENT : YR_B_MANAGED;
        out.dx=next.x;out.dy=next.y;out.count=uint32_t(next.z);
        out.vx=x;out.vy=y;out.vz=z;
        live.proposed=c;live.proposed.aim=aim;live.proposed.preaim=orbitAngle;live.tick=e.tick;
        live.vx=x;live.vy=y;live.vz=z;
        return true;
    }
};
}
