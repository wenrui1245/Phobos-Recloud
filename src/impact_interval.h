// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_refs_api.h"
#include "yrpp_b_api.h"
#include <map>
#include <cstring>

namespace PhobosSimulation {
// Counts eligible detonations, not elapsed ticks. A firing actor owns one
// positive-interval counter across all warheads. Ownerless counters belong
// to their warhead and survive the retirement of unrelated actors.
struct ImpactInterval {
    struct Row {YR_SavedActorV1 actor;int32_t head,remaining;};
    struct Header {uint32_t version,count;};
    struct Live {Row row;YR_TechnoRefV1 ref;};
    static constexpr uint32_t cap=1024,bytes=sizeof(Header)+cap*sizeof(Row);
    static_assert(sizeof(Row)==16 && bytes==16392);
    std::map<int64_t,Live> clocks;
    uint64_t generation{},digest{};
    static int64_t key(const Row& r) {return r.actor.id ? int64_t(r.actor.id):-1-int64_t(r.head);}
    static uint64_t hash(const Row& r) {
        auto v=uint64_t(key(r))*0x9e3779b185ebca87ull;
        return (v^(uint64_t(r.actor.kind)<<32)^uint32_t(r.remaining))*1099511628211ull;
    }
    void clear() {clocks.clear();digest=generation=0;}
    void retire(int id) {
        if (clocks.empty() || id<=0) return;
        const auto i=clocks.find(id);
        if (i!=clocks.end()) {digest^=hash(i->second.row);clocks.erase(i);}
    }
    enum Choice {Native,Draw,Omit};
    Choice consume(const YR_BEventV1& e,int head,int interval) {
        const auto& a=e.actor;
        const auto gen=a.registration ? a.generation:e.owner.generation;
        if (!gen || (generation && gen!=generation) || head<0 ||
            (a.registration && (a.id<=0 || unsigned(a.kind)>YR_TECHNO_BUILDING ||
            (e.owner.generation && e.owner.generation!=gen)))) return Native;
        const bool personal=a.registration && interval>0;
        const Row r{personal ? YR_SavedActorV1{a.id,a.kind}:YR_SavedActorV1{},personal ? -1:head,interval};
        const auto id=key(r);
        auto it=clocks.find(id);
        if (it!=clocks.end()) {
            auto& old=it->second;
            if (personal && (old.ref.registration!=a.registration || old.ref.kind!=a.kind)) return Native;
            digest^=hash(old.row);
            if (!interval || !--old.row.remaining) clocks.erase(it);
            else digest^=hash(old.row);
            return interval ? Omit:Draw;
        }
        if (!interval) return Draw;
        if (clocks.size()>=cap) return Native;
        clocks.emplace(id,Live{r,personal ? a:YR_TechnoRefV1{}});
        generation=gen;digest^=hash(r);return Draw;
    }
    bool save(uint8_t* dst,const YR_ModulesV1& m) const noexcept {
        if (!dst) return false;
        Header h{1,uint32_t(clocks.size())};
        std::memcpy(dst,&h,sizeof(h));dst+=sizeof(h);
        for (const auto& [id,v]:clocks) {
            if (id>0) {
                YR_SavedActorV1 a{};
                if (!m.persist || m.persist(&v.ref,&a)!=1 || a.id!=v.row.actor.id || a.kind!=v.row.actor.kind) return false;
            }
            std::memcpy(dst,&v.row,sizeof(Row));dst+=sizeof(Row);
        }
        std::memset(dst,0,(cap-h.count)*sizeof(Row));return true;
    }
    template<class Rules>
    static bool allowed(const Row& r,const Rules& rules) {
        if (r.remaining<=0 || r.remaining>rules.longest) return false;
        if (r.actor.id) return true;
        const auto it=rules.rules.find(r.head);
        if (it==rules.rules.end()) return false;
        const auto& rule=it->second;
        return (!rule.land.ids.empty() && rule.land.interval>=r.remaining) ||
               ((rule.water.inherit || !rule.water.ids.empty()) && rule.water.interval>=r.remaining);
    }
    template<class Rules>
    void finishRules(const Rules& rules) {
        for (const auto& [id,v]:clocks) {
            if (!allowed(v.row,rules)) {clear();return;}
        }
    }
    template<class Rules>
    static bool read(const uint8_t* data,const Rules& rules,bool active,ImpactInterval* out=nullptr,
                     YR_RebindActorV1 bind=nullptr) noexcept try {
        if (!data) return false;
        const auto end=data+bytes;
        Header h{};std::memcpy(&h,data,sizeof(h));data+=sizeof(h);
        // Preflight runs before the target map binds. Only restore may use
        // that catalogue. The event/retirement subscriptions are per connection.
        if (h.version!=1 || h.count>cap || (h.count && !active)) return false;
        int64_t previous=INT64_MIN;
        for (uint32_t i=0;i<h.count;++i) {
            Live v{};auto& r=v.row;
            std::memcpy(&r,data,sizeof(r));data+=sizeof(r);
            const auto id=key(r);
            if (r.remaining<=0 || r.actor.id<0 || unsigned(r.actor.kind)>3 ||
                id<=previous || (r.actor.id ? r.head!=-1 : r.head<0 || r.actor.kind!=0)) return false;
            if (out && !allowed(r,rules)) return false;
            if (r.actor.id && out) {
                auto& a=v.ref;
                if (!bind || bind(r.actor,&a)!=1 || a.id!=r.actor.id || a.kind!=r.actor.kind ||
                    !a.generation || !a.registration || (out->generation && a.generation!=out->generation)) return false;
                out->generation=a.generation;
            }
            previous=id;
            if (out) {out->clocks.emplace(id,v);out->digest^=hash(r);}
        }
        while (data<end) if (*data++) return false;
        return true;
    } catch (...) {return false;}
};
}
