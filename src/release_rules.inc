// SPDX-License-Identifier: GPL-3.0-or-later
// Mix WarheadType/Detonate.cpp and Hooks.cpp. The engine owns the live
// control links, sounds, capture transaction and parasite references.
bool MobileTypeSet(State& s,const Rules& c,const char* key,std::unordered_set<int>& types) {
    // Resolve the listed IDs once at configuration time against the shared
    // catalog index. No type lists or object collections walk during damage.
    return YRpp::Ini::Read<4096>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view v) {
            if (!IndexTypes(s)) return false;
            std::unordered_set<int> layer;
            for (;;) {
                const auto comma=v.find(',');
                const auto id=YRpp::Ini::Trim(v.substr(0,comma));
                if (id.empty() || id.size()>=128) return false;
                const auto it=s.byName.find(Fold(id));
                if (it==s.byName.end() || it->second<0) return false;
                layer.insert(it->second);
                if (comma==v.npos) break;
                v.remove_prefix(comma+1);
            }
            types.swap(layer);
            return true;
        })!=Result::Invalid;
}
void BindRelease(State& s,const Rules& c,int index,int silent) {
    ReleaseRule p;
    if (s.parasiteExit && MobileTypeSet(s,c,"RemoveParasite.Allow",p.allow) &&
        MobileTypeSet(s,c,"RemoveParasite.Disallow",p.deny)) p.expel=c.flag("RemoveParasite",-1);
    else {p.allow.clear();p.deny.clear();}
    const bool remove=(s.releaseHit || s.changeHit) && c.flag("RemoveMindControl",0);
    const bool freeVictim=remove && c.flag("RemoveMindControl.OnVictim",1);
    const bool change=s.changeHit && c.flag("ChangeOwner",0);
    if (s.releaseHit && remove) {
        if (freeVictim) {
            p.flags|=YR_B_FREE_VICTIM;
            if (c.flag("RemoveMindControl.Silent",silent)) p.flags|=YR_B_FREE_QUIET;
        }
        if (c.flag("RemoveMindControl.OnController",0)) p.flags|=YR_B_FREE_CONTROLLED;
    }
    if (s.releaseHit && c.flag("RemoveDisguise",0)) p.flags|=YR_B_CLEAR_DISGUISE;
    if (change) {
        p.capture=c.flag("ChangeOwner.SetAsMindControl",0) ? 2 : 1;
        char id[128]{};
        if (p.capture==2 && c.text("ChangeOwner.MindControlAnim",id)==Result::Applied && IndexAnims(s,c.ini)) {
            const auto it=s.animNames.find(Fold(id));
            if (it!=s.animNames.end()) p.ring=it->second;
        }
    }
    if (s.changeHit)
        Conversion::bind(s,c,15,p.convert);
    if ((p.flags || p.capture || p.convert.mask) && !ReadAffect(c,p.filter))
        p.flags=p.capture=p.convert.mask=0;
    if (p.flags || p.capture || p.convert.mask || p.expel>=0 || !p.allow.empty() || !p.deny.empty())
        s.releases.insert_or_assign(index,std::move(p));
}
bool ReleaseAllowed(const State& s,const YR_BEventV1& e,int index,const PhobosScale::Hit& p,int* relation=nullptr) {
    const auto victim=e.data.hit_transfer.victim;
    const bool qualified=e.data.hit_transfer.flags==YR_B_CRIT_PREQUALIFIED;
    const auto same=[](YR_BHouseV1 a,YR_BHouseV1 b) {
        return a.id==b.id && a.generation==b.generation && a.slot==b.slot;
    };
    if (victim.generation!=e.target.generation || victim.id<0 || victim.slot<0 ||
        (e.owner.generation && e.owner.generation!=victim.generation)) return false;
    const bool source=e.owner.generation && e.owner.id>=0;
    if (qualified && !relation) return true;
    if (!qualified) {
        if (p.invoker && (!e.actor.registration ? p.ignore :
            (e.actor.generation!=e.target.generation || (e.actor.registration==e.target.registration)==p.reverse)))
            return false;
        YR_BActorStateV1 a{};
        auto& r=a.launcher.base;r.struct_size=sizeof(a);
        if (s.ops->actor(&e.target,-1,&r)!=1 || r.struct_size<sizeof(a) || !same(r.owner,victim) ||
            !a.active || a.limbo || a.sinking || a.warping || r.strength<=0 || a.maximum<=0 ||
            unsigned(a.rank)>2 || !(p.ranks&(1<<a.rank))) return false;
        const double hp=double(r.strength)/a.maximum;
        if (hp<=p.above || hp>p.below) return false;
        if (source && !p.harmless && r.mission==23) return false;
        if (source && !p.neutral) {
            YR_OwnerInfoV1 info{};
            if (!s.reader || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_owner)+sizeof(s.reader->read_owner) ||
                !s.reader->read_owner || s.reader->read_owner(&e.target,&info)!=YR_TECHNO_OK ||
                (info.flags&YR_OWNER_NEUTRAL_ID)) return false;
        }
    }
    YR_BTargetDetailsV1 facts{{sizeof(facts)}};
    auto& f=facts.base;
    if (s.ops->target_facts(source ? e.owner:victim,nullptr,&e.target,-1,index,&f)!=1 ||
        f.struct_size<sizeof(facts) || f.warping || !same(f.owner,victim)) return false;
    if (!qualified && source && !(same(e.owner,victim) ? p.owner : f.allied ? p.allies : p.enemies)) return false;
    if (relation) *relation=!source ? 0 : same(e.owner,victim) ? 1 : f.allied ? 2 : 3;
    return qualified || !p.verses || (facts.verses_nonzero==1 && (f.air ? p.air : p.ground));
}
bool ValidHitTarget(const YR_BEventV1& e) noexcept {
    // The projectile can outlive its source. A supplied source or owner,
    // however, must belong to the recipient's current session.
    const auto generation=e.target.generation;
    return generation && e.target.registration && e.target.id>0 &&
        unsigned(e.target.kind)<=YR_TECHNO_BUILDING &&
        (!e.actor.registration || e.actor.generation==generation) &&
        (!e.owner.generation || e.owner.generation==generation);
}
int32_t __cdecl ReleaseDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        !ValidHitTarget(*e) || e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.strikeReady || s.releases.empty() || !s.ops || !s.ops->asset) return YR_B_PASS;
    const auto index=s.ops->asset(e->target.generation,YR_TYPE_WARHEAD,nullptr,e->type_index);
    const auto it=s.releases.find(index);
    if (it==s.releases.end()) return YR_B_PASS;
    const auto& p=it->second;
    // Older V1 hosts retain the attacker's house after freeing the victim
    // and cannot carry the original eligibility through a transfer.
    if (e->stage==YR_B_HIT_CHANGE && e->data.hit_transfer.flags!=YR_B_CRIT_PREQUALIFIED &&
        ((p.flags&YR_B_FREE_VICTIM) || (e->kind==3 && p.capture))) return YR_B_PASS;
    if (e->stage==YR_B_PARASITE_EXIT && s.parasiteExit) {
        if (p.expel<0 && p.allow.empty() && p.deny.empty()) return YR_B_PASS;
        bool permit=p.expel<0 ? e->data.hit_policy.amount<0 : p.expel!=0;
        if (permit && (!p.allow.empty() || !p.deny.empty())) {
            // PARASITE_EXIT.kind is the native RTTI, not YR_TECHNO_*.
            const int k=e->kind==1 ? YR_TECHNO_UNIT : e->kind==2 ? YR_TECHNO_AIRCRAFT :
                e->kind==15 ? YR_TECHNO_INFANTRY : -1;
            if (k<0 || unsigned(e->instance)>INT_MAX/4) return YR_B_PASS;
            const int key=e->instance*4+k;
            permit=!p.deny.contains(key) && (p.allow.empty() || p.allow.contains(key));
        }
        out->value=permit;
    } else if (e->stage==YR_B_HIT_RELEASE && s.releaseHit) {
        int flags=p.flags&e->kind&(YR_B_FREE_VICTIM|YR_B_FREE_CONTROLLED|YR_B_CLEAR_DISGUISE);
        if (!flags || !ReleaseAllowed(s,*e,index,p.filter)) return YR_B_PASS;
        if (flags&YR_B_FREE_VICTIM) flags|=p.flags&YR_B_FREE_QUIET;
        out->value=flags;
    } else if (e->stage==YR_B_HIT_CHANGE && s.changeHit && e->kind==3 && p.convert.mask) {
        if (e->target.kind>YR_TECHNO_AIRCRAFT || !(p.convert.mask&(1<<e->target.kind)) ||
            unsigned(e->instance)>INT_MAX/4 ||
            (e->owner.generation && e->owner.id>=0 && e->owner.slot<0)) return YR_B_PASS;
        int relation=0;
        if (!ReleaseAllowed(s,*e,index,p.filter,&relation)) return YR_B_PASS;
        const int to=Conversion::choose(s,p.convert,e->target,e->instance,relation);
        if (to<0) return YR_B_PASS;
        out->value=to;
    } else if (e->stage==YR_B_HIT_CHANGE && s.changeHit && p.capture && e->owner.generation==e->target.generation &&
        e->owner.id>=0 && e->owner.slot>=0) {
        if (e->kind==1 && ReleaseAllowed(s,*e,index,p.filter)) out->value=p.capture;
        else if (e->kind==2 && p.capture==2 && p.ring>=0) {
            // This callback follows Captured(), which can dispatch nested
            // ownership changes. hit_policy.victim still names the old house.
            // Resolve only this target, never cache the previous hit.
            YR_BActorStateV1 now{};
            auto& live=now.launcher.base;
            live.struct_size=sizeof(now);
            if (!s.ops->actor || s.ops->actor(&e->target,-1,&live)!=1 || live.struct_size<sizeof(now) ||
                !now.active || now.limbo || now.sinking || now.warping || live.strength<=0 ||
                live.owner.generation!=e->owner.generation || live.owner.id!=e->owner.id ||
                live.owner.slot!=e->owner.slot) return YR_B_PASS;
            out->value=p.ring;
        }
        else return YR_B_PASS;
    } else return YR_B_PASS;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
