// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#include "yrpp_b_api.h"
#include <map>
#include <cstring>

// The host maintains the spatial index. Store just the last committed
// emitter coordinates, keyed by permanent ID, never host pointers.
namespace PhobosRadar {
struct Clock {
    struct Sample { int32_t type,tick; YR_BPointV1 point; };
    struct Live { YR_TechnoRefV1 actor; Sample sample; };
    struct Saved { YR_SavedActorV1 actor; Sample sample; };
    static_assert(sizeof(Saved)==28);
    static constexpr uint32_t version=1,limit=192,bytes=8+limit*sizeof(Saved);
    std::map<int,Live> rows;
    uint64_t digest{};
    static bool matches(const YR_TechnoRefV1& a,const YR_TechnoRefV1& b) noexcept {
        return a.registration==b.registration && a.generation==b.generation &&
            a.kind==b.kind && a.id==b.id;
    }
    static uint64_t hash(const Live& item) noexcept {
        const auto& v=item.sample;
        uint64_t h=(uint64_t(item.actor.id)<<32)|uint32_t(item.actor.kind);
        auto mix=[&](int x){h=(h^uint32_t(x))*0x9e3779b185ebca87ull;h^=h>>29;};
        mix(v.type);mix(v.tick);mix(v.point.x);mix(v.point.y);mix(v.point.z);
        return h;
    }
    void clear() noexcept {rows.clear();digest=0;}
    void retire(int id) noexcept {
        const auto it=rows.find(id);
        if (it!=rows.end()) {digest^=hash(it->second);rows.erase(it);}
    }
    int sample(const YR_BEventV1& e,int delay,YR_BReplyV1& out) noexcept try {
        const auto& a=e.actor;
        if (a.id<=0 || !a.generation || !a.registration || unsigned(a.kind)>YR_TECHNO_BUILDING ||
            e.instance< -1 || e.instance>2 || e.type_index<0) return YR_B_PASS;
        auto it=rows.find(a.id);
        if (it!=rows.end() && !matches(it->second.actor,a)) return YR_B_PASS;
        if (e.instance==-1 || delay<=0) {
            if (it!=rows.end() && it->second.sample.type==e.type_index) retire(a.id);
            return YR_B_PASS;
        }
        if (e.tick<0 || (e.owner.generation && e.owner.generation!=a.generation)) return YR_B_PASS;
        // Sample once at X. Y and Z never advance a timer, even when
        // queried again after a synchronous nested callback.
        if (it==rows.end()) {
            if (e.instance || rows.size()>=limit) return YR_B_PASS;
            it=rows.emplace(a.id,Live{a,{e.type_index,e.tick,e.position}}).first;
            digest^=hash(it->second);
        }
        auto& row=it->second;
        auto& v=row.sample;
        if (v.type!=e.type_index || e.tick<v.tick) return YR_B_PASS;
        if (!e.instance && e.tick-v.tick>=delay) {
            digest^=hash(row);
            v.tick=e.tick;v.point=e.position;
            digest^=hash(row);
        }
        out.value=!e.instance ? v.point.x : e.instance==1 ? v.point.y : v.point.z;
        return YR_B_SET;
    } catch (...) {return YR_B_PASS;}
    bool save(uint8_t* data,const YR_ModulesV1& api) const noexcept {
        if (!api.persist || rows.size()>limit) return false;
        const uint32_t n=uint32_t(rows.size());
        std::memset(data,0,bytes);
        std::memcpy(data,&version,4);std::memcpy(data+4,&n,4);data+=8;
        // Save only. Stable ID order, exactly one handle translation per
        // emitter, no sorting scratch and no traversal of unrelated units.
        for (const auto& [id,row]:rows) {
            Saved item{{},row.sample};
            if (api.persist(&row.actor,&item.actor)!=1 || item.actor.id!=id ||
                item.actor.kind!=row.actor.kind) return false;
            std::memcpy(data,&item,sizeof(item));data+=sizeof(item);
        }
        return true;
    }
    static bool read(const uint8_t* data,bool retirement,Clock* out=nullptr,YR_RebindActorV1 bind=nullptr) noexcept try {
        uint32_t v,n;
        const auto* end=data+bytes;
        std::memcpy(&v,data,4);std::memcpy(&n,data+4,4);data+=8;
        if (v!=version || n>limit || (n && !retirement)) return false;
        int last=0;
        uint64_t generation=0;
        // Read only. Check exact ordering and handle identity before
        // inserting rows. Restore clears all sections on any rejection.
        for (uint32_t i=0;i<n;++i) {
            Saved item{};
            std::memcpy(&item,data,sizeof(item));data+=sizeof(item);
            if (item.actor.id<=last || unsigned(item.actor.kind)>YR_TECHNO_BUILDING ||
                item.sample.type<0 || item.sample.tick<0) return false;
            last=item.actor.id;
            if (out) {
                Live row{{},item.sample};
                const auto& a=row.actor;
                if (!bind || bind(item.actor,&row.actor)!=1 || !a.generation || !a.registration ||
                    a.id!=last || a.kind!=item.actor.kind || (generation && a.generation!=generation)) return false;
                generation=a.generation;
                out->rows.emplace_hint(out->rows.end(),last,row);
                out->digest^=hash(row);
            }
        }
        while (data!=end) if (*data++) return false;
        return true;
    } catch (...) {return false;}
};
}
