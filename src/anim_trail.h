// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "laser_trail.h"
#include "yrpp_a_api.h"
#include "yrpp_a_refs_api.h"
#include <cstring>
#include <map>

namespace PhobosTrails {
struct Animated {
    using Choices=std::vector<int32_t>;
    struct Mount {
        Point flh{};
        int length=128;
        bool turret{},vertical{},cloak{},pod{},hideable{};
        Choices start,step,stop;
    };
    using List=std::vector<Mount>;
    std::unordered_map<uint64_t,List> types;
    // Only the configured mounts of a live actor exist. The host copies
    // the borrowed animation lists before calling any constructor.
    YR_BEmissionV1 output[32]{};
    // Local only. A late draw must match the identity observed at creation.
    // Bound retained slots even on hosts without animation retirement.
    struct Stamp {YR_ObjectRefV1 ref;int type;};
    std::unordered_map<uint32_t,Stamp> display;
    const YR_ReferencesV1* refs{};
    uint64_t receipt{};
    YR_TechnoRefV1 pending{};
    int pendingTick{};
    uint32_t mask{};
    void resetDisplay() noexcept {display.clear();mask=0;pending={};}
    bool hidden(const YR_BEventV1& e) const noexcept {
        if (!refs || display.empty() || e.instance<=0) return false;
        const auto it=display.find(unsigned(e.instance)&4095);
        if (it==display.end() || it->second.type!=e.type_index) return false;
        const auto& key=it->second.ref;
        if (key.id!=e.instance || key.generation!=e.owner.generation) return false;
        YR_ObjectRefV1 now{};
        return refs->find(YR_REF_ANIM,e.instance,&now)==1 && now.kind==YR_REF_ANIM &&
            now.registration==key.registration && now.id==key.id && now.generation==key.generation;
    }
    struct Anchor { Point last{}; bool valid{},moving{}; };
    struct Track {
        YR_TechnoRefV1 ref{};
        int32_t type{},slot{},owner{},tick{};
        std::vector<Anchor> anchors;
        uint64_t hash{};
    };
    std::map<int,Track> actors;
    uint32_t used{};
    uint64_t digest{};
    struct Saved {
        YR_SavedActorV1 actor;
        int32_t type,slot,owner,tick;
        uint32_t flags;
        Point last;
    };
    static_assert(sizeof(Saved)==40);
    static constexpr uint32_t version=1,limit=4096,bytes=8+limit*sizeof(Saved);
    static constexpr uint32_t valid=1u<<10,moving=1u<<11;
    void clear() noexcept {actors.clear();used=0;digest=0;resetDisplay();}
    void retire(int id) noexcept {
        const auto it=actors.find(id);
        if (it==actors.end()) return;
        used-=uint32_t(it->second.anchors.size());
        digest^=it->second.hash;
        actors.erase(it);
    }
    static uint64_t mix(uint64_t h,uint32_t n) noexcept {
        h=(h^n)*0x9e3779b185ebca87ull;
        return h^(h>>29);
    }
    static uint64_t begin(const Track& t) noexcept {
        const auto seed=(uint64_t(t.ref.id)<<32)|uint32_t(t.ref.kind);
        return mix(mix(mix(mix(seed,t.type),t.slot),t.owner),t.tick);
    }
    static uint64_t add(uint64_t h,const Anchor& a) noexcept {
        return mix(mix(mix(mix(h,a.valid+2*a.moving),a.last.x),a.last.y),a.last.z);
    }
    bool save(uint8_t* data,const YR_ModulesV1& api) const noexcept {
        if (used>limit || (used && !api.persist)) return false;
        std::memcpy(data,&version,4);std::memcpy(data+4,&used,4);data+=8;
        uint32_t written=0;
        // Only on save. Stable actor ID and mount order, one persist call
        // per actor. No sort, borrowed references or spare rows in the digest.
        for (const auto& [id,t]:actors) {
            const uint32_t n=uint32_t(t.anchors.size());
            Saved r{{},t.type,t.slot,t.owner,t.tick};
            if (!n || n>32 || written+n>used || api.persist(&t.ref,&r.actor)!=1 ||
                r.actor.id!=id || r.actor.kind!=t.ref.kind) return false;
            for (uint32_t i=0;i<n;++i) {
                const auto& a=t.anchors[i];
                r.flags=i|((n-1)<<5)|(a.valid ? valid : 0)|(a.moving ? moving : 0);
                r.last=a.last;
                std::memcpy(data,&r,sizeof(r));data+=sizeof(r);
            }
            written+=n;
        }
        std::memset(data,0,(limit-written)*sizeof(Saved));
        return written==used;
    }
    static bool read(const uint8_t* data,bool enabled,Animated* out=nullptr,YR_RebindActorV1 bind=nullptr) noexcept try {
        uint32_t v,n;
        std::memcpy(&v,data,4);std::memcpy(&n,data+4,4);data+=8;
        if (v!=version || n>limit || (n && !enabled)) return false;
        int previous=0;
        uint64_t generation=0;
        // Validation precedes mutation. Restore rebinds once per actor
        // and rebuilds the digest in that same pass. Clear on any failure.
        for (uint32_t row=0;row<n;) {
            Saved first{};
            std::memcpy(&first,data,sizeof(first));
            const uint32_t count=1+((first.flags>>5)&31u);
            if (first.actor.id<=previous || unsigned(first.actor.kind)>YR_TECHNO_BUILDING ||
                first.type<0 || first.slot<0 || first.owner<0 || first.tick<0 || count>n-row) return false;
            previous=first.actor.id;
            Track t{{},first.type,first.slot,first.owner,first.tick};
            if (out) {
                const auto& a=t.ref;
                if (!bind || bind(first.actor,&t.ref)!=1 || !a.registration || !a.generation ||
                    a.id!=previous || a.kind!=first.actor.kind || (generation && generation!=a.generation)) return false;
                generation=a.generation;t.anchors.resize(count);t.hash=begin(t);
            }
            for (uint32_t j=0;j<count;++j) {
                Saved r{};
                std::memcpy(&r,data,sizeof(r));data+=sizeof(r);
                if (std::memcmp(&r,&first,offsetof(Saved,flags)) ||
                    (r.flags&~(valid|moving))!=(j|((count-1)<<5)) ||
                    (!(r.flags&valid) && (r.last.x || r.last.y || r.last.z))) return false;
                if (out) {
                    auto& a=t.anchors[j];
                    a={r.last,bool(r.flags&valid),bool(r.flags&moving)};
                    t.hash=add(t.hash,a);
                }
            }
            if (out) {
                out->digest^=t.hash;out->used+=count;
                out->actors.emplace_hint(out->actors.end(),previous,std::move(t));
            }
            row+=count;
        }
        // Reject hidden data in unused rows, including the last byte.
        const auto* end=data+(limit-n)*sizeof(Saved);
        while (data!=end) if (*data++) return false;
        return true;
    } catch (...) {return false;}

};
}
