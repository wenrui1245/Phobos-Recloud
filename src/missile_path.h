// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "straight_path.h"
#include "yrpp_a_refs_api.h"
#include "virtual_offset.h"
#include "bounce_api.h"
#include <map>
#include <vector>
#include <algorithm>
#include <numbers>
#include <unordered_map>

namespace PhobosSimulation {
struct MissileBook {
    using Point=YR_BPointV1;
    // firer==-1 stores a sampled Bombard middle, 0 a missile distance, >0 remaining
    // stores the absolute expiry frame for a virtual projectile.
    // Lead shots use remaining as the phase and aim as the last sample
    // or the final intercept. Both travel in the existing save/CRC stream.
    static constexpr int straightLead=-4;
    // Virtual shots only. Engrave stores the start tick instead of a chase
    // range, and its launch bearing instead of a Tracing orbit phase.
    static constexpr int engrave=2;
    static constexpr int maxDrift=46340+1024*256; // rotated fixed offset + bounded host scatter
    enum LeadStep { AwaitSample, Sampled, Locked };
    struct Cursor {int remaining;Point aim;int firer{},airborne{};double preaim{};int groupType=-1,groupOrder=-1;int chase{},flags{};
        StraightPath::Burst burst{};
        Point drift{}; // Missile world-space offset, independent of the moving aim.
        int travelled{},phase{};
        Point initialTarget{}; // Bombard only: unshifted target at creation
    };
    struct VirtualWeapon {int range=2560,life=120;};
    std::unordered_map<int,VirtualWeapon> virtualWeapons; // immutable rules catalogue, not save state
    // The module has a fixed 2 MiB stream. These variants never coexist:
    // virtual orbit, missile displacement, or straight/arc launch state.
    struct Stored {
        int remaining;Point aim;int firer,airborne;double preaim;
        int first,second,chase,flags;
        static Stored pack(const Cursor& c) {
            Stored s{c.remaining,c.aim,c.firer,c.airborne,c.preaim,c.groupType,c.groupOrder,c.chase,c.flags};
            if (!c.firer) {s.first=c.drift.x;s.second=c.drift.y;s.airborne=c.drift.z;}
            // A Bombard consumes neither the virtual lifetime nor the orbit
            // fields. Store its two target samples alongside the fixed apex.
            if (c.firer==-1 && c.phase) {
                s.remaining=c.initialTarget.x;s.airborne=c.initialTarget.y;s.preaim=c.initialTarget.z;
                s.first=c.drift.x;s.second=c.drift.y;s.chase=c.drift.z;s.flags=c.phase;
            }
            if (c.firer==straightLead || c.firer==-3) {
                s.first=c.burst.packed();s.second=c.burst.count;s.chase=c.travelled;s.flags=c.phase;
            }
            return s;
        }
        Cursor unpack() const {
            Cursor c{remaining,aim,firer,airborne,preaim,-1,-1,chase,flags};
            if (!firer) {c.drift={first,second,airborne};c.airborne=0;}
            else if (firer==-1 && flags) {
                if (!(preaim>=-32767. && preaim<=32767. && preaim==std::trunc(preaim))) {
                    c.remaining=-1;return c;
                }
                c.initialTarget={remaining,airborne,int(preaim)};c.drift={first,second,chase};c.phase=flags;
                c.remaining=c.airborne=c.chase=c.flags=0;c.preaim=0.;
            }
            else if (firer==straightLead || firer==-3) {
                c.burst={first<0 ? -(first+1):first,second,first<0};
                c.travelled=chase;c.phase=flags;c.chase=c.flags=0;
            } else {c.groupType=first;c.groupOrder=second;}
            return c;
        }
    };
    struct Saved {YR_SavedObjectV1 key;Stored data;uint32_t stamp;};
    struct Live {
        YR_ObjectRefV1 ref;
        Cursor data,proposed{};
        int tick=-1;
        uint32_t groupOrdinal{};
        uint32_t stamp{}; // high bit: launch tick. Otherwise 1=intercept blast, 2=delete.
        double vx{},vy{},vz{};
        bool bounced{}; // PATH proposal only; never persisted
        Point bouncePoint{};
    };
    struct Launch {
        YR_BEventV1 event{};
        YR_BRangeV1 rows[2]{};
        Cursor cursor{};
        double vx{},vy{},vz{};
        bool waiting{},accepted{};
    } launch;
    static_assert(sizeof(Saved)==72 && sizeof(Stored)==48 && sizeof(YR_SavedObjectV1)==12 &&
        offsetof(Saved,data)==16 && offsetof(Saved,stamp)==64);
    static constexpr uint32_t capacity=4096,bytes=8+capacity*sizeof(Saved);
    std::map<int,Live> shots;
    struct OrbitGroup {std::vector<int> members;};
    std::map<std::pair<int,int>,OrbitGroup> orbitGroups;
    uint64_t digest{};
    static uint64_t word(const Live& v) {
        uint64_t x=v.ref.id;
        auto mix=[&](int i){x=(x^uint32_t(i))*0x9e3779b97f4a7c15ull;x^=x>>29;};
        mix(v.data.remaining);mix(v.data.aim.x);mix(v.data.aim.y);mix(v.data.aim.z);mix(v.data.firer);mix(v.data.airborne);
        if (v.data.preaim) {uint64_t bits{};std::memcpy(&bits,&v.data.preaim,8);mix(int(bits));mix(int(bits>>32));}
        if (v.data.groupType>=0) {mix(v.data.groupType);mix(v.data.groupOrder);}
        mix(v.data.chase);mix(v.data.flags);
        mix(v.data.burst.packed());mix(v.data.burst.count);
        mix(v.data.drift.x);mix(v.data.drift.y);mix(v.data.drift.z);
        mix(v.data.travelled);mix(v.data.phase);
        if (v.data.firer==-1 && v.data.phase) {
            mix(v.data.initialTarget.x);mix(v.data.initialTarget.y);mix(v.data.initialTarget.z);
        }
        if (v.stamp) mix(int(v.stamp));
        return x;
    }
    void clear(){shots.clear();orbitGroups.clear();digest=0;launch={};}
    void retire(int id) {
        if (launch.event.instance==id) launch={};
        auto it=shots.find(id);
        if (it!=shots.end()) {
            const auto c=it->second.data;
            if (c.groupType>=0) {
                auto g=orbitGroups.find({c.firer,c.groupType});
                if (g!=orbitGroups.end()) {
                    auto& members=g->second.members;
                    const auto ordinal=it->second.groupOrdinal;
                    if (ordinal<members.size() && members[ordinal]==id) {
                        members.erase(members.begin()+ordinal);
                        // A removal changes contiguous group spacing. Update only
                        // this group's survivors, once at the lifetime event.
                        for (size_t n=ordinal;n<members.size();++n)
                            shots.find(members[n])->second.groupOrdinal=uint32_t(n);
                    }
                    if (members.empty()) orbitGroups.erase(g);
                }
            }
            digest^=word(it->second);shots.erase(it);
        }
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
        if (added) {
            it->second.stamp=stamp;
            if (c.groupType>=0) try {
                auto& group=orbitGroups[{c.firer,c.groupType}].members;
                if (c.groupOrder<0) {
                    const int last=group.empty() ? -1 : shots.find(group.back())->second.data.groupOrder;
                    if (last==INT_MAX) {shots.erase(it);return false;}
                    it->second.data.groupOrder=last+1;
                }
                const int order=it->second.data.groupOrder;
                const auto place=std::lower_bound(group.begin(),group.end(),order,[&](int id,int value) {
                    return shots.find(id)->second.data.groupOrder<value;
                });
                const auto ordinal=uint32_t(place-group.begin());
                if (place!=group.end() && shots.find(*place)->second.data.groupOrder==order) {shots.erase(it);return false;}
                group.insert(place,ref.id);
                // Binding after load is in native identity order. Rebuild the
                // saved creation order only here, never by a per-tick scan.
                for (size_t n=ordinal;n<group.size();++n)
                    shots.find(group[n])->second.groupOrdinal=uint32_t(n);
            } catch (...) {
                shots.erase(it);
                const auto group=orbitGroups.find({c.firer,c.groupType});
                if (group!=orbitGroups.end() && group->second.members.empty()) orbitGroups.erase(group);
                return false;
            }
            digest^=word(it->second);
        }
        return added;
    }
    // A deferred INITIAL runs after CREATE. Preserve a lifetime stamp
    // already recorded at birth without allocating a second shot.
    bool bindDrop(YR_ObjectRefV1 ref,Point middle) {
        if (!StraightPath::valid(middle)) return false;
        const auto it=shots.find(ref.id);
        Cursor c{0,middle,-1};
        if (it==shots.end()) return add(ref,c);
        auto& v=it->second;
        if (v.ref.registration!=ref.registration || v.ref.generation!=ref.generation ||
            v.data.firer!=-2 || !(v.stamp&0x80000000u)) return false;
        digest^=word(v);v.data=c;digest^=word(v);
        return true;
    }
    bool accept(const YR_BEventV1& e) {
        auto it=shots.find(e.instance);
        if (it==shots.end()) return false;
        auto& v=it->second;
        const auto& p=e.data.path;
        if (v.tick<0 || v.tick!=e.tick || v.ref.generation!=e.owner.generation) return false;
        v.tick=-1;
        if (p.vx!=v.vx || p.vy!=v.vy || p.vz!=v.vz ||
            (v.bounced && (p.forced || p.exhausted || squaredBounce(e.position,v.bouncePoint)))) return false;
        digest^=word(v);v.data=v.proposed;digest^=word(v);
        return true;
    }
    static bool squaredBounce(Point a,Point b) {return a.x!=b.x || a.y!=b.y || a.z!=b.z;}
    bool save(uint8_t* data,const YR_ReferencesV1* refs) const {
        std::memset(data,0,bytes);
        uint32_t version=13,n=uint32_t(shots.size());
        std::memcpy(data,&version,4);std::memcpy(data+4,&n,4);data+=8;
        // One ordered pass over opted-in shots at save. Only committed
        // distance and last aim survive; native binding owns the velocity.
        for (const auto& [id,v]:shots) {
            YR_SavedObjectV1 key{};
            if (!refs || refs->persist(&v.ref,&key)!=1 ||
                key.kind!=YR_REF_BULLET || key.identity!=id) return false;
            // Keep both alignment gaps zero. A whole-struct memcpy would also
            // persist the compiler's unspecified stack padding in the image.
            std::memcpy(data,&key,sizeof(key));
            const auto stored=Stored::pack(v.data);
            std::memcpy(data+offsetof(Saved,data),&stored,sizeof(stored));
            std::memcpy(data+offsetof(Saved,stamp),&v.stamp,sizeof(v.stamp));
            data+=sizeof(Saved);
        }
        return true;
    }
    static bool read(const uint8_t* data,MissileBook* runtime=nullptr,const YR_ReferencesV1* refs=nullptr) noexcept try {
        const auto* end=data+bytes;
        uint32_t version,n;
        std::memcpy(&version,data,4);std::memcpy(&n,data+4,4);data+=8;
        if (version!=13 || n>capacity || (n && runtime && !refs)) return false;
        int last=0;
        for (uint32_t i=0;i<n;++i) {
            Saved row{};
            std::memcpy(&row,data,sizeof(row));data+=sizeof(row);
            const auto c=row.data.unpack();
            if ((row.stamp>2 && !(row.stamp&0x80000000u)) || row.key.kind!=YR_REF_BULLET || row.key.identity<=last ||
                c.firer<straightLead || (c.firer==straightLead &&
                    (c.remaining>Locked || c.preaim)) || (c.firer==-3 && c.preaim) || (c.firer==-2 && (!row.stamp || c.remaining ||
                    c.aim.x || c.aim.y || c.aim.z)) || unsigned(c.airborne)>1 || (c.firer<=0 && c.airborne) ||
                (c.firer==-1 && c.remaining) ||
                !std::isfinite(c.preaim) || std::abs(c.preaim)>1.e9 ||
                (c.firer<=0 && c.preaim<0.) || c.groupType< -1 ||
                (c.groupType>=0 && (c.firer<=0 || c.groupOrder<0)) ||
                (c.groupType<0 && c.groupOrder!=-1) || c.chase<0 || (c.firer>0 && ((c.flags&engrave) ?
                    (c.groupType!=-1 || c.chase>c.remaining || std::abs(c.preaim)>std::numbers::pi) : c.chase>8388384)) ||
                (c.firer>0 ? unsigned(c.flags)>3 : c.firer==0 ?
                    (c.flags&~126)!=0 || (!(c.flags&16) && c.chase>65535) : c.chase || c.flags) ||
                c.burst.count<1 || c.travelled<0 ||
                (c.burst.flip && (c.burst.count>4096 || c.burst.index>=c.burst.count)) ||
                unsigned(c.phase)>Locked || (c.phase && c.firer!=-3 && c.firer!=-1) ||
                (c.firer==-1 && (!StraightPath::valid(c.drift) || !StraightPath::valid(c.initialTarget))) ||
                (c.travelled && c.firer!=straightLead) ||
                std::abs(double(c.drift.x))>maxDrift || std::abs(double(c.drift.y))>maxDrift ||
                std::abs(double(c.drift.z))>32767 ||
                c.remaining<0 || !StraightPath::valid(c.aim)) return false;
            last=row.key.identity;
            if (runtime) {
                YR_ObjectRefV1 ref{};
                if (refs->bind(&row.key,&ref)!=1 || ref.id!=last || !runtime->add(ref,c,row.stamp)) return false;
            }
        }
        while (data!=end) if (*data++) return false;
        return true;
    } catch (...) {return false;}
};

// Standard MissileTrajectory, including resumable cruise and terrain lookahead.
// UniqueCurve launch, descent and glide phases share the committed identity book.
// Custom water handling and general trajectory offsets remain conservative fallbacks.
struct MissilePath : StraightPath {
    double launch=.001,acceleration=10.,turn=10.,limit=-3.;
    bool locked{},reduce=true,lead=true;
    bool cruise{},alongLevel{},collision{},unique{};
    int cruiseRange=1280,cruiseAltitude=800;
    int scatterMin{},scatterMax{};
    Point preaim{};
    bool ignoreWater{};
    bool facingCoord{};
    bool suicideTurn{};
    double volatility{};
    int volatilityPeriod=4;
    unsigned searchFlags(const MissileBook::Cursor& cursor) const {
        // Standard missiles finish pre-aim at bit 2. Unique curves switch
        // out of their climb/descent loop at bit 64 instead.
        if (!(cursor.flags&(unique ? 64:2))) return 0;
        return YR_B_SEEK_FORWARD | (locked ? YR_B_SEEK_LOCKED:0);
    }
    bool read(const PhobosRules::Rules& c,Metrics query=nullptr) {
        if (!StraightPath::read(c,false,false,true,query)) return false;
        using namespace PhobosRules;
        locked=c.flag("Trajectory.Missile.LockDirection",0)!=0;
        lead=c.flag("Trajectory.LeadTimeCalculate",1)!=0;
        facingCoord=c.flag("Trajectory.Missile.FacingCoord",0)!=0;
        suicideTurn=c.flag("Trajectory.Missile.SuicideShortOfROT",0)!=0;
        volatility=std::trunc((std::min)(1.,c.real("Trajectory.Missile.VolatilityRange",0.,0.,32767.))*256.);
        volatilityPeriod=c.number("Trajectory.Missile.VolatilityPeriod",4,1,INT_MAX);
        char pre[96]{};
        auto field=c.text("Trajectory.Missile.PreAimCoord",pre);
        if (field==Result::Invalid) return false;
        if (field==Result::Applied) {
            std::string_view value(pre);
            const auto comma=value.find(',');
            const auto second=comma==value.npos ? value.npos : value.find(',',comma+1);
            if (comma==value.npos || second==value.npos ||
                !Text::ParseInt(value.substr(0,comma),preaim.x) ||
                !Text::ParseInt(value.substr(comma+1,second-comma-1),preaim.y) ||
                !Text::ParseInt(value.substr(second+1),preaim.z) ||
                std::abs(double(preaim.x))>32767. || std::abs(double(preaim.y))>32767. ||
                std::abs(double(preaim.z))>32767.) return false;
        }
        scatterMin=int(c.real("Trajectory.Missile.PreAimScatter.Min",0.,0.,32767.)*256.);
        scatterMax=int(c.real("Trajectory.Missile.PreAimScatter.Max",0.,0.,32767.)*256.);
        if (scatterMin>scatterMax) return false;
        reduce=c.flag("Trajectory.Missile.ReduceCoord",1)!=0;
        cruise=c.flag("Trajectory.Missile.CruiseEnable",0)!=0;
        alongLevel=c.flag("Trajectory.Missile.CruiseAlongLevel",0)!=0;
        collision=c.flag("Trajectory.Missile.CollisionDetection",0)!=0;
        cruiseRange=int((std::max)(.5,c.real("Trajectory.Missile.CruiseUnableRange",5.,0.,32767.))*256.);
        cruiseAltitude=c.number("Trajectory.Missile.CruiseAltitude",800,0,32767);
        ignoreWater=c.flag("Trajectory.Missile.IgnoreWaterSurface",0)!=0;
        auto real=[&](const char* key,double& v) {
            return YRpp::Ini::Read<80>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view text){return Text::ParseReal(text,v) && std::isfinite(v);})!=Result::Invalid;
        };
        gravity=Rules{c.ini,"AudioVisual"}.number("Gravity",3,0,32767);
        if (!real("Gravity",gravity) || gravity<0 || gravity>32767.) return false;
        if (c.flag("Floater",0)) gravity*=.5;
        unique=c.flag("Trajectory.Missile.UniqueCurve",0)!=0;
        if (unique) {
            inaccurate=false;speed=192.;acceleration=4.;turn=10.;snap=154;detonate=128;
            cruise=collision=alongLevel=locked=suicideTurn=false;volatility=0.;
            preaim={};scatterMin=scatterMax=0;launch=4.;rotation=0.;limit=0.;
            return true;
        }
        if (!real("Trajectory.Missile.LaunchSpeed",launch) || !real("Trajectory.Missile.TurningSpeed",turn)) return false;
        launch=(std::max)(.001,launch);
        turn=(std::max)(0.,turn);
        return launch<=32767. && turn<=360. &&
            real("Trajectory.Missile.Acceleration",acceleration) && std::abs(acceleration)<=32767. &&
            real("Trajectory.Missile.SuicideAboveRange",limit) &&
            // Bound only the spatial ray; never enumerate world objects. A
            // zero-turn missile cannot steer around terrain and uses fixed height.
            (!(collision || (cruise && alongLevel)) || turn<=1.e-10 ||
                speed/turn*180./std::numbers::pi<=65536.);
    }
    bool terrainHeight(const YR_BEventV1& e,const YR_BOperationsV1& ops,int& height) const {
        const auto at=e.position;
        auto sample=[&](Point q) {
            YR_BSurfaceV1 tile{sizeof(tile)};
            if (!valid(q) || !ops.surface || ops.surface(e.owner.generation,q,&tile)!=1 ||
                tile.struct_size<sizeof(tile)) return false;
            height=(std::max)(height,tile.bridge ? tile.deck:tile.height);
            return height>=-32767 && height<=32767;
        };
        height=-32767;
        if (!sample(at)) return false;
        if (turn<=1.e-10) return true;
        const double ray=speed/turn*180./std::numbers::pi;
        const double angle=std::atan2(e.data.path.vy,e.data.path.vx);
        const int dx=int(ray*std::cos(angle)),dy=int(ray*std::sin(angle));
        const int steps=(std::max)(std::abs(dx),std::abs(dy))/256+1;
        Point previous=at;
        // Terrain along one steering radius is necessary for forward collision
        // prediction. At most 257 cells plus diagonal seam cells per missile
        // tick; an occupancy index cannot replace changing terrain heights.
        for (int i=1;i<=steps;++i) {
            const int64_t qx=int64_t(at.x)+dx/steps*i,qy=int64_t(at.y)+dy/steps*i;
            if (qx<0 || qy<0 || qx>INT_MAX-32767 || qy>INT_MAX-32767) break;
            Point q{int(qx),int(qy),at.z};
            if (!sample(q)) break; // Match Mix: stop at the map boundary.
            if ((q.x>>8)!=(previous.x>>8) && (q.y>>8)!=(previous.y>>8)) {
                const Point a{q.x,previous.y,at.z},b{previous.x,q.y,at.z};
                // Both seam cells conservatively protect the corner. Mix uses
                // one projected seam cell; this can climb a little earlier.
                if (!sample(a) || !sample(b)) return false;
            }
            previous=q;
        }
        return true;
    }
    int budget(double length) const {
        const double value=limit<0 ? int(length)*-limit : limit>0 ? 256.*limit : double(INT_MAX);
        return value<=INT_MAX ? int(value) : -1;
    }
    bool birth(const YR_BEventV1& e,YR_BReplyV1& out,MissileBook& book,const YR_ReferencesV1& refs,
               const YR_BOperationsV1& ops,const YR_BBounceV1* axes=nullptr,const Point* sampled=nullptr) const {
        if (e.data.flight.warhead<0 || !valid(e.position) || !valid(e.data.flight.destination)) return false;
        const bool scatter=(preaim.x || preaim.y || preaim.z) && (scatterMin || scatterMax);
        auto& ticket=book.launch;
        if (scatter && !sampled) {
            if (e.stage==YR_B_CREATE) {
                const auto pending=ticket;ticket={};
                YR_ObjectRefV1 ref{};
                const auto& f=e.data.flight;
                if (pending.accepted && pending.event.instance==e.instance && pending.event.type_index==e.type_index &&
                    pending.event.tick==e.tick && pending.event.owner.generation==e.owner.generation &&
                    !squared(pending.event.position,e.position) && !squared(pending.event.data.flight.destination,f.destination) &&
                    pending.vx==f.vx && pending.vy==f.vy && pending.vz==f.vz &&
                    refs.find(YR_REF_BULLET,e.instance,&ref)==1 && ref.generation==e.owner.generation)
                    book.add(ref,pending.cursor);
                return false;
            }
            ticket={};
            if (e.stage!=YR_B_INITIAL || e.original<0 || !(e.original&YR_B_HAS_RANGED) ||
                book.shots.size()>=MissileBook::capacity) return false;
            ticket.event=e;ticket.waiting=true;
            ticket.rows[0]={scatterMin,scatterMax,0};ticket.rows[1]={0,0,1};
            out.value=YR_B_REQUEST_RANGES;out.count=2;out.ranges=ticket.rows;
            return true;
        }
        if (e.data.flight.warhead<0 || !valid(e.position) || !valid(e.data.flight.destination)) return false;
        Point to=e.data.flight.destination,drift{};
        const bool pre=preaim.x || preaim.y || preaim.z;
        double angle=0.;
        Burst slot{};
        if (!unique && (shifted() || pre)) {
            YR_BLauncherV1 launcher{{sizeof(launcher)}};
            const bool firer=e.actor.registration && e.actor.generation==e.owner.generation &&
                ops.actor && ops.actor(&e.actor,-1,&launcher.base)==1 &&
                launcher.base.struct_size>=sizeof(launcher) && valid(launcher.base.position);
            const bool captured=shotBurst(e.instance,slot);
            if (!captured && e.actor.registration && !firer && (rotation || (mirror && (preaim.y || aimOffset.y)))) return false;
            const auto source=firer ? launcher.base.position : e.position;
            angle=std::atan2(double(to.y)-source.y,double(to.x)-source.x);
            if (e.actor.registration && (facingCoord || (to.x==source.x && to.y==source.y))) {
                YR_BFacingV1 frame{sizeof(frame)};
                if (!axes || !axes->facing || axes->facing(&e.actor,1,&frame)!=1 || frame.struct_size<sizeof(frame)) return false;
                angle=std::atan2(frame.y,frame.x);
            }
            if (!captured && firer)
                slot={(std::max)(0,launcher.burst),(std::max)(1,launcher.weapon_burst)};
        }
        if (shifted() && !unique) {
            drift=displacement(angle,slot);
            if (!translate(to,drift)) return false;
        }
        if (inaccurate) {
            if (!spread(e.instance,to)) return false;
            drift.x=to.x-e.data.flight.destination.x;
            drift.y=to.y-e.data.flight.destination.y;
        }
        // Mix records OriginalDistance before lateral aim offsets. The fuel
        // budget and pre-aim reduction must not grow with the offset.
        const double d=std::sqrt(squared(e.position,e.data.flight.destination));
        if (d<1. || d>=INT_MAX || budget(d)<0) return false;
        if (unique) {
            int height=int(d);
            height=height<2048 ? int(height*.75)+512:height>3840 ? int(height*.4)+512:2048;
            height=height<3200 ? height/2:height-1600;
            if (height+double(e.position.z)>32767.) return false;
            if (e.stage==YR_B_CREATE) {
                YR_ObjectRefV1 ref{};
                const auto& f=e.data.flight;
                if (!f.vx && !f.vy && f.vz==4. && refs.find(YR_REF_BULLET,e.instance,&ref)==1 &&
                    ref.generation==e.owner.generation && ref.id==e.instance)
                    book.add(ref,{INT_MAX,to,0,0,0.,-1,-1,height,16});
                return false;
            }
            if (book.shots.size()>=MissileBook::capacity) return false;
            out.value=YR_B_MANAGED;out.vx=out.vy=0.;out.vz=4.;return true;
        }
        double dx=to.x-e.position.x,dy=to.y-e.position.y,dz=to.z-e.position.z;
        double preDistance=std::sqrt(double(preaim.x)*preaim.x+double(preaim.y)*preaim.y+double(preaim.z)*preaim.z);
        if (preDistance>0.) {
            const double co=std::cos(angle),si=std::sin(angle);
            const bool odd=mirror && slot.mirrored();
            const double side=sampled ? sampled->y : (odd ? -double(preaim.y):double(preaim.y));
            const Point selected=sampled ? *sampled:preaim;
            double px=selected.x*co+side*si,py=selected.x*si-side*co,pz=selected.z;
            const double mult=int(d)*turn/(256.*45.);
            if (reduce && turn>1.e-10 && mult<1.) {
                const auto& target=e.data.flight.destination;
                px=(target.x-e.position.x)*(1.-mult)+px*mult;
                py=(target.y-e.position.y)*(1.-mult)+py*mult;
                pz=(target.z-e.position.z)*(1.-mult)+pz*mult;
            }
            dx=px;dy=py;dz=pz;
            spin(dx,dy,dz,co,si,slot);
            // Mix uses an integer OriginalDistance / (10 * LeptonsPerCell)
            // here. At short range the reduced launch vector steers at once.
            if (reduce && d<2560.) preDistance=0.;
        }
        const double magnitude=std::sqrt(dx*dx+dy*dy+dz*dz);
        if (magnitude<1.e-10) return false;
        const double factor=launch/magnitude;
        const double x=dx*factor,y=dy*factor,z=dz*factor;
        if (e.stage==YR_B_CREATE) {
            const auto& f=e.data.flight;
            YR_ObjectRefV1 ref{};
            if (f.vx==x && f.vy==y && f.vz==z && refs.find(YR_REF_BULLET,e.instance,&ref)==1 &&
                ref.generation==e.owner.generation && ref.id==e.instance)
                book.add(ref,{budget(d),to,0,0,preDistance,-1,-1,0,preDistance>0. ? 0:2,{},drift});
            return false;
        }
        if (book.shots.size()>=MissileBook::capacity) return false;
        out.value=YR_B_MANAGED;out.vx=x;out.vy=y;out.vz=z;
        if (scatter && sampled) {
            ticket.cursor={budget(d),to,0,0,preDistance,-1,-1,0,preDistance>0. ? 0:2,{},drift};
            ticket.vx=x;ticket.vy=y;ticket.vz=z;ticket.waiting=false;ticket.accepted=true;
        }
        return true;
    }
    bool rolled(const YR_BEventV1& e,YR_BReplyV1& out,MissileBook& book,
                const YR_ReferencesV1& refs,const YR_BOperationsV1& ops,const YR_BBounceV1* axes) const {
        auto& t=book.launch;
        const auto& r=e.data.rolls;
        if (!t.waiting || t.accepted || t.event.instance!=e.instance || t.event.type_index!=e.type_index ||
            t.event.tick!=e.tick || t.event.owner.generation!=e.owner.generation || r.count!=2 || !r.samples ||
            r.samples[0]<scatterMin || r.samples[0]>scatterMax || r.samples[0]!=std::trunc(r.samples[0]) ||
            !(r.samples[1]>=0. && r.samples[1]<=1.)) {t={};return false;}
        double px=preaim.x,py=preaim.y,pz=preaim.z;
        if (mirror && py) {
            Burst slot{};
            if (!shotBurst(t.event.instance,slot) && t.event.actor.registration) {
                YR_BLauncherV1 launcher{{sizeof(launcher)}};
                if (!ops.actor || ops.actor(&t.event.actor,-1,&launcher.base)!=1 ||
                    launcher.base.struct_size<sizeof(launcher)) {t={};return false;}
                slot.index=launcher.burst;
            }
            if (slot.mirrored()) py=-py;
        }
        // Mix uses the least-aligned coordinate axis for a stable perpendicular
        // basis, then truncates its vector displacement to integer coordinates.
        double ax=0.,ay=0.,az=0.;
        if (std::abs(px)<=std::abs(py) && std::abs(px)<=std::abs(pz)) ax=1.;
        else if (std::abs(py)<=std::abs(pz)) ay=1.;else az=1.;
        double bx=py*az-pz*ay,by=pz*ax-px*az,bz=px*ay-py*ax;
        const double length=std::sqrt(bx*bx+by*by+bz*bz);
        if (length<1.e-10) {t={};return false;}
        bx/=length;by/=length;bz/=length;
        double cx=py*bz-pz*by,cy=pz*bx-px*bz,cz=px*by-py*bx;
        const double second=std::sqrt(cx*cx+cy*cy+cz*cz);
        cx/=second;cy/=second;cz/=second;
        const double angle=r.samples[1]*2.*std::numbers::pi;
        const double co=std::cos(angle)*r.samples[0],si=std::sin(angle)*r.samples[0];
        const Point sampled{int(px)+int(bx*co+cx*si),int(py)+int(by*co+cy*si),int(pz)+int(bz*co+cz*si)};
        const auto original=t.event;
        const bool accepted=birth(original,out,book,refs,ops,axes,&sampled);
        if (!accepted) t={};
        return accepted;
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
        bool mobile=false;
        const bool replaced=e.original>=0 && (e.original&YR_B_PATH_NEW_TARGET);
        const bool preflight=live.data.preaim>0.;
        if ((!preflight || replaced) && !(searchFlags(live.data)&YR_B_SEEK_LOCKED) &&
            e.target.id>0 && e.target.registration && e.target.generation==ref.generation) {
            YR_BActorV1 a{sizeof(a)};
            if (ops.actor && ops.actor(&e.target,-1,&a)==1 && a.struct_size>=sizeof(a) &&
                a.strength>0 && valid(a.position)) {
                    Point updated=a.position;
                    if (translate(updated,live.data.drift)) {aim=updated;mobile=!replaced && e.target.kind!=YR_TECHNO_BUILDING;}
                }
        }
        if (unique && !(live.data.flags&64)) {
            const auto at=e.position;
            const auto& p=e.data.path;
            double x=p.vx,y=p.vy,z=p.vz;
            const double dx=double(aim.x)-at.x,dy=double(aim.y)-at.y;
            const double horizontal=std::sqrt(dx*dx+dy*dy);
            if (horizontal>1.e-10) {
                const double factor=std::abs(z/64.)/horizontal;
                x+=factor*dx;y+=factor*dy;
                const double length=std::sqrt(x*x+y*y);
                if (length>64.) {x*=64./length;y*=64./length;}
            }
            int flags=live.data.flags;
            if (!(flags&32) && at.z-p.source.z<live.data.chase) {
                if (z<160.) z+=4.;
            } else {
                flags|=32;
                const double future=at.z+8.*z;
                if (z> -160.) z-=4.;
                if (future<=aim.z || future<=p.source.z) flags|=64;
            }
            const Point next{int(at.x+x),int(at.y+y),int(at.z+z)};
            if (!valid(next)) return false;
            out.value=squared(next,aim)<double(detonate)*detonate ? YR_B_END_SEGMENT:YR_B_MANAGED;
            out.dx=next.x;out.dy=next.y;out.count=uint32_t(next.z);
            out.vx=x;out.vy=y;out.vz=z;
            snapEnd(e,out,ops);
            live.proposed=live.data;live.proposed.aim=aim;live.proposed.flags=flags;live.tick=e.tick;
            live.vx=x;live.vy=y;live.vz=z;
            return true;
        }
        // Mix computes its steering target from the last committed velocity
        // BEFORE gravity and acceleration. During pre-aim it is exactly one
        // truncated velocity step ahead. Steering toward the already falling
        // vector instead makes angled salvos dive throughout their launch.
        const auto& p=e.data.path;
        const auto at=e.position;
        const double previousSpeed=std::sqrt(p.vx*p.vx+p.vy*p.vy+p.vz*p.vz);
        if (!std::isfinite(previousSpeed) || previousSpeed>=32768.) return false;
        double x=p.vx,y=p.vy,z=p.vz-gravity;
        const double length=std::sqrt(x*x+y*y+z*z);
        const double aimDistance=std::sqrt(squared(at,aim));
        double distance=aimDistance;
        if (!std::isfinite(length) || length<1.e-9 || distance==0. || !live.data.remaining) {
            if (!std::isfinite(length)) return false;
            out.value=YR_B_END_SEGMENT;out.dx=at.x;out.dy=at.y;out.count=uint32_t(at.z);
            out.vx=out.vy=out.vz=0.;return true;
        }
        const double current=length+acceleration;
        double rate=acceleration>0. || (acceleration==0. && launch<=speed) ?
            (std::min)(current,speed) : (std::max)(current,speed);
        if (rate<=0. || rate>32767.) return false;
        Point steering=aim;
        if (preflight) {
            steering={at.x+int(p.vx),at.y+int(p.vy),at.z+int(p.vz)};
            distance=std::sqrt(squared(at,steering));
        }
        // Mix StandardVelocityChange: sample displacement between committed
        // target positions, then extrapolate using the mean terminal/current
        // speed. The persisted aim remains the unpredicted target snapshot.
        if (!unique && !preflight && lead && speed>64. && mobile) {
            const double time=distance/((speed+previousSpeed)/2.);
            const double px=double(aim.x)+(double(aim.x)-live.data.aim.x)*time;
            const double py=double(aim.y)+(double(aim.y)-live.data.aim.y)*time;
            const double pz=double(aim.z)+(double(aim.z)-live.data.aim.z)*time;
            if (!std::isfinite(px) || !std::isfinite(py) || !std::isfinite(pz) ||
                px<0. || py<0. || px>INT_MAX-32767 || py>INT_MAX-32767 || pz< -32767. || pz>32767.) return false;
            steering={int(px),int(py),int(pz)};
            distance=std::sqrt(squared(at,steering));
            if (distance<1.e-9) return false;
        }
        if (unique) {
            const double time=distance/192.;
            const double sx=double(aim.x)+(mobile ? (double(aim.x)-live.data.aim.x)*time:0.);
            const double sy=double(aim.y)+(mobile ? (double(aim.y)-live.data.aim.y)*time:0.);
            const double sz=double(aim.z)+time*48.;
            if (!std::isfinite(sx) || !std::isfinite(sy) || !std::isfinite(sz) || sx<0. || sy<0. ||
                sx>INT_MAX-32767. || sy>INT_MAX-32767. || sz< -32767. || sz>32767.) return false;
            steering={int(sx),int(sy),int(sz)};
            distance=std::sqrt(squared(at,steering));
            if (distance<1.e-9) return false;
        }
        if (!preflight && !locked && volatility>0.) {
            const double ox=double(steering.x)-at.x,oy=double(steering.y)-at.y,oz=double(steering.z)-at.z;
            const double delta=std::sqrt(ox*ox+oy*oy+oz*oz);
            const double wave=(std::max)(0.,delta-2.*speed);
            if (wave>1.e-10 && delta>1.e-10) {
                const double sign=((uint32_t(e.instance)+uint32_t(e.tick/volatilityPeriod))&1) ? 1.:-1.;
                const double factor=sign*volatility*wave/delta/256.;
                const double nx=steering.x-oy*factor,ny=steering.y+ox*factor,nz=steering.z+oz*factor;
                if (nx<0. || ny<0. || nx>INT_MAX-32767. || ny>INT_MAX-32767. || nz< -32767. || nz>32767.) return false;
                steering={int(nx),int(ny),int(nz)};
                distance=std::sqrt(squared(at,steering));
                if (distance<1.e-9) return false;
            }
        }
        bool terrainSteering=false;
        int cruiseHeight=live.data.chase;
        bool cruiseFinished=!replaced && (live.data.flags&8)!=0;
        if (!preflight && (collision || (cruise && !cruiseFinished))) {
            int ground=-32767;
            if ((collision || alongLevel) && !terrainHeight(e,ops,ground)) return false;
            const double hx=double(steering.x)-at.x,hy=double(steering.y)-at.y;
            const double horizontal=std::sqrt(hx*hx+hy*hy);
            const bool avoid=collision && at.z<ground;
            if (cruise && !cruiseFinished && !avoid && horizontal<=cruiseRange) cruiseFinished=true;
            if (avoid || (cruise && !cruiseFinished)) {
                terrainSteering=true;
                int desired=cruiseAltitude+p.source.z;
                if (alongLevel && turn>1.e-10) {
                    desired=cruiseAltitude+ground;
                    if (cruiseHeight && std::abs(cruiseHeight-32768-desired)<cruiseAltitude/2)
                        desired=cruiseHeight-32768;
                    else {
                        if (desired< -32767 || desired>32767) return false;
                        cruiseHeight=desired+32768;
                    }
                }
                steering.z=avoid ? ground:(desired+at.z)/2;
                if (horizontal>1.e-10) {
                    steering.x=at.x+int(hx*previousSpeed/horizontal);
                    steering.y=at.y+int(hy*previousSpeed/horizontal);
                }
                distance=std::sqrt(squared(at,steering));
                if (!valid(steering) || distance<1.e-9) return false;
            }
        }
        x/=length;y/=length;z/=length;
        // A launch below one lepton can truncate to the zero vector.
        const double ax=distance ? (steering.x-at.x)/distance : x;
        const double ay=distance ? (steering.y-at.y)/distance : y;
        const double az=distance ? (steering.z-at.z)/distance : z;
        const double dot=std::clamp(ax*x+ay*y+az*z,-1.,1.);
        const double angle=std::acos(dot),allowed=turn*(std::numbers::pi/180.);
        if (suicideTurn && !terrainSteering && angle>allowed && dot<=0. && (live.data.flags&6)) {
            out.value=YR_B_END_SEGMENT;out.dx=at.x;out.dy=at.y;out.count=uint32_t(at.z);
            out.vx=out.vy=out.vz=0.;return true;
        }
        if (angle<=allowed) {x=ax;y=ay;z=az;}
        else if (allowed>0.) {
            const double sine=std::sqrt((std::max)(0.,1.-dot*dot));
            if (sine>1.e-9) {
                const double blend=std::sin(allowed)/sine,retain=std::cos(allowed)-dot*blend;
                x=x*retain+ax*blend;y=y*retain+ay*blend;z=z*retain+az*blend;
            }
        }
        // The look-ahead and cruise waypoints are not impact locations.
        const bool close=dot>0 && rate>aimDistance;
        if (close) rate=aimDistance;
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
        live.proposed=live.data;live.proposed.remaining-=int(rate);live.proposed.aim=aim;
        live.proposed.preaim=(std::max)(0.,live.data.preaim-rate);
        live.proposed.chase=cruiseHeight;
        if (cruiseFinished) live.proposed.flags|=8;
        else live.proposed.flags&=~8;
        if (angle<=allowed && !preflight) live.proposed.flags|=2;
        live.proposed.flags=(live.proposed.flags&~4) | (dot>0. ? 4:0);live.tick=e.tick;
        live.vx=x;live.vy=y;live.vz=z;
        return true;
    }
};
}
