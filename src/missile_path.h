// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "straight_path.h"
#include "yrpp_a_refs_api.h"
#include <map>
#include <algorithm>
#include <numbers>

namespace PhobosSimulation {
struct MissileBook {
    using Point=YR_BPointV1;
    // firer==-1 stores a sampled Bombard middle, 0 a missile distance, >0 remaining
    // stores the absolute expiry frame for a virtual projectile.
    struct Cursor {int remaining;Point aim;int firer{},airborne{};};
    struct Saved {YR_SavedObjectV1 key;Cursor data;uint32_t stamp;};
    struct Live {
        YR_ObjectRefV1 ref;
        Cursor data,proposed{};
        int tick=-1;
        uint32_t stamp{}; // high bit: launch tick. Otherwise 1=intercept blast, 2=delete.
        double vx{},vy{},vz{};
    };
    static_assert(sizeof(Saved)==40);
    static constexpr uint32_t capacity=4096,bytes=8+capacity*sizeof(Saved);
    std::map<int,Live> shots;
    uint64_t digest{};
    static uint64_t word(const Live& v) {
        uint64_t x=v.ref.id;
        auto mix=[&](int i){x=(x^uint32_t(i))*0x9e3779b97f4a7c15ull;x^=x>>29;};
        mix(v.data.remaining);mix(v.data.aim.x);mix(v.data.aim.y);mix(v.data.aim.z);mix(v.data.firer);mix(v.data.airborne);
        if (v.stamp) mix(int(v.stamp));
        return x;
    }
    void clear(){shots.clear();digest=0;}
    void retire(int id) {
        auto it=shots.find(id);
        if (it!=shots.end()) {digest^=word(it->second);shots.erase(it);}
    }
    void start(YR_ObjectRefV1 ref,int tick) {
        if (tick<0) return;
        const uint32_t stamp=0x80000000u|uint32_t(tick);
        auto i=shots.find(ref.id);
        if (i==shots.end()) {
            add(ref,{0,{},-2,0},stamp);
            return;
        }
        auto& v=i->second;
        if (v.stamp || v.ref.generation!=ref.generation || v.ref.registration!=ref.registration) return;
        digest^=word(v);v.stamp=stamp;digest^=word(v);
    }
    bool intercept(YR_ObjectRefV1 ref,bool erase) {
        const uint32_t flag=erase ? 2u : 1u;
        auto it=shots.find(ref.id);
        if (it==shots.end()) return add(ref,{0,{},-2,0},flag);
        auto& v=it->second;
        if (v.ref.registration!=ref.registration || v.ref.generation!=ref.generation) return false;
        digest^=word(v);v.stamp=flag;digest^=word(v);
        return true;
    }
    int pending(int id,const YR_ReferencesV1& refs) const {
        const auto it=shots.find(id);
        if (it==shots.end() || !it->second.stamp || it->second.stamp>2) return 0;
        YR_ObjectRefV1 ref{};
        const auto& v=it->second;
        return refs.find(YR_REF_BULLET,id,&ref)==1 && ref.id==id && ref.kind==YR_REF_BULLET &&
            ref.registration==v.ref.registration && ref.generation==v.ref.generation ? int(v.stamp) : 0;
    }
    bool expired(const YR_BEventV1& e,int life,const YR_ReferencesV1& refs) const {
        const auto i=shots.find(e.instance);
        if (i==shots.end() || !(i->second.stamp&0x80000000u) || life<=0 || e.tick<0) return false;
        const auto& v=i->second;
        if (int64_t(e.tick)-int64_t(v.stamp&0x7fffffffu)<life) return false;
        YR_ObjectRefV1 ref{};
        return refs.find(YR_REF_BULLET,e.instance,&ref)==1 && ref.kind==YR_REF_BULLET &&
            ref.id==e.instance && ref.generation==v.ref.generation && ref.registration==v.ref.registration;
    }
    bool add(YR_ObjectRefV1 ref,Cursor c,uint32_t stamp=0) {
        if (shots.size()>=capacity || !ref.generation || !ref.registration || ref.id<=0 ||
            ref.kind!=YR_REF_BULLET || c.remaining<0 || !StraightPath::valid(c.aim)) return false;
        auto [it,added]=shots.emplace(ref.id,Live{ref,c});
        if (added) {it->second.stamp=stamp;digest^=word(it->second);}
        return added;
    }
    void accept(const YR_BEventV1& e) {
        auto it=shots.find(e.instance);
        if (it==shots.end()) return;
        auto& v=it->second;
        const auto& p=e.data.path;
        if (v.tick<0 || v.tick!=e.tick || v.ref.generation!=e.owner.generation) return;
        v.tick=-1;
        if (p.vx!=v.vx || p.vy!=v.vy || p.vz!=v.vz) return;
        digest^=word(v);v.data=v.proposed;digest^=word(v);
    }
    bool save(uint8_t* data,const YR_ReferencesV1* refs) const {
        std::memset(data,0,bytes);
        uint32_t version=5,n=uint32_t(shots.size());
        std::memcpy(data,&version,4);std::memcpy(data+4,&n,4);data+=8;
        // One ordered pass over opted-in shots at save. Only committed
        // distance and last aim survive; native binding owns the velocity.
        for (const auto& [id,v]:shots) {
            Saved row{{},v.data,v.stamp};
            if (!refs || refs->persist(&v.ref,&row.key)!=1 ||
                row.key.kind!=YR_REF_BULLET || row.key.identity!=id) return false;
            std::memcpy(data,&row,sizeof(row));data+=sizeof(row);
        }
        return true;
    }
    static bool read(const uint8_t* data,MissileBook* runtime=nullptr,const YR_ReferencesV1* refs=nullptr) noexcept try {
        const auto* end=data+bytes;
        uint32_t version,n;
        std::memcpy(&version,data,4);std::memcpy(&n,data+4,4);data+=8;
        if (version!=5 || n>capacity || (n && runtime && !refs)) return false;
        int last=0;
        for (uint32_t i=0;i<n;++i) {
            Saved row{};
            std::memcpy(&row,data,sizeof(row));data+=sizeof(row);
            if ((row.stamp>2 && !(row.stamp&0x80000000u)) || row.key.kind!=YR_REF_BULLET || row.key.identity<=last ||
                row.data.firer< -2 || (row.data.firer==-2 && (!row.stamp || row.data.remaining ||
                    row.data.aim.x || row.data.aim.y || row.data.aim.z)) || unsigned(row.data.airborne)>1 || (row.data.firer<=0 && row.data.airborne) ||
                (row.data.firer==-1 && row.data.remaining) ||
                row.data.remaining<0 || !StraightPath::valid(row.data.aim)) return false;
            last=row.key.identity;
            if (runtime) {
                YR_ObjectRefV1 ref{};
                if (refs->bind(&row.key,&ref)!=1 || ref.id!=last || !runtime->add(ref,row.data,row.stamp)) return false;
            }
        }
        while (data!=end) if (*data++) return false;
        return true;
    } catch (...) {return false;}
};

// Standard non-cruising MissileTrajectory. No pre-aim, volatility,
// prediction, custom water handling or UniqueCurve in this branch.
struct MissilePath : StraightPath {
    double launch=.001,acceleration=10.,turn=10.,limit=-3.;
    bool locked{};
    bool read(const PhobosRules::Rules& c) {
        if (!StraightPath::read(c,false)) return false;
        using namespace PhobosRules;
        locked=c.flag("Trajectory.Missile.LockDirection",0)!=0;
        char pre[96]{};
        auto field=c.text("Trajectory.Missile.PreAimCoord",pre);
        if (field==Result::Invalid || (field==Result::Applied && std::strcmp(pre,"0,0,0")) ||
            c.flag("Trajectory.Missile.IgnoreWaterSurface",0) || c.flag("Trajectory.Missile.UniqueCurve",0) ||
            c.flag("Trajectory.Missile.CruiseEnable",0) || c.flag("Trajectory.Missile.CollisionDetection",0) ||
            c.flag("Trajectory.Missile.SuicideShortOfROT",0) ||
            c.real("Trajectory.Missile.VolatilityRange",0.,-1e8,1e8)>0 ||
            (!locked && speed>64. && c.flag("Trajectory.LeadTimeCalculate",1))) return false;
        auto real=[&](const char* key,double& v) {
            return YRpp::Ini::Read<80>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view text){return Text::ParseReal(text,v) && std::isfinite(v);})!=Result::Invalid;
        };
        gravity=Rules{c.ini,"AudioVisual"}.number("Gravity",3,0,32767);
        if (!real("Gravity",gravity) || gravity<0 || gravity>32767.) return false;
        if (c.flag("Floater",0)) gravity*=.5;
        return real("Trajectory.Missile.LaunchSpeed",launch) && launch>=.001 && launch<=32767. &&
            real("Trajectory.Missile.Acceleration",acceleration) && std::abs(acceleration)<=32767. &&
            real("Trajectory.Missile.TurningSpeed",turn) && turn>=0. && turn<=360. &&
            real("Trajectory.Missile.SuicideAboveRange",limit);
    }
    int budget(double length) const {
        const double value=limit<0 ? int(length)*-limit : limit>0 ? 256.*limit : double(INT_MAX);
        return value<=INT_MAX ? int(value) : -1;
    }
    bool birth(const YR_BEventV1& e,YR_BReplyV1& out,MissileBook& book,const YR_ReferencesV1& refs) const {
        if (e.data.flight.warhead<0 || !valid(e.position) || !valid(e.data.flight.destination)) return false;
        const Point to=e.data.flight.destination;
        const double d=std::sqrt(squared(e.position,to));
        if (d<1. || d>=INT_MAX || budget(d)<0) return false;
        const double factor=launch/d;
        const double x=(to.x-e.position.x)*factor,y=(to.y-e.position.y)*factor,z=(to.z-e.position.z)*factor;
        if (e.stage==YR_B_CREATE) {
            const auto& f=e.data.flight;
            YR_ObjectRefV1 ref{};
            if (f.vx==x && f.vy==y && f.vz==z && refs.find(YR_REF_BULLET,e.instance,&ref)==1 &&
                ref.generation==e.owner.generation && ref.id==e.instance)
                book.add(ref,{budget(d),to});
            return false;
        }
        if (book.shots.size()>=MissileBook::capacity) return false;
        out.value=YR_B_MANAGED;out.vx=x;out.vy=y;out.vz=z;
        return true;
    }
    bool step(const YR_BEventV1& e,YR_BReplyV1& out,MissileBook& book,
              const YR_ReferencesV1& refs,const YR_BOperationsV1& ops) const {
        auto it=book.shots.find(e.instance);
        if (it==book.shots.end() || it->second.data.firer || e.tick<0 || !valid(e.position)) return false;
        auto& live=it->second;
        YR_ObjectRefV1 ref{};
        if (refs.find(YR_REF_BULLET,e.instance,&ref)!=1 || ref.kind!=YR_REF_BULLET ||
            ref.id!=e.instance || ref.registration!=live.ref.registration ||
            ref.generation!=live.ref.generation || ref.generation!=e.owner.generation) return false;
        Point aim=live.data.aim;
        if (!locked && e.target.id>0 && e.target.registration && e.target.generation==ref.generation) {
            YR_BActorV1 a{sizeof(a)};
            if (ops.actor && ops.actor(&e.target,-1,&a)==1 && a.struct_size>=sizeof(a) &&
                a.strength>0 && valid(a.position)) aim=a.position;
        }
        // Apply gravity before acceleration, then rotate the velocity
        // towards this tick's aim, limited to TurningSpeed degrees.
        const auto& p=e.data.path;
        const auto at=e.position;
        double x=p.vx,y=p.vy,z=p.vz-gravity;
        const double length=std::sqrt(x*x+y*y+z*z);
        const double distance=std::sqrt(squared(at,aim));
        if (!std::isfinite(length) || length<1.e-9 || distance==0. || !live.data.remaining) {
            if (!std::isfinite(length)) return false;
            out.value=YR_B_END_SEGMENT;out.dx=at.x;out.dy=at.y;out.count=uint32_t(at.z);
            out.vx=out.vy=out.vz=0.;return true;
        }
        const double current=length+acceleration;
        double rate=acceleration>0. || (acceleration==0. && launch<=speed) ?
            (std::min)(current,speed) : (std::max)(current,speed);
        if (rate<=0. || rate>32767.) return false;
        x/=length;y/=length;z/=length;
        const double ax=(aim.x-at.x)/distance,ay=(aim.y-at.y)/distance,az=(aim.z-at.z)/distance;
        const double dot=std::clamp(ax*x+ay*y+az*z,-1.,1.);
        const double angle=std::acos(dot),allowed=turn*(std::numbers::pi/180.);
        if (angle<=allowed) {x=ax;y=ay;z=az;}
        else if (allowed>0.) {
            const double sine=std::sqrt((std::max)(0.,1.-dot*dot));
            if (sine>1.e-9) {
                const double blend=std::sin(allowed)/sine,retain=std::cos(allowed)-dot*blend;
                x=x*retain+ax*blend;y=y*retain+ay*blend;z=z*retain+az*blend;
            }
        }
        const bool close=dot>0 && rate>distance;
        if (close) rate=distance;
        const bool end=rate>live.data.remaining;
        if (end) rate=live.data.remaining;
        const double factor=rate/std::sqrt(x*x+y*y+z*z);
        x*=factor;y*=factor;z*=factor;
        const Point next{at.x+int(x),at.y+int(y),at.z+int(z)};
        if (!valid(next)) return false;
        out.dx=next.x;out.dy=next.y;out.count=uint32_t(next.z);
        out.vx=x;out.vy=y;out.vz=z;
        out.value=end || close || squared(next,aim)<double(detonate)*detonate ? YR_B_END_SEGMENT : YR_B_MANAGED;
        if (!end) snapEnd(e,out,ops);
        // PATH is a proposal only. PATH_RESULT commits once after native
        // movement, including any host clipping. Never persist this scratch.
        live.proposed={live.data.remaining-int(rate),aim};live.tick=e.tick;
        live.vx=x;live.vy=y;live.vz=z;
        return true;
    }
};
}
