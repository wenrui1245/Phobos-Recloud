// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#include "yrpp_b_api.h"
#include <map>
#include <cstring>

namespace PhobosSimulation {
struct WeaponHistory {
    struct Data {
        int32_t type,slot,owner;
        int32_t weapon=-1,shot=0,fired=0;
        int32_t start=0,duration=0;
        int32_t sequence=-1,next=0,launch=0;
        bool empty() const noexcept {return weapon<0 && !duration && sequence<0;}
    };
    struct Saved {YR_SavedActorV1 actor;Data data;};
    struct Live {YR_TechnoRefV1 actor;Data data;};
    static_assert(sizeof(Saved)==52);
    static constexpr uint32_t magic=0x314B4C43,limit=4096,bytes=8+limit*sizeof(Saved);
    std::map<int,Live> rows;
    uint64_t digest{};
    bool enabled{};
    static uint64_t word(const Live& r) noexcept {
        uint64_t h=0xD32C94AC87C83B63ull;
        const auto mix=[&](int n) {h=(h^uint32_t(n))*0x9e3779b185ebca87ull;h^=h>>29;};
        const auto& d=r.data;
        mix(r.actor.id);mix(r.actor.kind);mix(d.type);mix(d.slot);mix(d.owner);
        mix(d.weapon);mix(d.shot);mix(d.fired);mix(d.start);mix(d.duration);
        mix(d.sequence);mix(d.next);mix(d.launch);
        return h;
    }
    void clear() noexcept {rows.clear();digest=0;}
    void retire(int id) noexcept {
        const auto it=rows.find(id);
        if (it!=rows.end()) {digest^=word(it->second);rows.erase(it);}
    }
    const Data* find(const YR_BEventV1& e,int type) noexcept {
        const auto it=rows.find(e.actor.id);
        if (it==rows.end()) return nullptr;
        const auto& a=it->second.actor;
        const auto& d=it->second.data;
        if (a.generation!=e.actor.generation || a.registration!=e.actor.registration || a.kind!=e.actor.kind)
            return nullptr;
        if (d.owner==e.owner.id && d.slot==e.owner.slot && d.type==type) return &d;
        // The reader validated this live identity. A capture or conversion
        // invalidates the old owner's timeline, including an idle burst.
        digest^=word(it->second);rows.erase(it);
        return nullptr;
    }
    void put(const YR_BEventV1& e,const Data& d) noexcept try {
        if (d.empty()) {retire(e.actor.id);return;}
        auto it=rows.lower_bound(e.actor.id);
        if (it==rows.end() || it->first!=e.actor.id) {
            if (rows.size()>=limit) return;
            it=rows.emplace_hint(it,e.actor.id,Live{e.actor,d});
        } else {
            digest^=word(it->second);
            it->second={e.actor,d};
        }
        digest^=word(it->second);
    } catch (...) {}
    bool save(uint8_t* dst,const YR_ModulesV1& api) const noexcept {
        if (!api.persist || rows.size()>limit || (!enabled && !rows.empty())) return false;
        const auto n=uint32_t(rows.size());
        std::memcpy(dst,&magic,4);std::memcpy(dst+4,&n,4);dst+=8;
        // Only save traverses live rows. Canonical ID order, no sort or host scan.
        for (const auto& [id,row]:rows) {
            Saved v{{},row.data};
            if (api.persist(&row.actor,&v.actor)!=1 || v.actor.id!=id || v.actor.kind!=row.actor.kind) return false;
            std::memcpy(dst,&v,sizeof(v));dst+=sizeof(v);
        }
        std::memset(dst,0,(limit-n)*sizeof(Saved));
        return true;
    }
    static bool read(const uint8_t* src,bool burst,bool timing,WeaponHistory* dst=nullptr,
                     YR_RebindActorV1 bind=nullptr) noexcept try {
        uint32_t tag,n;
        std::memcpy(&tag,src,4);std::memcpy(&n,src+4,4);src+=8;
        if (tag!=magic || n>limit) return false;
        int last=0;
        uint64_t generation=0;
        // The outer Restore clears all sections on any failure. Validate
        // every persisted ID and every reserved byte before accepting a save.
        for (uint32_t i=0;i<n;++i) {
            Saved v{};
            std::memcpy(&v,src,sizeof(v));src+=sizeof(v);
            const auto& d=v.data;
            if (v.actor.id<=last || unsigned(v.actor.kind)>YR_TECHNO_BUILDING ||
                d.empty() || d.type<0 || unsigned(d.slot)>=32 || d.owner<0 ||
                (d.weapon==-1 ? (d.fired || d.shot) : (!burst || d.weapon<0 || d.fired<0 || d.shot<=0)) ||
                (d.duration==0 ? d.start!=0 : (!timing || d.duration<0 || d.start<0)) ||
                (d.sequence==-1 ? (d.next || d.launch) : (!timing || d.sequence<0 || d.next<=0 ||
                    d.launch<=0 || d.launch>=65535 || (v.actor.kind!=YR_TECHNO_INFANTRY && v.actor.kind!=YR_TECHNO_UNIT))))
                return false;
            last=v.actor.id;
            if (!dst) continue;
            Live row{{},d};
            const auto& a=row.actor;
            if (!bind || bind(v.actor,&row.actor)!=1 || a.id!=last || a.kind!=v.actor.kind ||
                !a.registration || !a.generation || (generation && a.generation!=generation)) return false;
            generation=a.generation;
            dst->rows.emplace_hint(dst->rows.end(),last,row);
            dst->digest^=word(row);
        }
        // Padding is raw zero, not a valid row (which has -1 sentinels).
        const auto end=src+(limit-n)*sizeof(Saved);
        while (src<end) if (*src++) return false;
        return true;
    } catch (...) {return false;}
};
}
