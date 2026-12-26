// SPDX-License-Identifier: GPL-3.0-or-later
// Mix WarheadType/Detonate.cpp ApplyCrit. Native BlastDraws owns the
// per-detonation sample. No target, random state or action crosses callbacks.
namespace CriticalHit {
using Text::detail::EqualIgnoreCase;

void bind(HitOrders& h,const Rules& c,int index) {
    const auto chance=c.real("Crit.Chance",0.,0.,1.);
    if (!(chance>0.)) return;
    const Rules defaults{c.ini,"CombatDamage"};
    auto flag=[&](const char* key){return c.flag(key,defaults.flag(key,0))!=0;};
    HitOrders::Crit rule;
    rule.power=flag("Crit.ExtraDamage.ApplyFirepowerMult");
    rule.suppress=flag("Crit.SuppressWhenIntercepted");
    rule.onTarget=flag("Crit.AnimOnAffectedTargets");
    rule.createAll=c.flag("Crit.AnimList.CreateAll",0)!=0;
    rule.pick=c.flag("Crit.AnimList.PickRandom",0)!=0 || c.flag("EMEffect",0)!=0;
    rule.targets=WeaponFilter::Mask(c,"Crit.AffectsTarget",WeaponFilter::List::Targets,63);
    rule.houses=WeaponFilter::Mask(c,"Crit.AffectsHouse",WeaponFilter::List::Houses,15);
    auto names=[&](const char* key,auto& rows) {
        if (SuperPlans::list(c,key,[&](std::string_view v,unsigned) {
            char name[96]{};
            if (!Text::ParseName(v,name)) return false;
            rows.emplace_back(name);return true;
        },YR_B_MAX_ACTIONS)!=Result::Applied) rows.clear();
    };
    names("Crit.AnimList",rule.animations);
    names("Crit.ActiveChanceAnims",rule.active);
    rule.chance=chance;
    rule.above=c.real("Crit.AffectsAbovePercent",0.,0.,1.);
    rule.below=c.real("Crit.AffectsBelowPercent",1.,0.,1.);
    rule.perTarget=flag("Crit.ApplyChancePerTarget");
    rule.damage=c.number("Crit.ExtraDamage",0,INT_MIN,INT_MAX);
    if (rule.damage==INT_MIN) return;
    char name[96]{};
    const auto wh=c.text("Crit.Warhead",name);
    if (wh==Result::Invalid) return;
    if (wh==Result::Applied && !EqualIgnoreCase(name,"<none>") && !EqualIgnoreCase(name,"none")) {
        if (!*name || !_stricmp(name,c.section)) return;
        rule.warhead=name;
        rule.full=c.flag("Crit.Warhead.FullDetonation",1)!=0;
    } else if (rule.damage<=0 && rule.animations.empty() && rule.active.empty()) return;
    h.crits.emplace(index,std::move(rule));
}

void bindType(HitOrders& h,const Rules& c,uint64_t key) {
    if (h.crits.empty() || h.critInvalid) return;
    HitOrders::Ability a;
    if (c.flag("ImmuneToCrit",0)) a.immune=7;
    // One pass over this configured type's ability tokens, never over live
    // objects. Veteran abilities remain in effect for elite units.
    auto read=[&](const char* name,unsigned mask) {
        return SuperPlans::list(c,name,[&](std::string_view token,unsigned) {
            if (EqualIgnoreCase(token,"critimmune")) a.immune|=mask;
            if (EqualIgnoreCase(token,"critchance")) a.boost|=mask;
            return true;
        },256)!=Result::Invalid;
    };
    if (!read("VeteranAbilities",6) || !read("EliteAbilities",4)) {h.critInvalid=true;return;}
    if (a.boost) {
        const auto scale=Rules{c.ini,"General"}.real("VeteranCritChance",1.,-DBL_MAX,DBL_MAX);
        a.multiplier=(std::max)(0.,c.real("VeteranCritChance",scale,-DBL_MAX,DBL_MAX));
        h.hasBoost=true;
    }
    if (a.immune || a.boost) h.abilities.insert_or_assign(key,a);
    else h.abilities.erase(key);
}

bool lookup(const State& s,const YR_TechnoRefV1& ref,HitOrders::Ability& out) {
    const auto& types=s.hitOrders.abilities;
    if (types.empty()) return true;
    YR_TechnoSnapshotV1 t{};
    if (!s.reader || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read)+sizeof(s.reader->read) ||
        !s.reader->read || unsigned(ref.kind)>YR_TECHNO_BUILDING ||
        s.reader->read(&ref,YR_TECHNO_ANY_TYPE,&t)!=YR_TECHNO_OK || t.type_index<0 || t.strength<=0)
        return false;
    const auto found=types.find(uint64_t(t.type_index)*4+ref.kind);
    if (found!=types.end()) out=found->second;
    return true;
}

