// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "straight_lead.h"
#include "bounce_api.h"
#include <numbers>

namespace PhobosSimulation {
// Mix ParabolaTrajectory::CalculateBulletVelocityRightNow. This branch
// uses the host's persistent velocity. Bounce counters share the identity book.
struct ParabolaPath : StraightPath {
    enum Mode {Speed,Height,Angle,SpeedAndHeight,HeightAndAngle,SpeedAndAngle} mode=Speed;
    double radians{},threshold{};
    int rise{};
    int bounces{};
    uint32_t targets=1,houses=15;
    double coefficient=.8,attenuation=.8;
    bool bounceBlast{};
    static bool mask(const PhobosRules::Rules& c,const char* key,bool house,uint32_t& bits) {
        return YRpp::Ini::Read<512>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view text) {
            uint32_t value=0;
            for (;;) {
                const auto end=text.find(',');
                const auto word=YRpp::Ini::Trim(text.substr(0,end));
                const auto is=[&](const char* s){return PhobosRules::Text::detail::EqualIgnoreCase(word,s);};
                if (is("all")) value|=house ? 15:255;
                else if (!is("none")) {
                    if (house) {
                        if (is("owner")) value|=1;
                        else if (is("allies")) value|=2;
                        else if (is("enemies")) value|=4;
                        else if (is("neutral")) value|=8;
                        else if (is("team")) value|=3;
                        else if (is("notallies")) value|=5;
                        else if (is("notowner")) value|=6;
                        else return false;
                    } else {
                        if (is("land")) value|=1;
                        else if (is("water")) value|=2;
                        else if (is("empty")) value|=4;
                        else if (is("infantry")) value|=8;
                        else if (is("units")) value|=16;
                        else if (is("buildings")) value|=32;
                        else if (is("aircraft")) value|=64;
                        else if (is("allcells")) value|=3;
                        else if (is("allcontents")) value|=124;
                        else if (is("alltechnos")) value|=120;
                        else return false;
                    }
                }
                if (end==text.npos) break;
                text.remove_prefix(end+1);
            }
            bits=value;return true;
        })!=PhobosRules::Result::Invalid;
    }
    bool read(const PhobosRules::Rules& c,Metrics query=nullptr) {
        using namespace PhobosRules;
        if (!StraightPath::read(c,false,false,false,query,true)) return false;
        bounces=c.number("Trajectory.Parabola.BounceTimes",0,0,INT_MAX);
        bounceBlast=c.flag("Trajectory.Parabola.BounceDetonate",0)!=0;
        coefficient=c.real("Trajectory.Parabola.BounceCoefficient",.8,0.,32767.);
        attenuation=c.real("Trajectory.Parabola.BounceAttenuation",.8,0.,32767.);
        if (!mask(c,"Trajectory.Parabola.BounceOnTarget",false,targets) ||
            !mask(c,"Trajectory.Parabola.BounceOnHouses",true,houses)) return false;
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
        if ((mode==HeightAndAngle && (angle*std::numbers::pi/180.<=1.e-10 || angle>=90.)) ||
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
    // Fixed-speed modes solve for horizontal interception. Mix gives
    // receding targets one extra tick and rejects excessive target speeds.
    double intercept(Point from,Point aim,Point delta) const {
        constexpr double eps=1.e-10;
        const double x=double(aim.x)-from.x,y=double(aim.y)-from.y,z=double(aim.z)-from.z;
        if (mode!=Height && mode!=HeightAndAngle && mode!=Angle) {
            const double v2=double(delta.x)*delta.x+double(delta.y)*delta.y;
            const double d2=x*x+y*y,dot=x*delta.x+y*delta.y;
            const double cosine=dot/(std::sqrt(v2*d2)+eps),a=v2-speed*speed;
            if (speed*speed<(1.+.2*(std::max)(0.,-cosine))*v2 || std::abs(a)<eps) return -1.;
            const double disc=dot*dot-a*d2;
            if (disc< -eps) return -1.;
            const double root=std::sqrt((std::max)(0.,disc));
            const double first=(-dot-root)/a,second=(-dot+root)/a;
            const double t=first>eps && second>eps ? (std::min)(first,second):(std::max)(first,second);
            return t>eps ? t+(dot>0. ? 1.:0.) : -1.;
        }
        // Preserve integer lepton truncation in the finite differences.
        auto residual=[&](double t) {
            const double h=z+std::trunc(delta.z*t);
            if (mode!=Angle) {
                const double peak=rise+(std::max)(0.,h);
                return std::sqrt(2.*peak/gravity)+std::sqrt(2.*(peak-h)/gravity)-t;
            }
            const double dx=x+std::trunc(delta.x*t),dy=y+std::trunc(delta.y*t);
            const double vz=std::sqrt(dx*dx+dy*dy)/t*std::tan(radians);
            const double up=vz/gravity;
            return up+std::sqrt((vz*up-2.*h)/gravity)-t;
        };
        double t=mode==Angle ? 512.*std::sin(radians)/gravity : 4.*rise/gravity;
        constexpr double step=1.e-5;
        for (int i=0;i<10 && t>eps && std::isfinite(t);++i) {
            const double f=residual(t),slope=(residual(t+step)-f)/step;
            if (!std::isfinite(slope) || !std::isfinite(f)) return -1.;
            if (std::abs(slope)<eps) return t;
            const double change=f/slope;
            t-=change;
            if (std::abs(change)<1.) return t;
        }
        return -1.;
    }
    bool launch(const YR_BEventV1& e,YR_BReplyV1& out) const {
        Point aim=e.data.flight.destination;
        return e.data.flight.warhead>=0 && solve(e.position,aim,{},out,nullptr,e.instance);
    }
    bool solve(Point a,Point& b,Burst slot,YR_BReplyV1& out,const Point* movement=nullptr,int id=0) const {
        if (!valid(a) || !valid(b)) return false;
        const double bearing=geometry() ? std::atan2(double(b.y)-a.y,double(b.x)-a.x):0.;
        if (shifted() && !translate(b,displacement(bearing,slot))) return false;
        if (!spread(id,b)) return false;
        double time=0.;
        if (movement && (movement->x || movement->y || movement->z)) {
            double t=intercept(a,b,*movement);
            if (leadLimit>0) t=(std::min)(t,double(leadLimit));
            if (t>1.e-10 && std::isfinite(t)) {
                const double dx=movement->x*t,dy=movement->y*t,dz=movement->z*t;
                Point predicted=b;
                if (std::abs(dx)<=INT_MAX && std::abs(dy)<=INT_MAX && std::abs(dz)<=INT_MAX &&
                    translate(predicted,{int(dx),int(dy),int(dz)}) && squared(a,predicted)>0.) {
                    b=predicted;time=t;
                }
            }
        }
        const double x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
        const double d=std::sqrt(x*x+y*y);
        if (d<1. && (mode==Angle || mode==HeightAndAngle)) return false;
        const double peak=rise+(std::max)(0.,z);
        double mult=d>1.e-10 ? speed/d : 1.,up=0.;
        switch (mode) {
        case Height:
        case SpeedAndHeight:
        case HeightAndAngle:
            up=std::sqrt(2.*gravity*peak);
            if (mode==Height)
                mult=1./(std::sqrt(2.*peak/gravity)+std::sqrt(2.*(peak-z)/gravity));
            if (mode==HeightAndAngle) mult=((up+(time>0. ? gravity*.5:0.))/std::tan(radians))/d;
            break;
        case Angle: {
            if (time>0. && !leadLimit) {mult=1./time;up=d*mult*std::tan(radians);break;}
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
        if (!(mult>0. && mult*d<=32767. && std::abs(up)<=32767.)) return false;
        out.value=YR_B_MANAGED;out.vx=x*mult;out.vy=y*mult;out.vz=up;
        if (rotation) spin(out.vx,out.vy,out.vz,std::cos(bearing),std::sin(bearing),slot);
        return true;
    }
    bool decide(const YR_BEventV1& e,YR_BReplyV1& out,const YR_BOperationsV1& ops,
                MissileBook& book,const YR_ReferencesV1* refs,const YR_BBounceV1* bounce) const {
        const bool tracked=bounces || lead || shifted() || inaccurate;
        if (e.stage==YR_B_INITIAL || e.stage==YR_B_CREATE) {
            if (e.data.flight.warhead<0 || (tracked && (!refs || book.shots.size()>=MissileBook::capacity)) ||
                (bounces && !bounce)) return false;
            Burst slot{};
            Point aim=e.data.flight.destination;
            if (!capture(e,ops,slot)) return false;
            if (e.stage==YR_B_INITIAL) return solve(e.position,aim,slot,out,nullptr,e.instance);
            if (!tracked) return false;
            YR_BReplyV1 initial{sizeof(initial)};
            YR_ObjectRefV1 ref{};
            if (solve(e.position,aim,slot,initial,nullptr,e.instance) && initial.vx==e.data.flight.vx && initial.vy==e.data.flight.vy &&
                initial.vz==e.data.flight.vz && StraightLead::find(e,*refs,ref)) {
                MissileBook::Cursor c{bounces,aim,-3};
                c.burst=slot;
                c.phase=lead && StraightLead::mobile(e) ? MissileBook::AwaitSample:MissileBook::Locked;
                book.add(ref,c);
            }
            return false;
        }
        if (e.stage!=YR_B_PATH) return false;
        MissileBook::Live* live=nullptr;
        if (tracked) {
            auto it=book.shots.find(e.instance);
            YR_ObjectRefV1 ref{};
            if (!refs || (bounces && !bounce) || it==book.shots.end() || it->second.data.firer!=-3 ||
                !StraightLead::find(e,*refs,ref) || ref.generation!=it->second.ref.generation ||
                ref.registration!=it->second.ref.registration) return false;
            live=&it->second;live->bounced=false;live->tick=-1;
        }
        const auto& p=e.data.path;
        const auto at=e.position;
        if (!valid(at) || !valid(p.source) || !valid(p.destination)) return false;
        double x=p.vx,y=p.vy,z=p.vz-gravity;
        Point aim=live ? live->data.aim:p.destination;
        const bool sampling=live && live->data.phase!=MissileBook::Locked;
        if (sampling) {
            if (squared(at,p.source)) return false;
            YR_BActorV1 actor{sizeof(actor)};
            const bool moving=StraightLead::mobile(e) && ops.actor && ops.actor(&e.target,-1,&actor)==1 &&
                actor.struct_size>=sizeof(actor) && actor.strength>0 && valid(actor.position);
            live->proposed=live->data;
            if (moving && live->data.phase==MissileBook::AwaitSample) {
                live->proposed.aim=actor.position;live->proposed.phase=MissileBook::Sampled;
                out.value=YR_B_MANAGED;out.dx=at.x;out.dy=at.y;out.count=uint32_t(at.z);
                live->vx=out.vx=p.vx;live->vy=out.vy=p.vy;live->vz=out.vz=p.vz;
                live->tick=e.tick;
                return true;
            }
            aim=moving ? actor.position:p.destination;
            const Point velocity{aim.x-live->data.aim.x,aim.y-live->data.aim.y,aim.z-live->data.aim.z};
            YR_BReplyV1 shot{sizeof(shot)};
            if (!solve(at,aim,live->data.burst,shot,moving ? &velocity:nullptr,e.instance)) {
                aim=p.destination;
                if (!solve(at,aim,live->data.burst,shot,nullptr,e.instance)) return false;
            }
            x=shot.vx;y=shot.vy;z=shot.vz-gravity;
            live->proposed.aim=aim;live->proposed.phase=MissileBook::Locked;
        }
        const double horizontal=std::sqrt(x*x+y*y);
        if (!(horizontal>=0. && horizontal<=32767. && std::abs(z)<=32767.)) return false;
        // OnVelocityUpdate supplies a double displacement to the native move.
        // Truncate the new position, or a descending fraction can stall above aim.
        Point next{int(at.x+x),int(at.y+y),int(at.z+z)};
        YR_BSurfaceV1 tile{sizeof(tile)};
        if (!valid(next) || ops.surface(e.owner.generation,next,&tile)!=1 || tile.struct_size<sizeof(tile) ||
            tile.height < -32767 || tile.height>32767) return false;
        // Sweep the local displacement before querying the reflection normal.
        // Endpoint-only sampling tunnels through a narrow raised tile. One
        // spatial ray (<= 512 probes at maximum supported velocity) is needed;
        // this never walks global object collections. Mix OnVelocityCheck stops
        // at its first hit (ParabolaTrajectory.cpp:245-267), records LastVelocity
        // and sets Bounce (311-314). Its OnDetonateUpdate handles that flag
        // once (365), clears it and emits one optional blast (1003-1015).
        // Preserve that one-contact update: do not spend residual frame travel
        // on a second bounce or repeat damage attenuation/extra detonation.
        bool sweptContact=false;
        Point beforeContact=at;
        if (live && live->data.remaining>0) {
            const int steps=(std::max)({std::abs(int(x)),std::abs(int(y)),std::abs(int(z))})/64+1;
            for (int i=1;i<=steps;++i) {
                const double t=double(i)/steps;
                const Point q{int(at.x+x*t),int(at.y+y*t),int(at.z+z*t)};
                YR_BSurfaceV1 probe{sizeof(probe)};
                if (!valid(q) || ops.surface(e.owner.generation,q,&probe)!=1 ||
                    probe.struct_size<sizeof(probe)) return false;
                const int floor=probe.bridge && at.z>=probe.deck ? probe.deck:probe.height;
                if (q.z<=floor) {next=q;tile=probe;sweptContact=true;break;}
                beforeContact=q;
            }
        }
        const int dz=next.z-p.source.z;
        const bool byHeight=trigger>=0 && (early ? dz>trigger : z<1.e-10 && dz<trigger);
        const bool byAngle=std::abs(threshold)<1.e-10 ? z<1.e-10 :
            std::abs(threshold)<90. && z<horizontal*std::tan(threshold*std::numbers::pi/180.);
        int floor=tile.height;
        if (tile.bridge && at.z>=tile.deck) floor=tile.deck;
        bool ground=sweptContact || floor>=next.z+16 || (z<0. && next.z<=floor);
        bool reflected=false;
        if (ground && live && live->data.remaining>0) {
            YR_BSurfaceV1 sourceTile{sizeof(sourceTile)};
            if (z<0. && at.z>floor && ops.surface(e.owner.generation,at,&sourceTile)==1 &&
                sourceTile.struct_size>=sizeof(sourceTile)) {
                const int sourceFloor=sourceTile.bridge && at.z>=sourceTile.deck ? sourceTile.deck:sourceTile.height;
                if (sourceFloor==floor) {
                    const double fraction=std::clamp((at.z-floor)/-z,0.,1.);
                    next.x=int(at.x+x*fraction);next.y=int(at.y+y*fraction);
                }
            }
            YR_BBounceSurfaceV1 surface{sizeof(surface)};
            auto sample=next;
            if (tile.bridge) sample.z=(std::max)(at.z,next.z);
            if (bounce->surface(&live->ref,sample,targets,houses,&surface)!=1 ||
                surface.struct_size<sizeof(surface)) return false;
            if (surface.eligible) {
                // Floor, deck, ramp and crossed cliff boundaries use the host
                // normal. Native clipping still owns buildings and solid walls.
                const double dot=x*surface.nx+y*surface.ny+z*surface.nz;
                x=(x-2.*dot*surface.nx)*coefficient;
                y=(y-2.*dot*surface.ny)*coefficient;
                z=(z-2.*dot*surface.nz)*coefficient;
                if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
                    std::abs(x)>32767. || std::abs(y)>32767. || std::abs(z)>32767.) return false;
                // One lepton above the surface keeps the native ground barrier
                // from claiming the already reflected downward displacement.
                reflected=true;ground=false;
                if (surface.nz==0.) {
                    // Commit at the last clear point on this ray. It is at most
                    // 64 leptons per axis from contact and remains on the source
                    // side even at diagonal seams; no teleport to the cliff top.
                    next=sweptContact ? beforeContact:at;
                } else next.z=surface.height+1;
                if (!valid(next)) return false;
            }
        }
        if (ground) next.z=floor;
        out.vx=x;out.vy=y;out.vz=z;
        out.dx=next.x;out.dy=next.y;out.count=uint32_t(next.z);
        out.value=ground || byHeight || byAngle || squared(next,aim)<double(detonate)*detonate ?
            YR_B_END_SEGMENT : YR_B_MANAGED;
        if (!ground) snapEnd(e,out,ops,&aim);
        if ((sampling || reflected) && out.value==YR_B_MANAGED) {
            if (!sampling) live->proposed=live->data;
            if (reflected) --live->proposed.remaining;
            live->bounced=reflected;live->bouncePoint=next;live->tick=e.tick;
            live->vx=x;live->vy=y;live->vz=z;
        }
        return true;
    }
};
}
