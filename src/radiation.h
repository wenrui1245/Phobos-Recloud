// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_refs_api.h"
#include "yrpp_b_api.h"
#include <algorithm>
#include <array>
#include <bit>
#include <climits>
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <vector>
#include <unordered_map>
#include <string>

namespace PhobosSimulation {
struct Radiation {
    struct Profile {
        std::string warhead="RadSite";
        int ordinal=-1;
        int duration=1,delay=16,building=0,cap=-1,maximum=500,decay=90,fade=90;
        int32_t color[3]{0,255,0};
        double factor=.2,light=.1,tint=1.;
        bool owner{},invoker{},detonate{},full=true;
        bool operator==(const Profile&) const = default;
        bool enhanced() const {return owner || invoker || detonate || building;}
        bool valid() const {
            return duration>0 && delay>0 && building>=0 && maximum>0 && decay>0 && fade>0 &&
                maximum<=INT_MAX/duration && factor>=0 && factor<=double(INT_MAX)/maximum &&
                light>=0 && light<=1.e6 && tint>=0 && tint<=1.e6 && !warhead.empty();
        }
    };
    // Only stable IDs and simulation values go on disk. Local registrations,
    // tile footprints, light accumulators and the wake queue are derived.
    struct Row {
        int32_t serial,type,x,y,radius,start,level,expires;
        YR_SavedHouseV1 owner;
        YR_SavedActorV1 source;
        int32_t warhead,projectile,last,reserved;
    };
    struct Header {uint32_t version,count;int32_t serial,reserved;};
    static_assert(sizeof(Header)==16 && sizeof(Row)==64);
    static constexpr unsigned capacity=256,bytes=sizeof(Header)+capacity*sizeof(Row);
    static constexpr int radiusLimit=32;
    // Damage uses the terrain height. Native cell lighting uses horizontal
    // distance. Keep both in the original 8-byte footprint record.
    struct Tile {unsigned key; uint16_t distance,lightWeight;};
    static_assert(radiusLimit*256<=UINT16_MAX && sizeof(Tile)==8);
    struct Glow {
        int ambient{},red{},green{},blue{};
        bool operator==(const Glow&) const = default;
    };
    struct Site {
        Row row{};
        YR_TechnoRefV1 actor{};
        std::vector<Tile> tiles;
        Glow glow{};
        bool mapped{};
    };
    struct Contribution {unsigned key; int type,level,serial;};
    using Index=std::multimap<int,int>;
    struct Book {
        int serial{};
        uint64_t generation{},digest{};
        std::map<int,Site> live;
        std::set<std::pair<int,int>> wake;
        Index centers,sources;
        std::unordered_map<unsigned,YR_BFieldLightV1> lights;
    } book;
    std::vector<Profile> types;
    std::unordered_map<std::string,int> byName;
    int defaultBullet=-1;
    struct Weapon {int type,deploySpread;};
    std::unordered_map<int,Weapon> weapons;
    std::vector<Contribution> work;
    std::vector<YR_BMemberV1> crowded;
    std::unordered_map<uint64_t,int> hits;
    uint64_t emit{},query{},light{};
    const YR_ReferencesV1* refs{};
    YR_BFieldLightV1 delta{};
    bool busy{},rebuild{};
    void clear() noexcept {
        book.live.clear();book.centers.clear();book.sources.clear();book.wake.clear();book.lights.clear();
        book.serial=0;book.generation=book.digest=0;rebuild=false;
        work.clear();hits.clear();crowded.clear();
    }
    void beginRules() noexcept {
        defaultBullet=-1;byName.clear();weapons.clear();
        if (book.live.empty()) types.clear();
    }
    void reset() noexcept {clear();beginRules();}
    static bool available(const YR_BOperationsV1* ops,const YR_ReferencesV1* v) {
        return ops && ops->struct_size>=offsetof(YR_BOperationsV1,refresh_light)+sizeof(ops->refresh_light)
            && ops->asset && ops->surface && ops->members && ops->field_hit && ops->refresh_light &&
            v && v->struct_size>=offsetof(YR_ReferencesV1,bind_house)+sizeof(v->bind_house)
            && v->save_house && v->bind_house;
    }
    static uint64_t hash(const Row& r) {
        uint64_t h=14695981039346656037ull;
        for (auto v:std::bit_cast<std::array<uint32_t,16>>(r)) h=(h^v)*1099511628211ull;
        return h;
    }
    uint64_t word() const {return book.digest ^ uint64_t(book.serial)*0x9e3779b185ebca87ull;}
    static int cell(int x,int y) {return y*32768+x;}
    static YR_BPointV1 point(unsigned k) {return {int(k%32768)*256+128,int(k/32768)*256+128,0};}
    static int remaining(const Row& r,int now) {
        return now<r.start || now>=r.expires ? 0 : int(int64_t(r.level)*(r.expires-now)/(r.expires-r.start));
    }
    static int due(const Row& r,const Profile& p) {
        if (r.last<r.start) return r.start;
        int64_t next=r.expires;
        auto interval=[&](int step,int base) {
            if (step>0) next=(std::min)(next,int64_t(r.last)+step-(r.last-base)%step);
        };
        interval(p.delay,0);interval(p.building,0);
        if (p.light>0 || p.tint>0) interval(p.fade,r.start);
        return int(next);
    }
    static void eraseLink(Index& index,int id,int serial) {
        auto [it,end]=index.equal_range(id);
        while (it!=end && it->second!=serial) ++it;
        if (it!=end) index.erase(it);
    }
    void retire(int id) noexcept {
        if (book.sources.empty()) return;
        auto [it,end]=book.sources.equal_range(id);
        while (it!=end) {
            auto& site=book.live.find(it->second)->second;
            book.digest^=hash(site.row);
            site.actor={};site.row.source={};
            book.digest^=hash(site.row);
            it=book.sources.erase(it);
        }
    }
    static void insert(Book& b,Site&& site,const Profile& p) {
        const Row r=site.row;
        if (!b.live.emplace(r.serial,std::move(site)).second) return;
        try {
            b.centers.emplace(cell(r.x,r.y),r.serial);
            if (r.source.id) b.sources.emplace(r.source.id,r.serial);
            b.wake.emplace(due(r,p),r.serial);
        } catch (...) {
            eraseLink(b.centers,cell(r.x,r.y),r.serial);
            if (r.source.id) eraseLink(b.sources,r.source.id,r.serial);
            b.live.erase(r.serial);throw;
        }
        b.digest^=hash(r);
    }
    bool emitSite(const YR_BEventV1& e,int type,int wh,int projectile) {
        const auto& f=e.data.field;
        if (busy || unsigned(type)>=types.size() || e.tick<0 || wh<0 || f.level<=0 ||
            !f.generation || (book.generation && book.generation!=f.generation) ||
            unsigned(f.radius)>radiusLimit || unsigned(e.position.x)>=32768*256 ||
            unsigned(e.position.y)>=32768*256) return false;
        const auto& p=types[type];
        if (wh!=p.ordinal || !p.valid() || (p.full && p.detonate ? projectile<0 || projectile!=defaultBullet : projectile!=-1)) return false;
        const int x=e.position.x/256,y=e.position.y/256;
        YR_SavedHouseV1 house{-1,-1};
        YR_TechnoRefV1 actor{};
        if ((p.owner || p.invoker) && e.owner.generation && e.owner.id>=0 && e.owner.slot>=0) {
            if (e.owner.generation!=f.generation) return false;
            house={e.owner.slot,e.owner.id};
            if (p.invoker && e.actor.registration) {
                if (e.actor.generation!=f.generation || e.actor.id<=0 || unsigned(e.actor.kind)>3) return false;
                actor=e.actor;
            }
        }
        auto [i,end]=book.centers.equal_range(cell(x,y));
        for (;i!=end;++i) {
            auto& site=book.live.at(i->second);
            auto& r=site.row;
            if (r.type!=type || r.radius!=f.radius || e.tick>=r.expires ||
                (site.actor.registration && actor.registration && site.actor.registration!=actor.registration)) continue;
            if (e.tick<r.start || e.tick<r.last || r.warhead!=wh || r.projectile!=projectile) return false;
            const int current=remaining(r,e.tick);
            const int level=current+(std::min)(f.level,p.maximum-current);
            if (e.tick>INT_MAX-level*p.duration) return false;
            auto node=book.wake.extract({due(r,p),r.serial});
            if (node.empty()) return false;
            book.digest^=hash(r);
            r.start=e.tick;r.last=e.tick-1;r.level=level;r.expires=e.tick+level*p.duration;
            book.digest^=hash(r);
            node.value().first=e.tick;book.wake.insert(std::move(node));
            return true;
        }
        if (book.live.size()>=capacity || book.serial==INT_MAX) return false;
        const int level=(std::min)(p.maximum,f.level);
        if (e.tick>INT_MAX-level*p.duration) return false;
        Site site;
        site.row={book.serial+1,type,x,y,f.radius,e.tick,level,e.tick+level*p.duration,
            house,{actor.id,actor.kind},wh,projectile,e.tick-1,0};
        site.actor=actor;
        insert(book,std::move(site),p);
        ++book.serial;book.generation=f.generation;
        return true;
    }
    int levelAt(int x,int y,int type,int radius,int frame) const {
        auto [it,end]=book.centers.equal_range(cell(x,y));
        for (;it!=end;++it) {
            const auto& r=book.live.at(it->second).row;
            if (r.type==type && r.radius==radius && frame<r.expires) return remaining(r,frame);
        }
        return -1;
    }
    bool validRow(const Row& r) const {
        if (r.serial<=0 || unsigned(r.type)>=types.size() || unsigned(r.x)>=32768 || unsigned(r.y)>=32768 ||
            unsigned(r.radius)>radiusLimit || r.start<0 || r.level<=0 || r.last<r.start-1 || r.last>=r.expires ||
            r.reserved || r.warhead<0 || r.source.id<0 || unsigned(r.source.kind)>3 ||
            (!r.source.id && r.source.kind) || (r.owner.slot<0 ? r.owner.slot!=-1 || r.owner.id!=-1 : r.owner.id<0)) return false;
        const auto& p=types[r.type];
        return r.warhead==p.ordinal && p.valid() && r.level<=p.maximum && int64_t(r.start)+int64_t(p.duration)*r.level==r.expires &&
            (p.detonate && p.full ? r.projectile>=0 && r.projectile==defaultBullet : r.projectile==-1) &&
            (!r.source.id || (p.invoker && r.owner.slot>=0)) && (r.owner.slot<0 || p.owner || p.invoker);
    }
    bool save(uint8_t* dst,const YR_ModulesV1& m) const noexcept {
        if (!dst || busy) return false;
        Header h{1,uint32_t(book.live.size()),book.serial,0};
        std::memcpy(dst,&h,sizeof(h));dst+=sizeof(h);
        for (const auto& [serial,site]:book.live) {
            const auto& r=site.row;
            if (r.source.id) {
                YR_SavedActorV1 key{};
                if (!m.persist || m.persist(&site.actor,&key)!=1 ||
                    key.id!=r.source.id || key.kind!=r.source.kind) return false;
            }
            if (r.owner.slot>=0) {
                YR_SavedHouseV1 owner{};
                if (!refs || refs->struct_size<sizeof(*refs) || !refs->save_house ||
                    refs->save_house({book.generation,r.owner.slot,r.owner.id},&owner)!=1 ||
                    owner.slot!=r.owner.slot || owner.id!=r.owner.id) return false;
            }
            std::memcpy(dst,&r,sizeof(r));dst+=sizeof(r);
        }
        std::memset(dst,0,(capacity-h.count)*sizeof(Row));
        return true;
    }
    bool read(const uint8_t* data,Book* out=nullptr,YR_RebindActorV1 bind=nullptr) const noexcept try {
        if (!data) return false;
        const auto* end=data+bytes;
        Header h;std::memcpy(&h,data,sizeof(h));data+=sizeof(h);
        if (h.version!=1 || h.count>capacity || h.serial<0 || (!h.count && h.serial) || h.reserved) return false;
        if (h.count && !emit) return false;
        int previous=0;
        for (unsigned j=0;j<h.count;++j) {
            Site site;
            auto& r=site.row;std::memcpy(&r,data,sizeof(r));data+=sizeof(r);
            if (r.serial<=previous || r.serial>h.serial || !validRow(r)) return false;
            previous=r.serial;
            if (!out) continue;
            if (r.owner.slot>=0) {
                YR_WorldHouseV1 owner{};
                if (!refs || refs->struct_size<sizeof(*refs) || !refs->bind_house ||
                    refs->bind_house(&r.owner,&owner)!=1 || owner.slot!=r.owner.slot || owner.id!=r.owner.id ||
                    !owner.generation || (out->generation && out->generation!=owner.generation)) return false;
                out->generation=owner.generation;
            }
            if (r.source.id && (!bind || bind(r.source,&site.actor)!=1 || !site.actor.registration ||
                site.actor.generation!=out->generation || site.actor.id!=r.source.id ||
                site.actor.kind!=r.source.kind)) return false;
            const auto& profile=types[r.type];
            insert(*out,std::move(site),profile);
        }
        while (data<end) if (*data++) return false;
        if (out) out->serial=h.serial;
        return true;
    } catch (...) {return false;}
    bool restore(const uint8_t* data,YR_RebindActorV1 bind) noexcept try {
        clear();
        if (!data) return false;
        Book next;
        if (!read(data,&next,bind)) return false;
        book=std::move(next);rebuild=!book.live.empty();
        return true;
    } catch (...) {clear();return false;}
    // Build the disk once per emission site (or once after restore).
    // Only the public surface query supplies height and map-edge validity.
    bool map(Site& site,const YR_BOperationsV1& ops) {
        if (site.mapped) return true;
        const auto& r=site.row;
        auto height=[&](unsigned key,int& z) {
            YR_BSurfaceV1 v{sizeof(v)};
            if (ops.surface(book.generation,point(key),&v)!=1 || v.struct_size<sizeof(v)) return false;
            z=v.height;return true;
        };
        int center;
        if (!height(cell(r.x,r.y),center)) return false;
        site.tiles.clear();
        const int radius=r.radius;
        site.tiles.reserve(1+4*radius*(radius+1));
        for (int dy=-radius;dy<=radius;++dy) for (int dx=-radius;dx<=radius;++dx) {
            if (unsigned(r.x+dx)>=32768 || unsigned(r.y+dy)>=32768) continue;
            const int d2=dx*dx+dy*dy;
            if (d2 && d2>=radius*radius) continue;
            const unsigned key=cell(r.x+dx,r.y+dy);
            int z=center;
            if (d2 && !height(key,z)) continue;
            const double dz=double(z)-center;
            const int range=radius*256;
            const int horizontal=int(std::sqrt(double(d2)*65536));
            const int weight=range ? 1000*(range-horizontal)/range : 1000;
            // Saturate the dose distance at the rim, where damage is zero.
            // Steep terrain still receives the two-dimensional light.
            const int dist=dz==0 ? horizontal : std::abs(dz)>=range ? range :
                (std::min)(range,int(std::sqrt(double(d2)*65536+dz*dz)));
            site.tiles.push_back({key,uint16_t(dist),uint16_t(weight)});
        }
        site.mapped=true;return true;
    }
    static Glow glowAt(const Row& r,const Profile& p,int frame) {
        if (frame>=r.expires || frame<r.start) return {};
        // RadSiteClass::Activate / DecreaseLight: the level drives brightness
        // only. RGB starts at RadColor * RadTintFactor and decays with time
        // left at the most recent light tick, including after save/restore.
        const int span=r.expires-r.start;
        const int tick=(frame-r.start)/p.fade;
        const int left=span-tick*p.fade;
        const int start=int((std::min)(2000.,p.light*r.level));
        const int steps=(std::max)(1,span/p.fade);
        auto tint=[&](int c) {
            const int channel=int((std::min)(2000.,(1000*c/255)*p.tint));
            return int(int64_t(channel)*left/span);
        };
        return {(std::max)(0,start-tick*(start/steps)),tint(p.color[0]),tint(p.color[1]),tint(p.color[2])};
    }
    void updateLight(Site& site,Glow value,const YR_BOperationsV1& ops,uint64_t token) {
        const auto old=site.glow;
        if (old==value) return;
        // The tile footprint and the wake schedule are simulation state.
        // Keep them identical. Only local colour deltas are optional.
        if (!light) {site.glow=value;return;}
        for (const auto& tile:site.tiles) {
            // Difference of rounded contributions, not rounded difference.
            // An emitter can refresh before its previous tint has faded.
            const auto diff=[w=tile.lightWeight](int now,int prior) {return now*w/1000-prior*w/1000;};
            const int a=diff(value.ambient,old.ambient),r=diff(value.red,old.red);
            const int g=diff(value.green,old.green),b=diff(value.blue,old.blue);
            if (!(a||r||g||b)) continue;
            auto& d=book.lights[tile.key];
            d.struct_size=sizeof(d);
            d.ambient+=a;d.red+=r;d.green+=g;d.blue+=b;
            if (!(d.ambient||d.red||d.green||d.blue)) book.lights.erase(tile.key);
            ops.refresh_light(token,book.generation,tile.key%32768,tile.key/32768);
        }
        site.glow=value;
    }
    bool lightAt(int x,int y,YR_BReplyV1& out) {
        auto it=book.lights.find(cell(x,y));
        if (it==book.lights.end()) return false;
        delta=it->second;
        delta.ambient=(std::min)(2000,delta.ambient);
        delta.red=(std::min)(2000,delta.red);
        delta.green=(std::min)(2000,delta.green);
        delta.blue=(std::min)(2000,delta.blue);
        out.value=1;out.field_light=&delta;return true;
    }
    // One local occupancy snapshot per due tile/deck. Reuse it for all
    // overlapping sites, with host-side membership revalidation per hit.
    void apply(size_t first,size_t end,int deck,int frame,const YR_BOperationsV1& ops,uint64_t token) {
        YR_BMemberV1 small[8]{};
        auto* list=small;
        const auto pos=point(work[first].key);
        const int n=ops.members(book.generation,pos,deck,list,8,sizeof(*list));
        if (n<=0 || n>65536) return;
        if (n>8) {
            crowded.resize(n);list=crowded.data();
            if (ops.members(book.generation,pos,deck,list,n,sizeof(*list))!=n) return;
        }
        for (int k=0;k<n;++k) {
            const auto& m=list[k];
            if (m.airborne || m.immune_to_radiation || m.ref.generation!=book.generation ||
                !m.ref.registration || m.owner.generation!=book.generation) continue;
            int type=-1,left=0;
            for (size_t i=first;i<end;++i) {
                const auto& c=work[i];
                const auto& p=types[c.type];
                if (type!=c.type) {
                    type=c.type;
                    const int step=m.building ? p.building : p.delay;
                    left=step && frame%step==0 ? p.maximum : 0;
                }
                if (!left) continue;
                const auto& site=book.live.at(c.serial);
                const auto& r=site.row;
                int* count=nullptr;
                if (m.building && p.cap>0) {
                    count=&hits[(uint64_t(c.serial)<<32)|uint32_t(m.ref.id)];
                    if (*count>=p.cap) continue;
                }
                const int units=(std::min)(c.level,left);
                const int damage=int(units*p.factor);
                left-=units;
                if (!damage) continue;
                YR_BFieldHitV1 hit{sizeof(hit)};
                hit.action=p.detonate ? (p.full ? YR_B_FULL_WARHEAD : YR_B_SPLASH) : YR_B_DIRECT;
                hit.owner={r.owner.slot,r.owner.id,book.generation};
                hit.source=site.actor;hit.target=m.ref;hit.expected=m.owner;
                hit.tile=pos;hit.deck=deck;hit.warhead=r.warhead;hit.projectile=r.projectile;hit.damage=damage;
                int result=0;
                const int status=ops.field_hit(token,&hit,&result);
                if (status==YR_SIM_SAMPLED && count) ++*count;
                if (status==YR_SIM_EXPIRED) break;
            }
        }
    }
    void tick(int frame,const YR_BOperationsV1& ops,uint64_t token,uint64_t generation) {
        if (busy || !generation || frame<0 || book.live.empty()) return;
        if (book.generation && generation!=book.generation) {clear();return;}
        book.generation=generation;
        struct Guard {bool& flag; ~Guard(){flag=false;}} guard{busy};
        busy=true;
        if (rebuild) {
            for (auto& [id,site]:book.live) {
                const auto& p=types[site.row.type];
                updateLightIfMapped(site,p,frame,ops,token);
            }
            rebuild=false;
        }
        if (book.wake.empty() || book.wake.begin()->first>frame) return;
        work.clear();hits.clear();
        while (!book.wake.empty() && book.wake.begin()->first<=frame) {
            const auto serial=book.wake.begin()->second;
            auto& site=book.live.at(serial);
            auto& r=site.row;
            const auto& p=types[r.type];
            updateLightIfMapped(site,p,frame,ops,token);
            if (frame>=r.expires) {
                book.digest^=hash(r);
                eraseLink(book.centers,cell(r.x,r.y),serial);
                if (r.source.id) eraseLink(book.sources,r.source.id,serial);
                book.wake.erase(book.wake.begin());book.live.erase(serial);
                continue;
            }
            if ((frame%p.delay==0 || (p.building && frame%p.building==0)) && map(site,ops)) {
                const int span=r.expires-r.start;
                const int steps=(std::max)(1,span/p.decay);
                const int left=frame-r.start<p.decay ? steps : (r.expires-frame)/p.decay;
                for (const auto& tile:site.tiles) {
                    const int range=r.radius*256;
                    const double scale=range ? double(range-tile.distance)/range : 1.;
                    const int level=int(scale*r.level/steps*left);
                    if (level>0) work.push_back({tile.key,r.type,level,serial});
                }
            }
            book.digest^=hash(r);r.last=frame;book.digest^=hash(r);
            auto node=book.wake.extract(book.wake.begin());
            node.value().first=due(r,p);book.wake.insert(std::move(node));
        }
        if (book.live.empty()) {book.serial=0;book.generation=0;}
        // Overlap caps apply strongest-first within a type; serial breaks
        // ties independently of native addresses and unordered-map layout.
        std::sort(work.begin(),work.end(),[](auto& a,auto& b) {
            if (a.key!=b.key) return a.key<b.key;
            if (a.type!=b.type) return a.type<b.type;
            if (a.level!=b.level) return a.level>b.level;
            return a.serial<b.serial;
        });
        for (size_t i=0;i<work.size();) {
            size_t j=i+1;while (j<work.size() && work[j].key==work[i].key) ++j;
            apply(i,j,0,frame,ops,token);
            apply(i,j,1,frame,ops,token);
            i=j;
        }
    }
    void updateLightIfMapped(Site& site,const Profile& p,int frame,const YR_BOperationsV1& ops,uint64_t token) {
        const auto value=glowAt(site.row,p,frame);
        if (value!=site.glow && map(site,ops)) updateLight(site,value,ops,token);
    }
};
}
