// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#include <climits>
#include <cstring>
#include <map>

namespace PhobosSimulation {
// Mix Building/Body.cpp ApplyGrindEffects: each active building has its
// own balance and last fire frame. Never serialize process-local handles.
struct GrindBook {
    struct Row { int32_t id,type,credits,last; };
    struct Item { YR_TechnoRefV1 ref; Row row; };
    struct Header { uint32_t version,count,reserved[2]; };
    static_assert(sizeof(Row)==16 && sizeof(Header)==16);
    static constexpr uint32_t limit=1024,bytes=sizeof(Header)+sizeof(Row)*limit;
    std::map<int,Item> live;
    uint64_t digest{};
    static uint64_t word(const Row& r) noexcept {
        uint64_t v=uint32_t(r.id)*0x9e3779b185ebca87ull+uint32_t(r.type);
        v=(v^(v>>28))*0xbf58476d1ce4e5b9ull+uint32_t(r.credits);
        return (v^(v>>31))*0x94d049bb133111ebull+uint32_t(r.last);
    }
    void clear() noexcept { live.clear();digest=0; }
    void retire(int id) noexcept {
        const auto it=live.find(id);
        if (it!=live.end()) {digest^=word(it->second.row);live.erase(it);}
    }
    bool credit(YR_TechnoRefV1 ref,int type,int amount,int tick,int need,int rof) {
        if (ref.kind!=YR_TECHNO_BUILDING || ref.id<=0 || !ref.registration || !ref.generation ||
            type<0 || amount<0 || tick<0 || need<0 || rof<0) return false;
        auto it=live.find(ref.id);
        if (it!=live.end() && (it->second.ref.generation!=ref.generation ||
            it->second.ref.registration!=ref.registration || it->second.row.type!=type)) {
            retire(ref.id);it=live.end();
        }
        if (it==live.end()) {
            if (!amount && (need || tick<rof)) return false;
            if (live.size()>=limit) return false;
            it=live.emplace(ref.id,Item{ref,{ref.id,type,0,0}}).first;
        } else {
            if (tick<it->second.row.last) return false;
            digest^=word(it->second.row);
        }
        auto& row=it->second.row;
        row.credits=amount>INT_MAX-row.credits ? INT_MAX : row.credits+amount;
        const bool ready=row.credits>=need && tick-row.last>=rof;
        if (ready) {row.last=tick;row.credits=0;}
        digest^=word(row);
        return ready;
    }
    // Only the save path visits active accounts. ID order is canonical.
    bool save(uint8_t* dst,const YR_ModulesV1& modules) const noexcept {
        if (!dst || !modules.persist) return false;
        const Header h{1,uint32_t(live.size())};
        std::memcpy(dst,&h,sizeof(h));dst+=sizeof(h);
        for (const auto& [id,item]:live) {
            YR_SavedActorV1 key{};
            if (modules.persist(&item.ref,&key)!=1 || key.id!=id || key.kind!=YR_TECHNO_BUILDING) return false;
            std::memcpy(dst,&item.row,sizeof(Row));dst+=sizeof(Row);
        }
        std::memset(dst,0,(limit-h.count)*sizeof(Row));
        return true;
    }
    static bool read(const uint8_t* src,bool subscribed,GrindBook* out=nullptr,YR_RebindActorV1 bind=nullptr) noexcept try {
        if (!src) return false;
        const auto* end=src+bytes;
        Header h;
        std::memcpy(&h,src,sizeof(h));src+=sizeof(h);
        if (h.version!=1 || h.count>limit || (h.count && !subscribed) || h.reserved[0] || h.reserved[1]) return false;
        GrindBook staged;
        int previous=0;
        for (uint32_t i=0;i<h.count;++i) {
            Row row;
            std::memcpy(&row,src,sizeof(row));src+=sizeof(row);
            if (row.id<=previous || row.type<0 || row.credits<0 || row.last<0) return false;
            previous=row.id;
            if (!out) continue;
            YR_TechnoRefV1 ref{};
            if (!bind || bind({row.id,YR_TECHNO_BUILDING},&ref)!=1 || ref.id!=row.id ||
                ref.kind!=YR_TECHNO_BUILDING || !ref.generation || !ref.registration) return false;
            staged.live.emplace_hint(staged.live.end(),row.id,Item{ref,row});
            staged.digest^=word(row);
        }
        while (src<end) if (*src++) return false;
        if (out) {out->live.swap(staged.live);out->digest=staged.digest;}
        return true;
    } catch (...) {return false;}
};
}
