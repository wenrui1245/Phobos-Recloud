// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "yrpp_a_refs_api.h"
#include "scale_runtime.h"
#include <array>
#include <cmath>
#include <bit>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <unordered_map>

namespace PhobosSimulation {
struct PostHit {
    using Ref=YR_TechnoRefV1;
    using House=YR_BHouseV1;
    using Point=YR_BPointV1;
    struct Rule {
        PhobosScale::Hit filter{};
        std::string weapon;
        int duration{},range{},speed{},pull{},rate{};
        double slope{};
        bool invoker{},receive{};
    };
    struct Mark {
        YR_SavedActorV1 victim,invoker;
        YR_SavedHouseV1 credit;
        int32_t warhead,weapon,start,end,bySource,reserved;
    };
    struct Path {
        YR_SavedActorV1 victim;
        YR_SavedHouseV1 owner;
        int32_t warhead,arc,age,frames,start,last,height;
        Point from,to,current;
    };
    struct Header {uint32_t version,marks,paths,unused[5];};
    static_assert(sizeof(Mark)==48 && sizeof(Path)==80 && sizeof(Header)==32);
    static constexpr unsigned cap=1024,bytes=sizeof(Header)+cap*(sizeof(Mark)+sizeof(Path));
    static_assert(bytes==131104);
    struct Tag {Mark row;Ref actor,invoker;};
    struct Shift {Path row;Ref actor;YR_BDisplaceV1 proposal{};};
    using Links=std::set<std::pair<int,int>>;
    struct Book {
        std::map<int,Tag> marks;
        std::map<int,Shift> paths;
        Links expiry,bySource,inactive;
        uint64_t digest{},generation{};
        unsigned proposed{};
        template<class T> static uint64_t hash(const T& row) {
            uint64_t h=14695981039346656037ull^sizeof(row);
            for (auto v:std::bit_cast<std::array<uint32_t,sizeof(row)/4>>(row)) h=(h^v)*1099511628211ull;
            return h;
        }
        void dropMark(int id) noexcept {
            const auto it=marks.find(id);
            if (it==marks.end()) return;
            const auto& m=it->second.row;
            if (m.end>=0) expiry.erase({m.end,id});
            if (m.invoker.id) bySource.erase({m.invoker.id,id});
            digest^=hash(m);marks.erase(it);
        }
        void mark(const Tag& t) {
            const auto& m=t.row;
            const auto id=m.victim.id;
            auto pos=marks.lower_bound(id);
            const bool replacing=pos!=marks.end() && pos->first==id;
            if (!replacing && marks.size()>=cap) return;
            const int oldEnd=replacing ? pos->second.row.end:-1;
            const int oldSource=replacing ? pos->second.row.invoker.id:0;
            const bool addDeadline=oldEnd<0 && m.end>=0;
            const bool addSource=!oldSource && m.invoker.id;
            // Stage newly required links first. A failed allocation must
            // leave the existing credit, deadline and digest untouched.
            if (addDeadline) expiry.emplace(m.end,id);
            try {
                if (addSource) bySource.emplace(m.invoker.id,id);
                if (!replacing) marks.emplace_hint(pos,id,t);
            } catch (...) {
                if (addDeadline) expiry.erase({m.end,id});
                if (addSource) bySource.erase({m.invoker.id,id});
                throw;
            }
            if (replacing) {
                // Links are unique by victim. Move an existing set node
                // when the source or due tick changes, without allocating.
                auto update=[id](Links& links,int prior,int next,bool keep) {
                    if (prior==next) return;
                    auto node=links.extract({prior,id});
                    if (keep) {
                        node.value().first=next;
                        links.insert(std::move(node));
                    }
                };
                if (oldEnd>=0) update(expiry,oldEnd,m.end,m.end>=0);
                if (oldSource) update(bySource,oldSource,m.invoker.id,m.invoker.id!=0);
                digest^=hash(pos->second.row);
                pos->second=t;
            }
            generation=t.actor.generation;digest^=hash(m);
        }
        void dropPath(int id) noexcept {
            const auto it=paths.find(id);
            if (it==paths.end()) return;
            const auto& p=it->second.row;
            inactive.erase({p.last,id});
            if (it->second.proposal.struct_size) --proposed;
            digest^=hash(p);paths.erase(it);
        }
        void path(const Shift& t) {
            const auto& p=t.row;
            const auto id=p.victim.id;
            if (paths.size()>=cap || paths.contains(id)) return;
            inactive.emplace(p.last,id);
            try {paths.emplace(id,t);} catch (...) {inactive.erase({p.last,id});throw;}
            generation=t.actor.generation;digest^=hash(p);
        }
        void retire(int id) noexcept {
            if (!paths.empty()) dropPath(id);
            if (marks.empty()) return;
            dropMark(id);
            // Only the retired invoker's outgoing edges lose unit credit.
            auto i=bySource.lower_bound({id,0});
            while (i!=bySource.end() && i->first==id) {
                auto& t=marks.find(i->second)->second;
                digest^=hash(t.row);t.row.invoker={};t.invoker={};digest^=hash(t.row);
                i=bySource.erase(i);
            }
        }
        void tick(int now) noexcept {
            while (!expiry.empty() && expiry.begin()->first<=now) dropMark(expiry.begin()->second);
            // One missed locomotion update is tolerated for the impact frame.
            while (!inactive.empty() && int64_t(inactive.begin()->first)+1<now)
                dropPath(inactive.begin()->second);
        }
        void clear() noexcept {
            marks.clear();paths.clear();expiry.clear();bySource.clear();inactive.clear();
            digest=generation=proposed=0;
        }
    } book;
    const YR_ReferencesV1* refs{};
    uint64_t loadout{},move{},result{};
    std::unordered_map<int,Rule> rules;
    std::unordered_map<std::string,int> weapons;
    // Type binding may follow Restore. Only an explicit session clear or
    // failed restore invalidates the live marks and paths as a group.
    void resetRules() {rules.clear();weapons.clear();}
    void reset() {resetRules();book.clear();}
    static bool valid(Point p) {return unsigned(p.x)<8388608 && unsigned(p.y)<8388608 && p.z>=-32768 && p.z<=8388608;}
    static bool same(Point a,Point b) {return a.x==b.x && a.y==b.y && a.z==b.z;}
    static bool same(Ref a,Ref b) {
        return a.generation==b.generation && a.registration==b.registration && a.id==b.id && a.kind==b.kind;
    }
    static bool belongs(YR_SavedHouseV1 h,House live,uint64_t gen) {
        return h.slot>=0 && h.id>=0 && h.slot==live.slot && h.id==live.id && live.generation==gen;
    }
    int weapon(const Rule& rule) const {
        const auto i=weapons.find(rule.weapon);
        return i==weapons.end() ? -1:i->second;
    }
    bool valid(const Mark& m,bool bound=true) const {
        // Preflight can precede map binding. Restore, save and consumption require the exact rule.
        if (!loadout || m.reserved || m.start<0 || m.victim.id<=0 || unsigned(m.victim.kind)>3 ||
            m.warhead<0 || m.weapon<0 || unsigned(m.bySource)>1 || (m.end!=-1 && m.end<=m.start)) return false;
        if (bound) {
            const auto i=rules.find(m.warhead);
            if (i==rules.end() || m.weapon!=weapon(i->second) || m.bySource!=int(i->second.invoker)) return false;
            const int duration=i->second.duration;
            if (!duration || (duration<0 ? m.end!=-1:int64_t(m.start)+duration!=m.end)) return false;
        }
        if (m.invoker.id<0 || unsigned(m.invoker.kind)>3 || (!m.invoker.id && m.invoker.kind)) return false;
        if (m.credit.slot<0) return m.credit.slot==-1 && m.credit.id==-1 && !m.invoker.id;
        return m.bySource && m.credit.id>=0;
    }
    bool valid(const Path& p) const {
        const auto i=rules.find(p.warhead);
        if (!move || !result || i==rules.end() || p.victim.id<=0 || unsigned(p.victim.kind)>=YR_TECHNO_BUILDING ||
            p.owner.slot<0 || p.owner.id<0 || unsigned(p.arc)>1 || p.age<0 || p.frames<=p.age ||
            p.frames>8388608 || p.start<0 || p.last<p.start-1 || p.height<0 || p.height>8388608 ||
            !valid(p.from) || !valid(p.to) || !valid(p.current) || (p.age==0 && !same(p.from,p.current))) return false;
        const auto& c=i->second;
        const int speed=p.arc ? c.speed:c.rate;
        const int range=p.arc ? c.range:c.pull;
        if (range<=0 || speed<=0 || (p.arc && p.frames<2)) return false;
        const double d=std::hypot(double(p.from.x-p.to.x),double(p.from.y-p.to.y));
        return d>0 && d<=range+363 && p.frames==int(std::ceil(d/speed));
    }
    bool save(uint8_t* data,const YR_ModulesV1& m) const noexcept {
        if (!data || book.proposed) return false;
        auto actor=[&](const Ref& ref,YR_SavedActorV1 key) {
            YR_SavedActorV1 value{};
            return m.persist && m.persist(&ref,&value)==1 && value.id==key.id && value.kind==key.kind;
        };
        auto house=[&](YR_SavedHouseV1 key) {
            YR_SavedHouseV1 value{};
            return refs && refs->save_house({book.generation,key.slot,key.id},&value)==1 &&
                value.slot==key.slot && value.id==key.id;
        };
        const Header h{1,uint32_t(book.marks.size()),uint32_t(book.paths.size())};
        std::memcpy(data,&h,sizeof(h));data+=sizeof(h);
        for (const auto& [id,t]:book.marks) {
            const auto& r=t.row;
            if (!valid(r) || !actor(t.actor,r.victim) || (r.invoker.id && !actor(t.invoker,r.invoker)) ||
                (r.credit.slot>=0 && !house(r.credit))) return false;
            std::memcpy(data,&r,sizeof(r));data+=sizeof(r);
        }
        const auto tail=(cap-h.marks)*sizeof(Mark);
        std::memset(data,0,tail);data+=tail;
        for (const auto& [id,t]:book.paths) {
            const auto& r=t.row;
            if (!valid(r) || !actor(t.actor,r.victim) || !house(r.owner)) return false;
            std::memcpy(data,&r,sizeof(r));data+=sizeof(r);
        }
        std::memset(data,0,(cap-h.paths)*sizeof(Path));
        return true;
    }
    bool read(const uint8_t* data,Book* out=nullptr,YR_RebindActorV1 bind=nullptr) const noexcept try {
        if (!data) return false;
        const auto end=data+bytes;
        Header h{};std::memcpy(&h,data,sizeof(h));data+=sizeof(h);
        if (h.version!=1 || h.marks>cap || h.paths>cap || h.unused[0] || h.unused[1] ||
            h.unused[2] || h.unused[3] || h.unused[4]) return false;
        auto actor=[&](YR_SavedActorV1 key,Ref& ref) {
            if (!bind || bind(key,&ref)!=1 || ref.id!=key.id || ref.kind!=key.kind ||
                !ref.generation || !ref.registration || (out->generation && out->generation!=ref.generation)) return false;
            out->generation=ref.generation;return true;
        };
        auto house=[&](YR_SavedHouseV1 key) {
            YR_WorldHouseV1 v{};
            return refs && refs->bind_house(&key,&v)==1 && v.slot==key.slot && v.id==key.id && v.generation==out->generation;
        };
        int last=0;
        for (unsigned j=0;j<h.marks;++j) {
            Tag t{};
            auto& r=t.row;std::memcpy(&r,data,sizeof(r));data+=sizeof(r);
            if (r.victim.id<=last || !valid(r,out!=nullptr)) return false;
            last=r.victim.id;
            if (!out) continue;
            if (!actor(r.victim,t.actor) || (r.invoker.id && !actor(r.invoker,t.invoker)) ||
                (r.credit.slot>=0 && !house(r.credit))) return false;
            out->mark(t);
        }
        while (data<end-cap*sizeof(Path)) if (*data++) return false;
        last=0;
        for (unsigned j=0;j<h.paths;++j) {
            Shift t{};
            auto& p=t.row;std::memcpy(&p,data,sizeof(p));data+=sizeof(p);
            if (p.victim.id<=last || !valid(p)) return false;
            last=p.victim.id;
            if (!out) continue;
            if (!actor(p.victim,t.actor) || !house(p.owner)) return false;
            out->path(t);
        }
        while (data<end) if (*data++) return false;
        return true;
    } catch (...) {return false;}
    bool restore(const uint8_t* data,YR_RebindActorV1 bind) noexcept try {
        book.clear();
        Book tmp;
        if (!read(data,&tmp,bind)) return false;
        book=std::move(tmp);return true;
    } catch (...) {book.clear();return false;}
};
}
