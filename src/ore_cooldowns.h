// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#include <map>
#include <utility>
#include <cstring>
#include <climits>

namespace PhobosOre {
// Only successfully paid miners with a non-trivial cooldown have a row.
// A stored N means the next eligible Nth motion can eat. A missing tick
// (including a limbo frame) does not advance the counter.
struct Cooldowns {
    struct Row {YR_TechnoRefV1 actor; int remaining;};
    static constexpr uint32_t version=1,limit=8192,bytes=8+8*limit;
    static_assert(YR_TECHNO_INFANTRY==0 && YR_TECHNO_UNIT==1 &&
        YR_TECHNO_AIRCRAFT==2 && YR_TECHNO_BUILDING==3);
    std::map<int,Row> rows;
    // A rejected harvest may try again every tick. Keep one scrubbed
    // node, never an actor reference or an extra persisted timer.
    decltype(rows)::node_type spare;
    uint64_t digest{};
    // Both fields are positive signed 32-bit values. Their two high
    // bits carry the complete saved family, including aircraft.
    static uint64_t pack(YR_SavedActorV1 a,int left) noexcept {
        return (uint64_t(a.kind)<<62)|(uint64_t(a.id)<<31)|uint32_t(left);
    }
    static uint64_t hash(const Row& row) noexcept {
        auto x=pack({row.actor.id,row.actor.kind},row.remaining)^0x4541544552434c4bull;
        x=(x^(x>>30))*0xbf58476d1ce4e5b9ull;
        x=(x^(x>>27))*0x94d049bb133111ebull;
        return x^(x>>31);
    }
    void clear() noexcept {rows.clear();spare={};digest=0;}
    void retire(int id) noexcept {
        if (rows.empty()) return;
        const auto it=rows.find(id);
        if (it==rows.end()) return;
        digest^=hash(it->second);
        if (spare) rows.erase(it);
        else {
            spare=rows.extract(it);
            spare.key()=0;
            spare.mapped()={};
        }
    }
    bool ready(const YR_TechnoRefV1& actor) noexcept {
        if (rows.empty()) return true;
        const auto it=rows.find(actor.id);
        if (it==rows.end()) return true;
        auto& row=it->second;
        if (row.actor.kind!=actor.kind || row.actor.registration!=actor.registration ||
            row.actor.generation!=actor.generation) return false;
        if (row.remaining==1) return true;
        digest^=hash(row);
        --row.remaining;
        digest^=hash(row);
        return false;
    }
    // Reserve before touching the host. Failure must never allow a
    // successful withdrawal with no room to remember its cooldown.
    bool start(const YR_TechnoRefV1& actor,int delay) noexcept try {
        auto it=rows.lower_bound(actor.id);
        if (it==rows.end() || it->first!=actor.id) {
            if (rows.size()>=limit) return false;
            if (spare) {
                spare.key()=actor.id;
                spare.mapped()={actor,delay};
                it=rows.insert(it,std::move(spare));
            } else it=rows.emplace_hint(it,actor.id,Row{actor,delay});
        } else {
            digest^=hash(it->second);
            it->second.remaining=delay;
        }
        digest^=hash(it->second);
        return true;
    } catch (...) {return false;}
    bool save(uint8_t* data,const YR_ModulesV1& api) const noexcept {
        if (rows.size()>limit || (!rows.empty() && !api.persist)) return false;
        const uint32_t n=uint32_t(rows.size());
        std::memcpy(data,&version,4);std::memcpy(data+4,&n,4);data+=8;
        // Permanent-ID order, one translation per outstanding timer.
        for (const auto& [id,row]:rows) {
            YR_SavedActorV1 actor{};
            if (api.persist(&row.actor,&actor)!=1 || actor.id!=id ||
                actor.kind!=row.actor.kind || row.remaining<=0) return false;
            const auto packed=pack(actor,row.remaining);
            std::memcpy(data,&packed,8);data+=8;
        }
        std::memset(data,0,8*(limit-n));
        return true;
    }
    static bool read(const uint8_t* data,bool enabled,Cooldowns* out=nullptr,
                     YR_RebindActorV1 rebind=nullptr) noexcept try {
        uint32_t v,n;
        std::memcpy(&v,data,4);std::memcpy(&n,data+4,4);data+=8;
        if (v!=version || n>limit || (n && !enabled)) return false;
        int last=0;
        uint64_t generation=0;
        // The module clears all state if any section rejects the save.
        for (uint32_t i=0;i<n;++i) {
            uint64_t packed;
            std::memcpy(&packed,data,8);data+=8;
            YR_SavedActorV1 key{int((packed>>31)&INT_MAX),int(packed>>62)};
            const int left=int(packed&INT_MAX);
            if (key.id<=last || key.kind>=YR_TECHNO_BUILDING || !left) return false;
            last=key.id;
            if (out) {
                YR_TechnoRefV1 actor{};
                if (!rebind || rebind(key,&actor)!=1 || !actor.generation || !actor.registration ||
                    actor.kind!=key.kind || actor.id!=key.id || (generation && generation!=actor.generation)) return false;
                generation=actor.generation;
                const Row row{actor,left};
                out->rows.emplace_hint(out->rows.end(),last,row);
                out->digest^=hash(row);
            }
        }
        // Reject hidden data without storing another 64 KiB of zeros.
        return n==limit || (!*data && !std::memcmp(data,data+1,8*(limit-n)-1));
    } catch (...) {return false;}
};
}