int32_t append(State& s,const YR_BEventV1& e,int index,const HitOrders::Crit& r,const YR_BActorStateV1& victim,
               const YR_BTargetFactsV1& facts,HitOrders::Samples& rolls,unsigned& n) {
    auto& h=s.hitOrders;
    if (h.critInvalid || n>=YR_B_MAX_ACTIONS || !e.owner.generation || e.owner.slot<0 || e.owner.id<0)
        return YR_B_PASS;
    int wh=index,projectile=0;
    if (!r.warhead.empty()) {
        wh=s.ops->asset(e.owner.generation,YR_TYPE_WARHEAD,r.warhead.c_str(),-1);
        if (wh<0 || wh==index) return YR_B_PASS;
        if (r.full) {
            projectile=s.ops->asset(e.owner.generation,YR_TYPE_BULLET,"<none>",-1);
            if (projectile<0) return YR_B_PASS;
        }
    }
    double chance=r.chance;
    if (h.hasBoost && e.actor.registration) {
        HitOrders::Ability a;
        if (!lookup(s,e.actor,a)) return YR_B_PASS;
        if (a.boost) {
            YR_BActorStateV1 firer{};
            auto& base=firer.launcher.base;
            base.struct_size=sizeof(firer);
            if (s.ops->actor(&e.actor,-1,&base)!=1 || base.struct_size<sizeof(firer) ||
                unsigned(firer.rank)>2 || !firer.active || firer.limbo || base.strength<=0) return YR_B_PASS;
            if (a.boost&(1u<<firer.rank)) chance*=a.multiplier;
        }
    }
    const auto flags=e.data.trigger_plan.flags;
    if (!(chance>0.) || (r.suppress && (flags&YR_B_CRIT_INTERCEPTED))) return YR_B_PASS;
    auto art=[&](const auto& names,bool active) {
        if (names.empty()) return;
        const unsigned first=n;
        for (const auto& name:names) {
            if (n+1>=YR_B_MAX_ACTIONS) break; // keep space for damage
            const int slot=s.ops->asset(e.owner.generation,YR_TYPE_ANIM,name.c_str(),-1);
            if (slot<0) continue;
            auto& a=h.actions[n++];
            a={sizeof(a),uint32_t(active ? YR_B_CHANCE_ANIM : YR_B_CRIT_ANIM)};
            a.index=slot;a.damage=!active && r.onTarget;
            if (!active && !r.createAll && !r.pick) break;
        }
        if (active || (!r.createAll && r.pick))
            for (unsigned i=first;i<n;++i) h.actions[i].distance=int(n-i);
    };
    art(r.active,true);
    if (!rolls.hit(e,true,!r.perTarget,chance)) return YR_B_PASS;
    // Mix draws before testing critical immunity or the critical HP band.
    // A shield's immunity is not implied by the unit type.
    HitOrders::Ability target;
    const auto& base=victim.launcher.base;
    const double hp=double(base.strength)/victim.maximum;
    if (hp<=r.above || hp>r.below || (flags&YR_B_CRIT_SHIELDED) || !lookup(s,e.target,target) ||
        (target.immune&(1u<<victim.rank))) return YR_B_PASS;
    const int relation=e.owner.id==base.owner.id ? WeaponFilter::Owner : facts.allied ? WeaponFilter::Ally : WeaponFilter::Enemy;
    const int kind=e.target.kind==YR_TECHNO_INFANTRY ? WeaponFilter::Infantry :
        e.target.kind==YR_TECHNO_BUILDING && !(flags&YR_B_CRIT_STRANGE) ? WeaponFilter::Building : WeaponFilter::Unit;
    if (!r.targets || !(r.houses&relation) || ((r.targets&WeaponFilter::Contents) && !(r.targets&kind)) ||
        ((flags&YR_B_CRIT_SURFACE) && (r.targets&3) && !(r.targets&((flags&YR_B_CRIT_WATER) ? 2 : 1)))) return YR_B_PASS;
    art(r.animations,false);
    if (r.warhead.empty() && r.damage<=0) return YR_B_SET;
    int damage=r.damage;
    if (r.power && e.actor.registration) {
        YR_BLauncherV1 src{};
        src.base.struct_size=sizeof(src);
        if (s.ops->actor(&e.actor,-1,&src.base)==1 && src.base.struct_size>=sizeof(src)) {
            const double scaled=damage*src.firepower*src.veteran;
            if (std::isfinite(scaled)) damage=int(std::clamp(scaled,double(INT_MIN+1),double(INT_MAX)));
        }
    }
    auto& a=h.actions[n++];
    a={sizeof(a),uint32_t(r.warhead.empty() ? YR_B_DIRECT : r.full ? YR_B_FULL_WARHEAD : YR_B_SPLASH)};
    a.index=wh;a.distance=projectile;a.damage=damage;
    a.source=e.actor;a.target=e.target;a.owner=e.owner;a.position=e.position;
    return YR_B_SET;
}
} // namespace CriticalHit
