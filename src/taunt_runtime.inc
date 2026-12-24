// SPDX-License-Identifier: GPL-3.0-or-later
// Mix AttachEffectClass::ProcessTaunts. Only accepted, still-owned orders
// can later be released. Never retain the callback's borrowed record.
using PhobosTaunt::Ref;
using PhobosTaunt::same;
using LayerRow=YR_BLayerRecordV1;
bool ReadLayer(PhobosTaunt::Runtime& t,int ordinal,LayerRow& row) {
    row={sizeof(row)};
    if (t.api->ordered_layer(ordinal,&row)!=1 || row.struct_size<sizeof(row) ||
        row.count>INT_MAX) return false;
    return ordinal<0 || (row.serial && row.revision==t.revision && row.count==t.count &&
        row.recipient.registration && row.recipient.generation && *row.name && !row.name[63]);
}
const PhobosTaunt::Rule* Emitter(PhobosTaunt::Runtime& t,const LayerRow& row) {
    auto* rule=PhobosAttach::Aura(row.name);
    return rule && t.policies.contains(rule->warhead) ? rule : nullptr;
}
// ReadLayer and TauntEvent cap count at INT_MAX. The high bit of the
// transient ordinal is free until we bind the final carrier on the next
// authorized tick. Repeated moves must retain the original release order.
constexpr uint32_t TauntPending=1u<<31;
void DeferTauntRelease(PhobosTaunt::Runtime& t,uint64_t id,PhobosTaunt::Entry& e) {
    if (e.ordinal&TauntPending) return;
    t.pending.push_back(id);
    e.ordinal|=TauntPending;
}
void AddSource(PhobosTaunt::Runtime& t,const LayerRow& row,uint32_t ordinal) {
    if (!Emitter(t,row)) return;
    auto& e=t.emitters[row.serial];
    e.ordinal=ordinal; // Also clears a stale pending marker on an index rebuild.
    if (e.targets.empty()) e.carrier=row.recipient;
    else if (!same(e.carrier,row.recipient)) DeferTauntRelease(t,row.serial,e);
    t.order.push_back(row.serial);
}
int32_t __cdecl TauntEvent(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e)) return YR_B_PASS;
    auto& t=static_cast<State*>(user)->taunts;
    if (e->stage==YR_B_TARGET_WRITE) t.forget(e->actor);
    if (e->stage!=YR_B_LAYER_INDEX || !t.built) return YR_B_PASS;
    auto* row=e->data.ordered_layer;
    if (t.busy || !row || row->struct_size<sizeof(*row) || !row->serial || row->name[63] ||
        row->revision!=t.revision+1 || row->count>INT_MAX) {
        t.built=false;return YR_B_PASS;
    }
    const auto id=row->serial;
    if (e->kind==YR_B_INDEX_ADD && row->count==t.count+1 &&
        (t.order.empty() || id>t.order.back())) AddSource(t,*row,t.count);
    else if (e->kind==YR_B_INDEX_REMOVE && row->count+1==t.count) {
        if (auto it=t.emitters.find(id);it!=t.emitters.end()) {
            // Source removals only. Compact the suffix to keep the exact
            // numeric rotation cursor. Marker removal never walks emitters.
            auto i=std::lower_bound(t.order.begin(),t.order.end(),id);
            if (i==t.order.end() || *i!=id) {t.built=false;return YR_B_PASS;}
            t.order.erase(i);
            if (it->second.targets.empty()) {
                t.store(id,{});t.emitters.erase(it);
            } else DeferTauntRelease(t,id,it->second);
            if (t.order.empty()) t.round.source=0;
        }
    } else if (e->kind==YR_B_INDEX_MOVE && row->count==t.count) {
        if (auto it=t.emitters.find(id);it!=t.emitters.end()) {
            if (!it->second.targets.empty()) DeferTauntRelease(t,id,it->second);
            else it->second.carrier=row->recipient;
        }
    } else {t.built=false;return YR_B_PASS;}
    t.count=row->count;t.revision=row->revision;
    return YR_B_PASS;
} catch (...) {
    static_cast<State*>(user)->taunts.built=false;
    return YR_B_PASS;
}
struct AuraView {
    State& s;
    PhobosTaunt::Runtime& t;
    uint64_t token;
    Ref carrier{},candidate{};
    YR_BActorStateV1 source{};
    const PhobosTaunt::Policy* policy{};
    uint32_t layers() const {return t.count;}
    uint32_t sources() const {return uint32_t(t.order.size());}
    void store(uint64_t id,PhobosTaunt::Progress p) {if (t.built) t.store(id,p);}
    bool actor(Ref ref,YR_BActorStateV1& a) const {
        a={};
        auto& r=a.launcher.base;r.struct_size=sizeof(a);
        return ref.registration && s.ops->actor(&ref,-1,&r)==1 && r.struct_size>=sizeof(a) &&
            r.owner.generation==ref.generation && r.owner.id>=0;
    }
    static bool live(const YR_BActorStateV1& a) {
        return a.active && a.launcher.base.strength>0 && !a.limbo && !a.sinking &&
            !a.warping && !a.underground && !a.transported;
    }
    bool release(uint64_t id) {
        auto& e=t.emitters.at(id);
        // Only links owned by this emitter. Remove before calling out, so
        // even synchronous TARGET_WRITE cannot unlink a subsequent order.
        while (!e.targets.empty()) {
            Ref target=e.targets.back();
            t.forget(target);
            YR_BActorStateV1 from,to;
            if (actor(target,from) && same(from.target,e.carrier) && actor(e.carrier,to))
                s.ops->override_target(token,YR_B_RELEASE_ATTACK,&target,from.launcher.base.owner,
                    &e.carrier,to.launcher.base.owner);
            if (!t.built) return false;
        }
        return true;
    }
    bool locate(uint64_t id,uint32_t& slot,LayerRow& row) {
        if (slot<t.count && ReadLayer(t,int(slot),row) && row.serial==id) return true;
        // Deletions can shift ordinals. Probe by monotone creation serial
        // only on a cache miss. Never accept an unverified cached ordinal.
        LayerRow meta;
        auto current=[&] {
            return ReadLayer(t,-1,meta) && meta.revision==t.revision && meta.count==t.count;
        };
        if (!current()) return false;
        uint32_t lo=0,hi=t.count;
        while (lo<hi) {
            const auto mid=lo+(hi-lo)/2;
            if (!ReadLayer(t,int(mid),row)) return false;
            if (row.serial==id && current()) {slot=mid;return true;}
            if (row.serial<id) lo=mid+1;else hi=mid;
        }
        return false;
    }
    PhobosTaunt::Source emitter(uint32_t ordinal) {
        const auto id=t.order.at(ordinal);
        auto& e=t.emitters.at(id);
        LayerRow row;
        if (!locate(id,e.ordinal,row)) {t.built=false;return {};}
        auto* rule=Emitter(t,row);
        if (!rule) {t.built=false;return {};}
        if (!same(e.carrier,row.recipient) && !release(id)) return {};
        carrier=e.carrier=row.recipient;
        policy=&t.policies.at(rule->warhead);
        bool active=row.state==YR_B_LIVE_LAYER && actor(carrier,source) && live(source);
        return {id,carrier.id,active,policy->enabled,e.progress,rule};
    }
    LayerRow marked{};
    PhobosTaunt::Marker marker(uint32_t i) {
        if (!t.built || !ReadLayer(t,int(i),marked)) {t.built=false;return {};}
        candidate=marked.recipient;
        return {candidate.id,marked.state==YR_B_LIVE_LAYER,marked.name};
    }
    bool consider(uint64_t id,int) {
        if (!t.built) return false;
        YR_BActorStateV1 a;
        if (candidate.generation!=carrier.generation || !actor(candidate,a) || !live(a)) return true;
        const auto& r=a.launcher.base;
        const auto& p=policy->filter;
        if (r.driver_killed || (!p.harmless && r.mission==23) || (p.invoker && !p.reverse) ||
            a.maximum<=0 || unsigned(a.rank)>2 || !(p.ranks&(1<<a.rank))) return true;
        const double hp=double(r.strength)/a.maximum;
        if (hp<=p.above || hp>p.below) return true;
        if (!p.neutral) {
            YR_OwnerInfoV1 owner{};
            if (!s.reader || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_owner)+sizeof(s.reader->read_owner) ||
                !s.reader->read_owner || s.reader->read_owner(&candidate,&owner)!=YR_TECHNO_OK ||
                (owner.flags&YR_OWNER_NEUTRAL_ID)) return true;
        }
        const auto viewer=source.launcher.base.owner;
        YR_BTargetDetailsV1 facts{{sizeof(facts)}};
        auto& f=facts.base;
        if (s.ops->target_facts(viewer,&carrier,&candidate,-1,policy->index,&f)!=1 ||
            f.struct_size<sizeof(facts) || f.warping || f.owner.id!=r.owner.id ||
            f.owner.generation!=viewer.generation || f.owner.slot!=r.owner.slot ||
            !(viewer.id==f.owner.id ? p.owner : f.allied ? p.allies : p.enemies) ||
            (p.verses && (facts.verses_nonzero!=1 || !(f.air ? p.air : p.ground))) ||
            (facts.protection && !(facts.protection==YR_B_IRON ? policy->iron :
                facts.protection==YR_B_FORCE && policy->force))) return true;
        const auto result=s.ops->override_target(token,YR_B_OVERRIDE_ATTACK,&candidate,r.owner,&carrier,viewer);
        if (!t.built) return false;
        if (result==YR_SIM_SAMPLED && actor(candidate,a) && same(a.target,carrier) &&
            live(a) && !a.launcher.base.driver_killed && actor(carrier,source) && live(source) &&
            source.launcher.base.owner.id==viewer.id && a.launcher.base.owner.id==f.owner.id) {
            t.forget(candidate);t.own(id,candidate);
        }
        return true;
    }
};
void TickTaunt(State& s,uint64_t token,int frame) noexcept {
    auto& t=s.taunts;
    if (!t.api || t.busy || !token || frame<0 || t.round.last==frame ||
        !s.strikeReady || !PhobosAttach::Taunting()) return;
    t.busy=true;
    struct Guard {bool& busy;~Guard(){busy=false;}} guard{t.busy};
    try {
        LayerRow meta;
        if (!ReadLayer(t,-1,meta)) return;
        if (!t.built || meta.revision!=t.revision || meta.count!=t.count) {
            // Only initial activation, restore or missed structural events.
            // Source membership is not exposed separately by the host.
            t.built=false;t.order.clear();t.pending.clear();
            t.revision=meta.revision;t.count=meta.count;
            uint64_t prev=0;
            for (uint32_t i=0;i<t.count;++i) {
                LayerRow row;
                if (!ReadLayer(t,int(i),row) || row.serial<=prev) return;
                prev=row.serial;
                AddSource(t,row,i);
            }
            for (const auto& [id,e]:t.emitters)
                if (!std::binary_search(t.order.begin(),t.order.end(),id)) t.pending.push_back(id);
            t.built=true;
        }
        AuraView view{s,t,token};
        // Structural callbacks are read-only. Release departed sources
        // at the next authorized tick, ahead of issuing any new orders.
        for (auto id:t.pending) {
            if (!t.emitters.contains(id)) continue;
            if (!view.release(id)) return;
            if (!std::binary_search(t.order.begin(),t.order.end(),id)) {
                t.store(id,{});t.emitters.erase(id);
            } else {
                auto& e=t.emitters.at(id);
                e.ordinal&=~TauntPending;
                LayerRow row;
                if (!view.locate(id,e.ordinal,row)) {t.built=false;return;}
                e.carrier=row.recipient;
            }
        }
        t.pending.clear();
        t.round.update(frame,view);
    } catch (...) {t.built=false;}
}
