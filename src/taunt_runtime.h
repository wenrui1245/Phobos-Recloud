// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "taunt_rules.h"
#include "scale_runtime.h"
#include "yrpp_b_api.h"
#include <map>
#include <vector>
#include <unordered_map>

namespace PhobosTaunt {
using Ref=YR_TechnoRefV1;
inline bool same(Ref a,Ref b) {
    return a.registration && a.registration==b.registration && a.generation==b.generation &&
        a.kind==b.kind && a.id==b.id;
}
struct Policy {
    PhobosScale::Hit filter;
    int index=-1;
    bool enabled{},iron{},force{};
};
struct Entry {
    Progress progress{};
    Ref carrier{};
    std::vector<Ref> targets;
    uint32_t ordinal{};
};
struct Control {uint64_t id;size_t at;};
struct Runtime {
    const YR_BOrderedLayersV1* api{};
    uint64_t changes{},writes{};
    std::map<std::string,Policy,Less> policies;
    std::map<uint64_t,Entry> emitters;
    std::unordered_map<int,Control> controlled;
    std::vector<uint64_t> order,pending;
    Round round;
    uint64_t revision{},digest{};
    uint32_t count{};
    bool built{},busy{};
    void clear() {
        emitters.clear();controlled.clear();order.clear();pending.clear();
        round.reset();built=busy=false;revision=digest=count=0;
    }
    static uint64_t hash(uint64_t x) {
        x^=x>>30;x*=0xbf58476d1ce4e5b9ULL;x^=x>>27;x*=0x94d049bb133111ebULL;
        return x^(x>>31);
    }
    static uint64_t timer(uint64_t id,Progress p) {
        if (!p.cursor && !p.remaining && !p.ready) return 0;
        return hash(id^hash((uint64_t(p.cursor)<<32)|p.remaining)^hash(p.ready));
    }
    static uint64_t link(uint64_t id,int actor,size_t at) {
        return hash(id^hash((uint64_t(uint32_t(actor))<<32)|at));
    }
    void retire(int id) {
        const auto pos=controlled.find(id);
        if (pos==controlled.end()) return;
        const auto [key,at]=pos->second;
        forget(emitters.at(key).targets.at(at));
    }
    void forget(Ref actor) {
        const auto pos=controlled.find(actor.id);
        if (pos==controlled.end()) return;
        auto [id,i]=pos->second;
        auto& list=emitters.at(id).targets;
        if (!same(list.at(i),actor)) return;
        digest^=link(id,actor.id,i);
        if (i+1!=list.size()) {
            auto last=list.back();
            digest^=link(id,last.id,list.size()-1)^link(id,last.id,i);
            list[i]=last;
            controlled.at(last.id).at=i;
        }
        list.pop_back();controlled.erase(pos);
    }
    void own(uint64_t id,Ref actor) {
        auto& list=emitters.at(id).targets;
        const auto at=list.size();
        list.push_back(actor);
        try {
            if (!controlled.emplace(actor.id,Control{id,at}).second) {
                list.pop_back();return;
            }
        } catch (...) {list.pop_back();throw;}
        digest^=link(id,actor.id,at);
    }
    void store(uint64_t id,Progress p) {
        auto& entry=emitters.at(id);
        digest^=timer(id,entry.progress)^timer(id,p);
        entry.progress=p;
    }
    // Sparse fixed block. No live handles, catalog indices or structural
    // revisions are serialized. Preserve swap-last target release order.
    static constexpr uint32_t bytes=262144;
    static constexpr uint32_t header=16,format=2;
    struct Saved {uint64_t id;Progress progress;YR_SavedActorV1 carrier;uint32_t targets,reserved;};
    static_assert(sizeof(Saved)==40 && sizeof(YR_SavedActorV1)==8);
    bool save(uint8_t* dst,const YR_ModulesV1& modules) const noexcept {
        if (busy || !pending.empty() || !modules.persist) return false;
        std::memset(dst,0,bytes);
        uint32_t total=0,offset=header;
        std::memcpy(dst,&format,4);
        // The 64-source window can stop before any emitter acquires a
        // timer or target. Its cursor must survive even an empty row list.
        std::memcpy(dst+8,&round.source,4);
        std::memcpy(dst+12,&round.last,4);
        // Save only, visit each configured live source and its own links.
        for (const auto& [id,e]:emitters) {
            if (e.targets.empty() && !e.progress.cursor && !e.progress.remaining && !e.progress.ready) continue;
            if (offset+sizeof(Saved)>bytes || e.targets.size()>(bytes-offset-sizeof(Saved))/8) return false;
            Saved row{id,e.progress,{},uint32_t(e.targets.size()),0};
            auto encode=[&](Ref r,YR_SavedActorV1& out) {
                return modules.persist(&r,&out)==1 && out.id==r.id && out.kind==r.kind;
            };
            if (!encode(e.carrier,row.carrier)) return false;
            std::memcpy(dst+offset,&row,sizeof(row));offset+=sizeof(row);++total;
            for (const auto& target:e.targets) {
                YR_SavedActorV1 ref{};
                if (!encode(target,ref)) return false;
                std::memcpy(dst+offset,&ref,sizeof(ref));offset+=sizeof(ref);
            }
        }
        std::memcpy(dst+4,&total,4);
        return true;
    }
    static bool read(const uint8_t* data,bool subscribed,Runtime* out=nullptr,YR_RebindActorV1 bind=nullptr) noexcept try {
        uint32_t version,total;
        const auto end=data+bytes;
        std::memcpy(&version,data,4);std::memcpy(&total,data+4,4);
        if (version!=format || total>(bytes-header)/sizeof(Saved)) return false;
        Round next{};
        std::memcpy(&next.source,data+8,4);
        std::memcpy(&next.last,data+12,4);
        data+=header;
        if (next.last< -1 || next.source>INT32_MAX || (next.source && next.last<0)) return false;
        // An interrupted window can carry a cursor even without any rows.
        // Neither that cursor nor a target can be serviced without ordered layers.
        if ((total || next.source) && (!subscribed || (out && !out->api))) return false;
        uint64_t generation=0;
        std::set<int> unique;
        uint64_t last=0;
        auto decode=[&](YR_SavedActorV1 a,Ref& value) {
            return a.id>0 && uint32_t(a.kind)<=YR_TECHNO_BUILDING && (!out ||
                (bind && bind(a,&value)==1 && value.registration && value.generation &&
                value.id==a.id && value.kind==a.kind));
        };
        // Validate all rows before the host changes sessions. Rebind once
        // on restore, rebuild the derived source index on the first tick.
        for (uint32_t i=0;i<total;++i) {
            Saved row;
            if (size_t(end-data)<sizeof(row)) return false;
            std::memcpy(&row,data,sizeof(row));data+=sizeof(row);
            Ref carrier{};
            if (row.id<=last || row.reserved || row.progress.ready<0 ||
                row.progress.ready>2LL*INT32_MAX || row.progress.cursor>INT32_MAX ||
                row.progress.remaining>INT32_MAX || row.targets>size_t(end-data)/8 ||
                !decode(row.carrier,carrier)) return false;
            if (generation && carrier.generation!=generation) return false;
            generation=carrier.generation;
            last=row.id;
            if (out) {out->emitters[last].carrier=carrier;out->store(last,row.progress);}
            for (uint32_t j=0;j<row.targets;++j) {
                YR_SavedActorV1 a;
                std::memcpy(&a,data,sizeof(a));data+=sizeof(a);
                Ref ref{};
                if (a.id==row.carrier.id || !unique.insert(a.id).second || !decode(a,ref) ||
                    (out && ref.generation!=carrier.generation)) return false;
                if (out) out->own(last,ref);
            }
        }
        while (data<end) if (*data++) return false;
        if (out) out->round=next;
        return true;
    } catch (...) {return false;}
};
}
