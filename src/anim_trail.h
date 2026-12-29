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
    struct ChoiceSet {Choices start,step,stop;};
    struct Mount {
        Point flh{};
        int length=128;
        bool turret{},vertical{},cloak{},pod{},hideable{};
        Choices start,step,stop;
        uint64_t lease{}; // zero for intrinsic mounts, stable AE serial otherwise
        std::shared_ptr<const ChoiceSet> shared;
        bool detect{};
        const Choices& starts() const noexcept {return shared ? shared->start : start;}
        const Choices& steps() const noexcept {return shared ? shared->step : step;}
        const Choices& stops() const noexcept {return shared ? shared->stop : stop;}
    };
    using List=std::vector<Mount>;
    std::unordered_map<uint64_t,List> types;
    struct Attachment {YR_TechnoRefV1 ref{};int type{};List mounts;};
    std::unordered_map<int,Attachment> attached;
    struct Resolved {std::shared_ptr<const AnimationStyle> source;uint64_t generation{};Mount mount;bool valid{};};
    std::unordered_map<const AnimationStyle*,Resolved> resolved;
    // Only the configured mounts of a live actor exist. The host copies
    // the borrowed animation lists before calling any constructor.
    YR_BEmissionV1 output[32]{};
    // Local only. A late draw must match the identity observed at creation.
    // Bound retained slots even on hosts without animation retirement.
    struct Stamp {YR_ObjectRefV1 ref;int type;bool hiddenByCloak{};};
    // MOTION is the local callback directly before MOTION_PLAN. The sensor
    // result is used only by the receipt after an animation has been created.
    YR_TechnoRefV1 seen{};
    int seenTick=-1;
    bool needsSight{},hasCloaked{};
    void observeSight(const YR_BEventV1& e) noexcept {
        seenTick=-1;
        const auto& d=e.data.motion;
        if (!needsSight || !d.cloaked || d.removed || !d.sample || e.tick<0 ||
            e.actor.id!=e.instance || !e.actor.registration || !e.actor.generation ||
            e.type_index<0 || unsigned(e.actor.kind)>YR_TECHNO_BUILDING ||
            (!types.contains(uint64_t(e.type_index)*4+e.actor.kind) && !attached.contains(e.instance))) return;
        YR_BMotionSampleV1 sample{sizeof(sample)};
        if (d.sample({},0,&sample)==1 && sample.struct_size>=sizeof(sample) &&
            (sample.observer || sample.allied || sample.sensed)) {seen=e.actor;seenTick=e.tick;}
    }
    bool detected(const YR_BEventV1& e) const noexcept {
        return e.tick>=0 && seenTick==e.tick && e.actor.id==seen.id && e.actor.kind==seen.kind &&
            e.actor.generation==seen.generation && e.actor.registration==seen.registration;
    }
    std::unordered_map<uint32_t,Stamp> display;
    const YR_ReferencesV1* refs{};
    uint64_t receipt{};
    YR_TechnoRefV1 pending{};
    int pendingTick{};
    uint32_t mask{},detectionMask{};
    void resetDisplay() noexcept {
        display.clear();mask=detectionMask=0;pending={};seenTick=-1;hasCloaked=false;
    }
    bool hidden(const YR_BEventV1& e,bool hideTrails) const noexcept {
        if ((!hideTrails && !hasCloaked) || !refs || display.empty() || e.instance<=0) return false;
        const auto it=display.find(unsigned(e.instance)&4095);
        if (it==display.end() || it->second.type!=e.type_index || (!hideTrails && !it->second.hiddenByCloak)) return false;
        const auto& key=it->second.ref;
        if (key.id!=e.instance || (e.owner.generation && key.generation!=e.owner.generation)) return false;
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
        std::vector<uint64_t> leases;
        bool hasAttached{}; // derived from leases, never separately persisted
    };
    // Bullet and VoxelAnim are not Technos. Their IDs come from the same
    // persistent scenario ID allocator, not pointer swizzles or heap slots.
    // Only synchronized Anim.While needs anchors across save/load. Keep
    // these out of the local (fog and user-preference dependent) queues.
    struct FreeBook {
        struct Record {
            int32_t id,tick;
            uint32_t type,flags; // high bit of type marks debris, flags store ordinal/count
            Point last;
        };
        static_assert(sizeof(Record)==28);
        static constexpr uint32_t version=1,limit=1024,bytes=8+limit*sizeof(Record);
        struct Entry {int32_t tick;uint32_t type;std::vector<Point> anchors;uint64_t hash{};};
        std::map<int,Entry> live;
        uint32_t used{};
        uint64_t digest{};
        bool shots{};
        void clear() noexcept {live.clear();used=0;digest=0;}
        void retire(int id) noexcept {
            if (live.empty()) return;
            auto old=live.find(id);
            if (old==live.end()) return;
            used-=uint32_t(old->second.anchors.size());digest^=old->second.hash;live.erase(old);
        }
        static uint64_t seed(int id,const Entry& t) noexcept {
            return Animated::mix(Animated::mix(uint32_t(id),t.type),uint32_t(t.tick));
        }
        static uint64_t add(uint64_t h,Point p) noexcept {
            return Animated::mix(Animated::mix(Animated::mix(h,p.x),p.y),p.z);
        }
        bool save(uint8_t* data) const noexcept {
            if (used>limit) return false;
            std::memcpy(data,&version,4);std::memcpy(data+4,&used,4);data+=8;
            uint32_t n=0;
            // Save only: serialize live animation anchors in stable ID order.
            for (const auto& [id,t]:live) {
                const auto count=uint32_t(t.anchors.size());
                if (!count || count>32 || n+count>used) return false;
                for (uint32_t i=0;i<count;++i) {
                    Record r{id,t.tick,t.type,i|((count-1)<<5),t.anchors[i]};
                    std::memcpy(data,&r,sizeof(r));data+=sizeof(r);
                }
                n+=count;
            }
            std::memset(data,0,(limit-n)*sizeof(Record));
            return n==used;
        }
        static bool read(const uint8_t* data,bool enabled,FreeBook* out=nullptr) noexcept try {
            uint32_t v,n;
            std::memcpy(&v,data,4);std::memcpy(&n,data+4,4);data+=8;
            if (v!=version || n>limit || (n && !enabled)) return false;
            FreeBook restored;
            int previous=0;
            // Validate the same ordered prefix on both the dry and restore
            // passes. Only commit after the final complete group.
            for (uint32_t i=0;i<n;) {
                Record head{};
                std::memcpy(&head,data,sizeof(head));
                const auto count=1+(head.flags>>5);
                if (head.id<=previous || head.tick<0 || count>32 || count>n-i) return false;
                previous=head.id;
                Entry t{head.tick,head.type};
                if (out) {t.anchors.resize(count);t.hash=seed(head.id,t);}
                for (uint32_t j=0;j<count;++j) {
                    Record r{};
                    std::memcpy(&r,data,sizeof(r));data+=sizeof(r);
                    if (r.id!=head.id || r.tick!=head.tick || r.type!=head.type ||
                        r.flags!=(j|((count-1)<<5))) return false;
                    if (out) {t.anchors[j]=r.last;t.hash=add(t.hash,r.last);}
                }
                if (out) {
                    restored.digest^=t.hash;
                    restored.live.emplace_hint(restored.live.end(),head.id,std::move(t));
                }
                i+=count;
            }
            const auto* end=data+(limit-n)*sizeof(Record);
            while (data!=end) if (*data++) return false;
            if (out) {out->live.swap(restored.live);out->used=n;out->digest=restored.digest;}
            return true;
        } catch (...) {return false;}
    } free;
    std::map<int,Track> actors;
    uint32_t used{};
    uint64_t digest{};
    struct Saved {
        YR_SavedActorV1 actor;
        int32_t type,slot,owner,tick;
        uint32_t flags;
        Point last;
        uint64_t lease;
    };
    static_assert(sizeof(Saved)==48);
    static constexpr uint32_t version=2,limit=4096,bytes=8+limit*sizeof(Saved);
    static constexpr uint32_t valid=1u<<10,moving=1u<<11;
    bool needsAttached(int id) const noexcept {
        if (attached.contains(id)) return true;
        const auto it=actors.find(id);return it!=actors.end() && it->second.hasAttached;
    }
    void clearAttached() noexcept {attached.clear();resolved.clear();}
    void clear() noexcept {actors.clear();free.clear();attached.clear();resolved.clear();used=0;digest=0;resetDisplay();}
    void forget(int id) noexcept {attached.erase(id);retire(id);}
    static bool same(const Mount& a,const Mount& b) noexcept {
        return a.flh.x==b.flh.x && a.flh.y==b.flh.y && a.flh.z==b.flh.z && a.length==b.length &&
            a.turret==b.turret && a.vertical==b.vertical && a.cloak==b.cloak && a.pod==b.pod &&
            a.hideable==b.hideable && a.detect==b.detect && a.lease==b.lease && ((a.shared && a.shared==b.shared) ||
            (a.starts()==b.starts() && a.steps()==b.steps() && a.stops()==b.stops()));
    }
    void setAttached(const YR_TechnoRefV1& ref,int type,List extra) {
        auto old=actors.find(ref.id);
        const auto previous=attached.find(ref.id);
        if (extra.empty() && previous==attached.end() && (old==actors.end() || !old->second.hasAttached)) return;
        const auto cfg=types.find(uint64_t(type)*4+ref.kind);
        List mounts=cfg==types.end() ? List{} : cfg->second;
        const size_t intrinsic=mounts.size();
        for (auto& mount:extra) mounts.push_back(std::move(mount));
        unsigned budget=0;
        for (const auto& mount:mounts) budget+=unsigned(!mount.starts().empty() || !mount.stops().empty())+unsigned(!mount.steps().empty());
        // Public replies have 32 rows and the persistent book has a global
        // anchor budget. Decline only the AE addition, preserving native art.
        if (mounts.size()>32 || budget>32 ||
            (old!=actors.end() && used-old->second.anchors.size()+mounts.size()>limit)) {
            mounts.resize(intrinsic);extra.clear();
        }
        std::vector<uint64_t> leases;leases.reserve(mounts.size());
        for (const auto& mount:mounts) leases.push_back(mount.lease);
        if (old!=actors.end() && (old->second.ref.generation!=ref.generation ||
            old->second.ref.registration!=ref.registration || old->second.ref.kind!=ref.kind || old->second.type!=type)) {
            retire(ref.id);old=actors.end();
        }
        bool changed=old!=actors.end() && old->second.leases!=leases;
        if (old!=actors.end() && previous!=attached.end() && !changed) {
            const auto& prior=previous->second.mounts;
            changed=prior.size()!=mounts.size();
            for (size_t i=0;!changed && i<mounts.size();++i) changed=!same(prior[i],mounts[i]);
        }
        if (old!=actors.end() && changed) {
            auto& track=old->second;
            // Membership changes cannot reset surviving mounts: that would
            // replay their Start animations and lose distance since last emission.
            // Build an index only on a committed local mount change (<=32),
            // never scan other actors or rebuild it on motion/render ticks.
            std::unordered_map<uint64_t,size_t> byLease;
            for (size_t i=0;i<track.leases.size();++i) if (track.leases[i]) byLease.emplace(track.leases[i],i);
            std::vector<Anchor> anchors(mounts.size());
            for (size_t i=0;i<mounts.size();++i) {
                size_t prior=track.anchors.size();
                if (!leases[i]) {if (i<track.leases.size() && !track.leases[i]) prior=i;}
                else if (const auto found=byLease.find(leases[i]);found!=byLease.end()) prior=found->second;
                if (prior<track.anchors.size() && (previous==attached.end() ||
                    (prior<previous->second.mounts.size() && same(previous->second.mounts[prior],mounts[i])))) anchors[i]=track.anchors[prior];
            }
            digest^=track.hash;used-=uint32_t(track.anchors.size());
            track.anchors=std::move(anchors);track.leases=leases;track.hasAttached=!extra.empty();
            used+=uint32_t(track.anchors.size());track.hash=begin(track);
            for (size_t i=0;i<track.anchors.size();++i) track.hash=add(track.hash,track.anchors[i],track.leases[i]);
            digest^=track.hash;
            if (track.anchors.empty()) retire(ref.id);
        }
        if (extra.empty()) attached.erase(ref.id);
        else attached.insert_or_assign(ref.id,Attachment{ref,type,std::move(mounts)});
    }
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
    static uint64_t add(uint64_t h,const Anchor& a,uint64_t lease=0) noexcept {
        h=mix(mix(h,uint32_t(lease)),uint32_t(lease>>32));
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
            if (!n || n>32 || t.leases.size()!=n || written+n>used || api.persist(&t.ref,&r.actor)!=1 ||
                r.actor.id!=id || r.actor.kind!=t.ref.kind) return false;
            for (uint32_t i=0;i<n;++i) {
                const auto& a=t.anchors[i];
                r.flags=i|((n-1)<<5)|(a.valid ? valid : 0)|(a.moving ? moving : 0);
                r.last=a.last;r.lease=t.leases[i];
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
                generation=a.generation;t.anchors.resize(count);t.leases.resize(count);t.hash=begin(t);
            }
            std::unordered_map<uint64_t,bool> seenLeases;
            bool attachedSeen=false;
            for (uint32_t j=0;j<count;++j) {
                Saved r{};
                std::memcpy(&r,data,sizeof(r));data+=sizeof(r);
                if (std::memcmp(&r,&first,offsetof(Saved,flags)) ||
                    (r.flags&~(valid|moving))!=(j|((count-1)<<5)) ||
                    (!(r.flags&valid) && (r.last.x || r.last.y || r.last.z)) ||
                    (r.lease && !seenLeases.emplace(r.lease,true).second) || (!r.lease && attachedSeen)) return false;
                attachedSeen|=r.lease!=0;
                if (out) {
                    auto& a=t.anchors[j];
                    a={r.last,bool(r.flags&valid),bool(r.flags&moving)};
                    t.leases[j]=r.lease;t.hasAttached|=r.lease!=0;t.hash=add(t.hash,a,r.lease);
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
