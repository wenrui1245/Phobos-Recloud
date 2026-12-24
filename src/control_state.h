// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#include "yrpp_a_refs_api.h"
#include "yrpp_b_api.h"
#include <map>
#include <set>
#include <cstring>

namespace PhobosSimulation {
struct ControlBook {
    struct Link {
        YR_TechnoRefV1 subject,holder;
        YR_WorldHouseV1 origin;
        int until;
    };
    struct Row {YR_SavedActorV1 subject,holder;YR_SavedHouseV1 origin;int32_t until;};
    static_assert(sizeof(Row)==28);
    static constexpr unsigned limit=2048,bytes=8+sizeof(Row)*limit,magic=0x314C5443;
    std::map<int,Link> links;
    std::set<std::pair<int,int>> subjects;
    uint64_t digest{};
    static uint64_t stamp(const Link& l) {
        uint64_t v=(uint64_t(l.subject.id)<<32)|uint32_t(l.holder.id);
        v=(v^uint32_t(l.origin.id))*0x9e3779b185ebca87ull;
        v=(v^uint32_t(l.origin.slot))*0x94d049bb133111ebull;
        v=(v^uint32_t(l.until))*0xbf58476d1ce4e5b9ull;
        return v^(v>>31);
    }
    // All live links must belong to one session. The ordered index already
    // exposes the first live generation, including during a partial restore.
    bool accepts(uint64_t generation) const {
        return generation && (links.empty() || links.begin()->second.subject.generation==generation);
    }
    void clear() {links.clear();subjects.clear();digest=0;}
    void erase(int id) {
        const auto it=links.find(id);
        if (it==links.end()) return;
        digest^=stamp(it->second);
        subjects.erase({it->second.holder.id,id});
        links.erase(it);
    }
    void retire(int id) {
        erase(id);
        // A holder may retire before the individual LOST notifications.
        // Visit only that holder's links. No global search.
        auto it=subjects.lower_bound({id,0});
        while (it!=subjects.end() && it->first==id) {
            const auto victim=(it++)->second;
            erase(victim);
        }
    }
    bool put(const Link& l) {
        const auto id=l.subject.id;
        erase(id);
        if (links.size()>=limit) return false;
        links.emplace(id,l);
        try {subjects.emplace(l.holder.id,id);}
        catch (...) {links.erase(id);throw;}
        digest^=stamp(l);
        return true;
    }
    bool save(uint8_t* data,const YR_ModulesV1& modules,const YR_ReferencesV1* refs) const {
        const uint32_t count=uint32_t(links.size());
        std::memset(data,0,bytes);
        std::memcpy(data,&magic,4);std::memcpy(data+4,&count,4);data+=8;
        if (!count) return true;
        if (!refs || refs->struct_size<sizeof(*refs) || !refs->save_house || !modules.persist) return false;
        // Save active links once in canonical subject-ID order.
        for (const auto& [id,l]:links) {
            Row r{};
            if (modules.persist(&l.subject,&r.subject)!=1 || modules.persist(&l.holder,&r.holder)!=1 ||
                refs->save_house(l.origin,&r.origin)!=1 || r.subject.id!=id || r.holder.id!=l.holder.id ||
                r.subject.kind!=l.subject.kind || r.holder.kind!=l.holder.kind ||
                r.origin.slot!=l.origin.slot || r.origin.id!=l.origin.id) return false;
            r.until=l.until;
            std::memcpy(data,&r,sizeof(r));data+=sizeof(r);
        }
        return true;
    }
    static bool read(const uint8_t* data,bool subscribed,ControlBook* dst=nullptr,YR_RebindActorV1 bind=nullptr,
                     const YR_ReferencesV1* refs=nullptr) noexcept try {
        const auto end=data+bytes;
        uint32_t version=0,count=0;
        std::memcpy(&version,data,4);std::memcpy(&count,data+4,4);data+=8;
        // Without CONTROL_CHANGE the book cannot follow transfers or releases.
        if (version!=magic || count>limit || (count && !subscribed)) return false;
        int prev=0;
        for (unsigned i=0;i<count;++i) {
            Row r{};
            std::memcpy(&r,data,sizeof(r));data+=sizeof(r);
            if (r.subject.id<=prev || r.holder.id<=0 || r.holder.id==r.subject.id ||
                unsigned(r.subject.kind)>YR_TECHNO_BUILDING || unsigned(r.holder.kind)>YR_TECHNO_BUILDING ||
                r.until<0 || r.origin.id<0 || r.origin.slot<0) return false;
            prev=r.subject.id;
            if (!dst) continue;
            Link l{};l.until=r.until;
            if (!bind || !refs || refs->struct_size<sizeof(*refs) || !refs->bind_house ||
                bind(r.subject,&l.subject)!=1 || bind(r.holder,&l.holder)!=1 ||
                refs->bind_house(&r.origin,&l.origin)!=1 || !dst->accepts(l.subject.generation) ||
                !l.subject.registration || !l.holder.registration || l.subject.id!=prev ||
                l.holder.id!=r.holder.id || l.subject.kind!=r.subject.kind || l.holder.kind!=r.holder.kind ||
                l.subject.generation!=l.holder.generation || l.origin.generation!=l.subject.generation ||
                l.origin.slot!=r.origin.slot || l.origin.id!=r.origin.id || !dst->put(l)) return false;
        }
        while (data!=end) if (*data++) return false;
        return true;
    } catch (...) {return false;}
};
}
