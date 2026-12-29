// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "missile_path.h"
#include "techno_ref_api.h"

namespace PhobosSimulation {
struct StraightLead {
    using Point=YR_BPointV1;
    static bool mobile(const YR_BEventV1& e) noexcept {
        return e.target.id>0 && e.target.registration && e.target.generation==e.owner.generation &&
            unsigned(e.target.kind)<YR_TECHNO_BUILDING;
    }
    static bool find(const YR_BEventV1& e,const YR_ReferencesV1& refs,YR_ObjectRefV1& ref) {
        return refs.find && refs.find(YR_REF_BULLET,e.instance,&ref)==1 &&
            ref.id==e.instance && ref.kind==YR_REF_BULLET && ref.registration && ref.generation==e.owner.generation;
    }
    static void start(const YR_BEventV1& e,const YR_ReferencesV1& refs,MissileBook& flights,const StraightPath* plan=nullptr,const YR_BOperationsV1* ops=nullptr) {
        YR_ObjectRefV1 ref{};
        MissileBook::Cursor c{MissileBook::AwaitSample,e.data.flight.destination,MissileBook::straightLead};
        if (plan) {
            if (!plan->lead || !mobile(e)) c.remaining=MissileBook::Locked;
            if (!ops || !plan->capture(e,*ops,c.burst)) return;
        }
        if (find(e,refs,ref)) flights.add(ref,c);
    }
    // Mix measures displacement on consecutive Updates, not between creation
    // and the first Update. Add the predicted displacement to the original aim.
    static Point predict(const StraightPath& plan,Point from,Point aim,Point previous,Point current) noexcept {
        constexpr double epsilon=1.e-10;
        const double vx=double(current.x)-previous.x,vy=double(current.y)-previous.y,vz=double(current.z)-previous.z;
        const double x=double(from.x)-current.x,y=double(from.y)-current.y,z=double(from.z)-current.z;
        const double speed2=vx*vx+vy*vy+vz*vz;
        if (!speed2) return aim;
        const double range2=x*x+y*y+z*z,shot2=plan.speed*plan.speed;
        const double dot=x*vx+y*vy+z*vz;
        const double along2=(dot*dot)/speed2;
        const double across2=(std::max)(0.,range2-along2);
        const double along=std::sqrt(along2),rate=std::sqrt(speed2),diff=shot2-speed2;
        double time=0.;
        if (along<epsilon) time=std::round(std::sqrt(across2)/plan.speed);
        else {
            const int correction=range2>=StraightPath::squared(from,previous) ? 2 : 1;
            if (std::abs(diff)<epsilon) time=std::trunc(range2/(2.*along*rate))+correction;
            else {
                const double discriminant=diff*across2+shot2*along2;
                if (discriminant<=epsilon) return aim;
                const double root=std::sqrt(discriminant);
                const double a=std::trunc((-along*rate-root)/diff),b=std::trunc((-along*rate+root)/diff);
                if (!(a>0. || b>0.)) return aim;
                time=(a>0. && b>0. ? (std::min)(a,b) : (std::max)(a,b))+correction;
            }
        }
        if (plan.leadLimit>0) time=(std::min)(time,double(plan.leadLimit));
        // Never narrow an unbounded intercept or send an invalid map point.
        const double tx=aim.x+time*vx,ty=aim.y+time*vy,tz=aim.z+time*vz;
        if (!(tx>=0 && ty>=0 && tx<=INT_MAX-32767 && ty<=INT_MAX-32767 && std::abs(tz)<=32767)) return aim;
        Point result{int(tx),int(ty),int(tz)};
        return StraightPath::squared(from,result)>=1. ? result : aim;
    }
    static bool targetSample(const YR_BEventV1& e,const YR_BOperationsV1& ops,Point& result) {
        YR_BActorV1 actor{sizeof(actor)};
        if (!mobile(e) || !ops.actor || ops.actor(&e.target,-1,&actor)!=1 ||
            actor.struct_size<sizeof(actor) || actor.strength<=0 || !StraightPath::valid(actor.position)) return false;
        result=actor.position;
        return true;
    }
    static void startTurn(const StraightPath& plan,const YR_BEventV1& e,const YR_BOperationsV1& ops,
                          MissileBook& book,const YR_ObjectRefV1& ref,const Point* sampled=nullptr) {
        MissileBook::Cursor c{0,{},-1};
        if (sampled) c.aim=*sampled;
        if (plan.turnLead && targetSample(e,ops,c.initialTarget)) {
            if (!sampled) {
                const auto a=e.position,b=e.data.flight.destination;
                int high=INT_MIN,draw=-1;
                if (!plan.apex(e.instance,high,draw)) return;
                const double h=high!=INT_MIN ? double(high) : plan.height+std::lerp(double(a.z),double(b.z),plan.percent);
                if (!StraightPath::valid(a) || !StraightPath::valid(b) || h>32767. || h< -32767.) return;
                c.aim={a.x+int((b.x-a.x)*plan.percent),a.y+int((b.y-a.y)*plan.percent),int(h)};
            }
            c.drift=c.initialTarget;c.phase=MissileBook::Sampled;
        }
        if (sampled || c.phase) book.add(ref,c);
    }
    static bool turnStep(const StraightPath& plan,const YR_BEventV1& e,YR_BReplyV1& out,
                         const YR_BOperationsV1& ops,MissileBook::Live& live,StraightPath::Pending& pending) {
        const auto& c=live.data;
        if (c.phase==MissileBook::Locked) return plan.decide(e,out,ops,pending,&c.aim,&c.drift);
        const auto& p=e.data.path;
        StraightPath::Burst slot{};double angle{};
        BombardTurn rise;
        if (!plan.fan(e.instance,slot,angle) || !plan.ascent(rise,p.source,c.aim,slot,angle)) return false;
        auto next=c;
        const bool turning=!StraightPath::squared(e.position,rise.end) &&
            p.vx==rise.x*rise.tail && p.vy==rise.y*rise.tail && p.vz==rise.z*rise.tail;
        Point current{};
        const bool found=targetSample(e,ops,current);
        if (turning) {
            // Keep scatter and the original lateral offset. Only advance
            // the center by the target's displacement since the launch.
            Point aim=p.destination;
            if (found && StraightPath::translate(aim,{current.x-c.initialTarget.x,
                    current.y-c.initialTarget.y,current.z-c.initialTarget.z})) {
                if (plan.gravity) {
                    double ticks=std::round(std::sqrt(std::abs(2.*(c.aim.z-current.z)/plan.gravity)));
                    if (plan.leadLimit>0) ticks=(std::min)(ticks,double(plan.leadLimit));
                    const double x=(current.x-c.drift.x)*ticks,y=(current.y-c.drift.y)*ticks,z=(current.z-c.drift.z)*ticks;
                    if (std::abs(x)<=INT_MAX && std::abs(y)<=INT_MAX && std::abs(z)<=INT_MAX)
                        StraightPath::translate(aim,{int(x),int(y),int(z)});
                } else aim=predict(plan,e.position,aim,c.drift,current);
            }
            next.drift=aim.z<rise.end.z ? aim:p.destination;
            next.phase=MissileBook::Locked;
        } else if (found) next.drift=current;
        if (!plan.decide(e,out,ops,pending,&c.aim,turning ? &next.drift:nullptr)) return false;
        live.proposed=next;live.tick=e.tick;live.vx=out.vx;live.vy=out.vy;live.vz=out.vz;
        return true;
    }
    static bool step(const StraightPath& plan,const YR_BEventV1& e,YR_BReplyV1& out,
                     const YR_BOperationsV1& ops,const YR_ReferencesV1& refs,
                     MissileBook::Live& live,StraightPath::Pending& rolls) {
        YR_ObjectRefV1 ref{};
        if (!find(e,refs,ref) || ref.generation!=live.ref.generation || ref.registration!=live.ref.registration) return false;
        const auto& p=e.data.path;
        const auto& c=live.data;
        auto next=c;
        if (c.remaining==MissileBook::Locked) {
            if (!plan.decide(e,out,ops,rolls,nullptr,&c.aim,false,&c.burst,c.travelled,&next.travelled)) return false;
            if (!plan.confine) return true;
        } else {
            if (StraightPath::squared(e.position,p.source)) return false;
            YR_BActorV1 actor{sizeof(actor)};
            const bool tracked=mobile(e) && ops.actor && ops.actor(&e.target,-1,&actor)==1 &&
                actor.struct_size>=sizeof(actor) && actor.strength>0 && StraightPath::valid(actor.position);
            if (c.remaining==MissileBook::AwaitSample && tracked) {
                next.remaining=MissileBook::Sampled;
                next.aim=actor.position;
                out.value=YR_B_MANAGED;
                out.dx=e.position.x;out.dy=e.position.y;out.count=uint32_t(e.position.z);
                out.vx=p.vx;out.vy=p.vy;out.vz=p.vz;
            } else {
                next.remaining=MissileBook::Locked;
                next.aim=tracked ? predict(plan,p.source,p.destination,c.aim,actor.position) : p.destination;
                if (!plan.decide(e,out,ops,rolls,nullptr,&next.aim,true,&c.burst,0,&next.travelled)) {
                    next.aim=p.destination;
                    if (!plan.decide(e,out,ops,rolls,nullptr,&next.aim,true,&c.burst,0,&next.travelled)) return false;
                }
            }
        }
        // Commit only after the host confirms the segment, as for missiles.
        live.proposed=next;
        live.tick=e.tick;live.vx=out.vx;live.vy=out.vy;live.vz=out.vz;
        return true;
    }
};
} // namespace PhobosSimulation
