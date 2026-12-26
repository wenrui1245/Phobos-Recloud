// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_api.h"
#include "yrpp_a_refs_api.h"
#include <array>
#include <cstring>
#include <map>
#include <unordered_map>
namespace PhobosSimulation {
struct DelayedFire {
    struct Rule {
        char anim[96]{},transport[96]{};
        int low{},span{},flags{};
        std::array<int,3> offset{};
        bool skip{},initial{},remove{},pause{};
    };
    struct Timer {int type,house,owner,weapon,slot,shot,start,duration,channel,target,target_kind,x,y,z;};
    struct Saved {YR_SavedActorV1 actor;YR_SavedObjectV1 anim;Timer timer;};
    struct Row {YR_TechnoRefV1 actor;YR_ObjectRefV1 anim;Timer timer;};
    static_assert(sizeof(Saved)==76);
    static constexpr unsigned slotCount=127; // x64 visible slots 0..126
    // Preserve the module's established 213000-byte allocation. Two lanes
    // share this bounded pool; larger records trade row count for full facts.
    static constexpr uint32_t magic=0x324C5944,bytes=8+4096*52;
    static constexpr uint32_t limit=(bytes-8)/sizeof(Saved),padding=bytes-8-limit*sizeof(Saved);
    std::map<uint64_t,Row> rows;
    static uint64_t key(int id,int channel) noexcept {return (uint64_t(uint32_t(id))<<1)|unsigned(channel);}
    std::unordered_map<int,Rule> rules;
    uint64_t handle{},digest{};
    const YR_ReferencesV1* refs{};
    // Only between the host's synchronous release request and confirmation.
    YR_ObjectRefV1 releasing{};
    YR_TechnoRefV1 requester{};
    void clear() noexcept {rows.clear();digest=0;releasing={};requester={};}
    // Registration and animation handles are local. The native animation
    // owns expiry; only the gameplay clock contributes to the module word.
    static uint64_t word(const Row& row) noexcept {
        const auto& t=row.timer;
        uint64_t h=0x867353C4E1DD214Full;
        const auto mix=[&](int n) {h=(h^uint32_t(n))*0x9e3779b185ebca87ull;h^=h>>28;};
        mix(row.actor.id);mix(row.actor.kind);mix(t.type);mix(t.house);mix(t.owner);
        mix(t.weapon);mix(t.slot);mix(t.shot);mix(t.start);mix(t.duration);
        mix(t.channel);mix(t.target);mix(t.target_kind);mix(t.x);mix(t.y);mix(t.z);
        return h;
    }
    void retireChannel(int id,int channel) noexcept {
        const auto i=rows.find(key(id,channel));
        if (i!=rows.end()) {digest^=word(i->second);rows.erase(i);}
    }
    void retire(int id) noexcept {
        if (requester.id==id) {requester={};releasing={};}
        retireChannel(id,0);retireChannel(id,1);
    }
    bool save(uint8_t* p,const YR_ModulesV1& api) const noexcept {
        if (rows.size()>limit || (!rows.empty() && (!handle || !api.persist))) return false;
        const auto n=uint32_t(rows.size());
        std::memcpy(p,&magic,4);std::memcpy(p+4,&n,4);p+=8;
        // One ordered pass over pending shooters only. A naturally expired
        // animation is optional; an extant one must persist successfully.
        for (const auto& [id,r]:rows) {
            Saved saved{{},{},r.timer};
            if (api.persist(&r.actor,&saved.actor)!=1 || key(saved.actor.id,r.timer.channel)!=id ||
                saved.actor.kind!=r.actor.kind) return false;
            if (r.anim.registration) {
                if (!refs) return false;
                YR_ObjectRefV1 live{};
                if (refs->find(YR_REF_ANIM,r.anim.id,&live)==1 && live.generation==r.anim.generation &&
                    live.registration==r.anim.registration && live.id==r.anim.id && live.kind==YR_REF_ANIM &&
                    (refs->persist(&r.anim,&saved.anim)!=1 || saved.anim.kind!=YR_REF_ANIM ||
                    saved.anim.identity!=live.id)) return false;
            }
            std::memcpy(p,&saved,sizeof(saved));p+=sizeof(saved);
        }
        std::memset(p,0,(limit-n)*sizeof(Saved)+padding);
        return true;
    }
    bool read(const uint8_t* p,bool restore=false,YR_RebindActorV1 bind=nullptr) noexcept try {
        uint32_t tag,n;
        std::memcpy(&tag,p,4);std::memcpy(&n,p+4,4);p+=8;
        if (tag!=magic || n>limit || (n && !handle)) return false;
        uint64_t prev=0;
        uint64_t generation=0;
        // Validate all identities and reserved bytes. The enclosing module
        // rolls back every subsystem on any partial binding failure.
        for (uint32_t i=0;i<n;++i) {
            Saved v{};
            std::memcpy(&v,p,sizeof(v));p+=sizeof(v);
            const auto& d=v.timer;
            const auto identity=key(v.actor.id,d.channel);
            if (v.actor.id<=0 || unsigned(d.channel)>1 || identity<=prev || unsigned(v.actor.kind)>YR_TECHNO_BUILDING ||
                d.type<0 || unsigned(d.house)>=32 || d.owner<0 || d.weapon<0 ||
                unsigned(d.slot)>=slotCount || d.shot<0 || unsigned(d.duration)>INT_MAX/2 ||
                d.target<0 || (d.target ? unsigned(d.target_kind)>YR_TECHNO_BUILDING : d.target_kind!=-1) ||
                (v.anim.kind ? v.anim.kind!=YR_REF_ANIM || v.anim.identity<=0 || !refs :
                    v.anim.ordinal || v.anim.identity)) return false;
            prev=identity;
            if (!restore) continue;
            Row r{{},{},d};
            if (!bind || bind(v.actor,&r.actor)!=1 || !r.actor.registration || !r.actor.generation ||
                r.actor.kind!=v.actor.kind || r.actor.id!=v.actor.id || (generation && r.actor.generation!=generation)) return false;
            generation=r.actor.generation;
            if (v.anim.kind && (refs->bind(&v.anim,&r.anim)!=1 || r.anim.id!=v.anim.identity ||
                r.anim.kind!=YR_REF_ANIM || !r.anim.registration || r.anim.generation!=generation)) return false;
            rows.emplace_hint(rows.end(),prev,r);digest^=word(r);
        }
        const auto end=p+(limit-n)*sizeof(Saved)+padding;
        while (p<end) if (*p++) return false;
        return true;
    } catch (...) {return false;}
};
}
