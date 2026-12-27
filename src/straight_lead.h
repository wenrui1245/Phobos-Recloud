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
    static void start(const YR_BEventV1& e,const YR_ReferencesV1& refs,MissileBook& flights) {
        YR_ObjectRefV1 ref{};
        if (find(e,refs,ref)) flights.add(ref,{MissileBook::AwaitSample,e.data.flight.destination,MissileBook::straightLead});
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
    static bool step(const StraightPath& plan,const YR_BEventV1& e,YR_BReplyV1& out,
                     const YR_BOperationsV1& ops,const YR_ReferencesV1& refs,
                     MissileBook::Live& live,StraightPath::Pending& rolls) {
        YR_ObjectRefV1 ref{};
        if (!find(e,refs,ref) || ref.generation!=live.ref.generation || ref.registration!=live.ref.registration) return false;
        const auto& p=e.data.path;
        const auto& c=live.data;
        if (c.remaining==MissileBook::Locked) return plan.decide(e,out,ops,rolls,nullptr,&c.aim);
        if (StraightPath::squared(e.position,p.source) || !plan.decide(e,out,ops,rolls)) return false;
        YR_BActorV1 actor{sizeof(actor)};
        const bool tracked=mobile(e) && ops.actor && ops.actor(&e.target,-1,&actor)==1 &&
            actor.struct_size>=sizeof(actor) && actor.strength>0 && StraightPath::valid(actor.position);
        auto next=c;
        if (c.remaining==MissileBook::AwaitSample && tracked) {
            next.remaining=MissileBook::Sampled;
            next.aim=actor.position;
            // Hold at the muzzle. Preserve the launch vector for facing and
            // check it again before replacing it with the predicted vector.
            out.value=YR_B_MANAGED;
            out.dx=e.position.x;out.dy=e.position.y;out.count=uint32_t(e.position.z);
            out.vx=p.vx;out.vy=p.vy;out.vz=p.vz;
        } else {
            next.remaining=MissileBook::Locked;
            next.aim=p.destination;
            if (tracked) {
                auto aim=predict(plan,p.source,p.destination,c.aim,actor.position);
                if (StraightPath::squared(aim,p.destination) &&
                    plan.decide(e,out,ops,rolls,nullptr,&aim,true)) next.aim=aim;
            }
        }
        // Commit only after the host confirms the segment, as for missiles.
        live.proposed=next;
        live.tick=e.tick;live.vx=out.vx;live.vy=out.vy;live.vz=out.vz;
        return true;
    }
};
} // namespace PhobosSimulation
