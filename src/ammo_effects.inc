// SPDX-License-Identifier: GPL-3.0-or-later
void BindAmmoEffects(State& s,const Rules& c,int index) {
    auto& a=s.ammoEffects;
    if (!a.depth && !a.field && !a.direct) return;
    AmmoEffects::Rule r;
    r.underground=c.flag("AffectsUnderground",0)!=0;
    r.change=c.number("Ammo",0,INT_MIN,INT_MAX);
    if (!r.underground && !r.change) return;
    r.cylinder=c.flag("CellSpread.Cylinder",0)!=0;
    r.detonate=c.flag("ApplyPerTargetEffectsOnDetonate",
        Rules{c.ini,"CombatDamage"}.flag("ApplyPerTargetEffectsOnDetonate",1))!=0;
    if (r.change && !ReadAffect(c,r.filter)) r.change=0;
    if (r.change || r.underground) a.rules.emplace(index,r);
}
// Read the registered object at the moment of the effect. The event may
// be nested, and the initial shooter or the previous owner may be gone.
bool AcceptEffect(const State& s,const YR_BEventV1& e,int index,const PhobosScale::Hit& f,
                  YR_BHouseV1 recipient,YR_BActorStateV1& current,YR_BTargetFactsV1* geometry=nullptr,bool qualified=false) {
    const auto& t=e.target;
    if (!t.registration || !t.generation || !s.ops || !s.ops->actor ||
        (e.owner.generation && e.owner.generation!=t.generation) ||
        (e.actor.registration && e.actor.generation!=t.generation) ||
        (!qualified && f.invoker && (!e.actor.registration ? f.ignore : ((e.actor.id==t.id && e.actor.registration==t.registration)==f.reverse))))
        return false;
    auto& base=current.launcher.base;
    base.struct_size=sizeof(current);
    if (s.ops->actor(&t,-1,&base)!=1 || base.struct_size<sizeof(current) || !current.active ||
        current.limbo || current.sinking || current.warping || current.maximum<=0 || base.strength<=0 ||
        base.owner.generation!=t.generation || recipient.generation!=t.generation ||
        recipient.slot!=base.owner.slot || recipient.id!=base.owner.id) return false;
    const double hp=double(base.strength)/current.maximum;
    if (unsigned(current.rank)>2 ||
        (!qualified && (hp<=f.above || hp>f.below || !(f.ranks&(1<<current.rank))))) return false;
    const bool owned=e.owner.id>=0 && e.owner.slot>=0 && e.owner.generation;
    if (qualified && !geometry) return true;
    if (!qualified && owned && !f.harmless && (base.mission<0 || base.mission==23)) return false;
    if (!qualified && owned && !f.neutral) {
        YR_OwnerInfoV1 owner{};
        if (!s.reader || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_owner)+sizeof(s.reader->read_owner) ||
            !s.reader->read_owner || s.reader->read_owner(&t,&owner)!=YR_TECHNO_OK ||
            (owner.flags&YR_OWNER_NEUTRAL_ID)) return false;
    }
    if (!owned && !f.verses && !geometry) return true;
    if (s.ops->struct_size<offsetof(YR_BOperationsV1,target_facts)+sizeof(s.ops->target_facts) || !s.ops->target_facts) return false;
    YR_BTargetDetailsV1 detail{};
    auto& facts=detail.base;
    facts.struct_size=sizeof(detail);
    if (s.ops->target_facts(owned ? e.owner : recipient,nullptr,&t,-1,index,&facts)!=1 ||
        facts.struct_size<sizeof(facts) || facts.warping || facts.owner.slot!=recipient.slot ||
        facts.owner.id!=recipient.id || facts.owner.generation!=recipient.generation) return false;
    if (!qualified && owned && !(e.owner.id==recipient.id ? f.owner : facts.allied ? f.allies : f.enemies)) return false;
    if (geometry) *geometry=facts;
    return qualified || !f.verses || (facts.struct_size>=sizeof(detail) && detail.verses_nonzero && (facts.air ? f.air : f.ground));
}
int32_t __cdecl AmmoDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out)) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& a=s.ammoEffects;
    if (!s.strikeReady || a.rules.empty() || !s.ops || !s.ops->asset) return YR_B_PASS;
    if (e->stage==YR_B_BLAST_DEPTH) {
        const auto it=a.rules.find(WarheadOrdinal(s,*e,e->data.hit_policy.warhead));
        if (it==a.rules.end() || !it->second.underground) return YR_B_PASS;
        out->value=it->second.cylinder ? 2 : 1;return YR_B_SET;
    }
    const bool field=e->stage==YR_B_FIELD_AMMO;
    if (!field && e->stage!=YR_B_IMPACT_AMMO) return YR_B_PASS;
    const auto& h=e->data.impact_ammo;
    const auto gen=e->target.generation ? e->target.generation : e->owner.generation;
    if (h.warhead<0 || !gen) return YR_B_PASS;
    const int id=s.ops->asset(gen,YR_TYPE_WARHEAD,nullptr,h.warhead);
    const auto it=a.rules.find(id);
    if (it==a.rules.end() || !it->second.change) return YR_B_PASS;
    const auto& r=it->second;
    const bool qualified=h.flags==YR_B_CRIT_PREQUALIFIED;
    if (field) {
        if (!r.detonate || !(h.spread>0.f) || !std::isfinite(h.spread)) return YR_B_PASS;
        const int mode=r.cylinder ? YR_B_FIELD_CYLINDER : YR_B_FIELD_SPHERE;
        if (e->kind==YR_B_FIELD_QUERY) {out->value=mode;return YR_B_SET;}
        if (e->kind!=mode) return YR_B_PASS;
    } else if (e->kind==YR_B_POINT_HIT) {
        if (!r.detonate || !(h.spread<=0.f)) return YR_B_PASS;
        // TargetEffects::Detonate already applied the original bullet (<64)
        // or DamageAreaTarget (<=64) gate before transfer and conversion.
        if (!qualified) {
            if (h.layer<0) return YR_B_PASS;
            const double x=double(h.projectile.x)-h.location.x,y=double(h.projectile.y)-h.location.y;
            const double z=r.cylinder ? 0. : double(h.projectile.z)-h.location.z;
            if (x*x+y*y+z*z>=4096.) return YR_B_PASS;
        }
    } else if (e->kind!=YR_B_CONTACT || r.detonate || !h.damage) return YR_B_PASS;
    if (e->original<0 || h.capacity<=0 || !e->target.registration) return YR_B_PASS;
    YR_BActorStateV1 live{};
    if (!AcceptEffect(s,*e,id,r.filter,h.recipient,live,nullptr,qualified) ||
        live.launcher.base.ammo!=e->original) return YR_B_PASS;
    if (!qualified && !field && e->kind==YR_B_POINT_HIT &&
        !(live.underground ? r.underground : h.airborne ? r.filter.air : r.filter.ground)) return YR_B_PASS;
    out->value=int(std::clamp<int64_t>(int64_t(e->original)+r.change,0,h.capacity));
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
