// SPDX-License-Identifier: GPL-3.0-or-later
// Mix WarheadType/Detonate.cpp ApplyCrit. Native BlastDraws owns the
// per-detonation sample. No target, random state or action crosses callbacks.
namespace CriticalHit {
using Text::detail::EqualIgnoreCase;
int mask(const Rules& c,const char* key,bool houses,int fallback) {
    // Unlike the general weapon helper, "all" must stay the complete enum
    // even when the fallback came from a restrictive deprecated spelling.
    YRpp::Ini::Read<4096>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view text) {
        int bits=0;
        for (;;) {
            const auto end=text.find(',');const auto token=YRpp::Ini::Trim(text.substr(0,end));
            const auto is=[&](const char* name){return EqualIgnoreCase(token,name);};
            if (is("all")) bits|=houses ? 15 : 255;
            else if (is("none")) {}
            else if (houses) {
                if (is("owner") || is("self")) bits|=1;
                else if (is("allies") || is("ally")) bits|=2;
                else if (is("enemies") || is("enemy")) bits|=4;
                else if (is("neutral")) bits|=8;
                else if (is("team")) bits|=3;
                else return false;
            } else {
                if (is("land")) bits|=1;else if (is("water")) bits|=2;
                else if (is("empty")) bits|=4;else if (is("infantry")) bits|=8;
                else if (is("units")) bits|=16;else if (is("buildings")) bits|=32;
                else if (is("aircraft")) bits|=64;else return false;
            }
            if (end==text.npos) break;text.remove_prefix(end+1);
        }
        fallback=bits;return true;
    });
    return fallback;
}

void bind(HitOrders& h,const Rules& c,int index) {
    const auto chance=c.real("Crit.Chance",0.,-DBL_MAX,DBL_MAX);
    const Rules defaults{c.ini,"CombatDamage"};
    auto flag=[&](const char* key){return c.flag(key,defaults.flag(key,0))!=0;};
    HitOrders::Crit rule;
    rule.power=flag("Crit.ExtraDamage.ApplyFirepowerMult");
    rule.suppress=flag("Crit.SuppressWhenIntercepted");
    rule.onTarget=flag("Crit.AnimOnAffectedTargets");
    rule.createAll=c.flag("Crit.AnimList.CreateAll",rule.onTarget ? 0 : c.flag("AnimList.CreateAll",0))!=0;
    rule.pick=c.flag("Crit.AnimList.PickRandom",rule.onTarget ? 0 : c.flag("AnimList.PickRandom",0))!=0 || c.flag("EMEffect",0)!=0;
    rule.targets=mask(c,"Crit.AffectsTarget",false,mask(c,"Crit.Affects",false,255));
    rule.houses=mask(c,"Crit.AffectsHouse",true,mask(c,"Crit.AffectsHouses",true,15));
    auto names=[&](const char* key,auto& rows) {
        if (SuperPlans::list(c,key,[&](std::string_view v,unsigned) {
            if (EqualIgnoreCase(v,"none") || EqualIgnoreCase(v,"<none>")) return true;
            char name[96]{};
            if (!Text::ParseName(v,name)) return false;
            rows.emplace_back(name);return true;
        })!=Result::Applied) rows.clear();
    };
    names("Crit.AnimList",rule.animations);
    names("Crit.ActiveChanceAnims",rule.active);
    h.room(YR_B_MAX_ACTIONS+rule.active.size()+rule.animations.size());
    rule.chance=chance;
    rule.above=c.real("Crit.AffectsAbovePercent",c.real("Crit.AffectAbovePercent",0.,-DBL_MAX,DBL_MAX),-DBL_MAX,DBL_MAX);
    rule.below=c.real("Crit.AffectsBelowPercent",c.real("Crit.AffectBelowPercent",1.,-DBL_MAX,DBL_MAX),-DBL_MAX,DBL_MAX);
    rule.perTarget=flag("Crit.ApplyChancePerTarget");
    rule.detonate=c.flag("ApplyPerTargetEffectsOnDetonate",defaults.flag("ApplyPerTargetEffectsOnDetonate",1))!=0;
    rule.damage=c.number("Crit.ExtraDamage",0,INT_MIN,INT_MAX);
    if (rule.damage==INT_MIN) return;
    char name[96]{};
    const auto wh=c.text("Crit.Warhead",name);
    if (wh==Result::Invalid) return;
    if (wh==Result::Applied && !EqualIgnoreCase(name,"<none>") && !EqualIgnoreCase(name,"none")) {
        if (!*name) return;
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

bool chance(State& s,const YR_BEventV1& e,int index,const HitOrders::Crit& r,double& chance) {
    auto& h=s.hitOrders;
    if (h.critInvalid) return false;
    if (s.critOps && s.critOps->critical_context(0,&chance)==1) return !std::isnan(chance);
    chance=r.chance;
    if (h.hasBoost && e.actor.registration) {
        HitOrders::Ability a;
        if (!lookup(s,e.actor,a)) return false;
        if (a.boost) {
            YR_BActorStateV1 firer{};
            auto& base=firer.launcher.base;
            base.struct_size=sizeof(firer);
            if (s.ops->actor(&e.actor,-1,&base)!=1 || base.struct_size<sizeof(firer) ||
                unsigned(firer.rank)>2 || !firer.active || firer.limbo || base.strength<=0) return false;
            if (a.boost&(1u<<firer.rank)) chance*=a.multiplier;
        }
    }
    if (s.critOps && e.actor.registration) {
        double adjusted=chance;
        if (s.critOps->crit_chance(&e.actor,index,chance,&adjusted)==1 && !std::isnan(adjusted))
            chance=adjusted;
    }
    return !std::isnan(chance);
}
void art(State& s,const YR_BEventV1& e,const HitOrders::Crit& r,bool active,unsigned& n) {
    const auto& names=active ? r.active : r.animations;
    if (names.empty()) return;
    const bool damageBand=!active && !r.onTarget && !r.createAll && !r.pick && s.critOps;
    const bool grouped=active || (!r.createAll && r.pick) || damageBand;
    const unsigned first=n;
    for (const auto& name:names) {
        const int slot=s.ops->asset(e.owner.generation,YR_TYPE_ANIM,name.c_str(),-1);
        if (slot<0) continue;
        auto& a=s.hitOrders.actions[n++];
        a={sizeof(a),uint32_t(active ? YR_B_CHANCE_ANIM : YR_B_CRIT_ANIM)};
        a.index=slot;a.damage=damageBand ? 2 : !active && r.onTarget;
        if (!active && !r.createAll && !r.pick && !damageBand) break;
    }
    if (grouped) for (unsigned i=first;i<n;++i) s.hitOrders.actions[i].distance=int(n-i);
}
int32_t begin(State& s,const YR_BEventV1& e,int index,const HitOrders::Crit& r,
              HitOrders::Samples& rolls,unsigned& n) {
    double probability=0.;
    if (!s.critOps || !r.detonate || !chance(s,e,index,r,probability)) return YR_B_PASS;
    // Shared crit is sampled before active-chance art and before every
    // victim test. A per-target crit has no draw at this boundary.
    if (probability>0.) {
        if (!r.perTarget) rolls.hit(e,true,true,probability);
        art(s,e,r,true,n);
    }
    if (n<s.hitOrders.actions.size()) {
        auto& context=s.hitOrders.actions[n++];context={sizeof(context),YR_B_CRIT_CONTEXT};context.vx=probability;
    }
    return n ? YR_B_SET : YR_B_PASS;
}
int32_t append(State& s,const YR_BEventV1& e,int index,const HitOrders::Crit& r,const YR_BActorStateV1& victim,
               const YR_BTargetFactsV1& facts,HitOrders::Samples& rolls,unsigned& n) {
    auto& h=s.hitOrders;
    if (h.critInvalid || n>=h.actions.size() || !e.owner.generation)
        return YR_B_PASS;
    int wh=index,projectile=0;
    if (!r.warhead.empty()) {
        wh=s.ops->asset(e.owner.generation,YR_TYPE_WARHEAD,r.warhead.c_str(),-1);
        if (wh<0) return YR_B_PASS;
        if (r.full) {
            projectile=s.ops->asset(e.owner.generation,YR_TYPE_BULLET,"<none>",-1);
            if (projectile<0) return YR_B_PASS;
        }
    }
    double chanceValue=rolls.capturedChance;
    if (!rolls.hasCapturedChance && !chance(s,e,index,r,chanceValue)) return YR_B_PASS;
    const auto flags=e.data.trigger_plan.flags;
    if (!(chanceValue>0.)) return YR_B_PASS;
    if (!(s.critOps && (flags&YR_B_CRIT_PROTOCOL)) && !(flags&YR_B_CRIT_RECEIVE)) art(s,e,r,true,n);
    if ((r.suppress && r.detonate && (flags&YR_B_CRIT_INTERCEPTED)) || (flags&YR_B_CRIT_IN_APPLY)) return YR_B_PASS;
    if (!rolls.hit(e,true,r.detonate && !r.perTarget,chanceValue)) return YR_B_PASS;
    // Mix draws before testing critical immunity or the critical HP band.
    // A shield's immunity is not implied by the unit type.
    HitOrders::Ability target;
    const auto& base=victim.launcher.base;
    const double hp=double(base.strength)/victim.maximum;
    if (hp<=r.above || hp>r.below || (flags&YR_B_CRIT_SHIELDED) || !lookup(s,e.target,target) ||
        (target.immune&(1u<<victim.rank))) return YR_B_PASS;
    int relation=e.owner.id==base.owner.id ? WeaponFilter::Owner : facts.allied ? WeaponFilter::Ally : WeaponFilter::Enemy;
    if (e.owner.id!=base.owner.id && (r.houses&WeaponFilter::Neutral) && s.reader &&
        s.reader->struct_size>=offsetof(YR_TechnoReaderV1,read_owner)+sizeof(s.reader->read_owner) && s.reader->read_owner) {
        YR_OwnerInfoV1 owner{};
        if (s.reader->read_owner(&e.target,&owner)==YR_TECHNO_OK && (owner.flags&YR_OWNER_NEUTRAL_ID))
            relation|=WeaponFilter::Neutral;
    }
    const int kind=e.target.kind==YR_TECHNO_INFANTRY ? WeaponFilter::Infantry :
        e.target.kind==YR_TECHNO_BUILDING && !(flags&YR_B_CRIT_STRANGE) ? WeaponFilter::Building : WeaponFilter::Unit;
    if (!r.targets || (e.owner.slot>=0 && e.owner.id>=0 && !(r.houses&relation)) || ((r.targets&124) && !(r.targets&kind)) ||
        ((flags&YR_B_CRIT_SURFACE) && (r.targets&3) && !(r.targets&((flags&YR_B_CRIT_WATER) ? 2 : 1)))) return YR_B_PASS;
    art(s,e,r,false,n);
    int damage=r.damage;
    if (r.power && s.critOps && (flags&YR_B_CRIT_FIREPOWER)) {
        const double scaled=damage*e.data.critical_plan.firepower;
        if (std::isfinite(scaled)) damage=int(std::clamp(scaled,double(INT_MIN+1),double(INT_MAX)));
    } else if (r.power && s.critOps) {
        double multiplier=1.;
        if (s.critOps->critical_context(1,&multiplier)==1) {
            const double scaled=damage*multiplier;
            if (std::isfinite(scaled)) damage=int(std::clamp(scaled,double(INT_MIN+1),double(INT_MAX)));
        }
    } else if (r.power && e.actor.registration) {
        YR_BLauncherV1 src{};
        src.base.struct_size=sizeof(src);
        if (s.ops->actor(&e.actor,-1,&src.base)==1 && src.base.struct_size>=sizeof(src)) {
            const double scaled=damage*src.firepower*src.veteran;
            if (std::isfinite(scaled)) damage=int(std::clamp(scaled,double(INT_MIN+1),double(INT_MAX)));
        }
    }
    auto& a=h.actions[n++];
    a={sizeof(a),uint32_t(r.warhead.empty() ? YR_B_DIRECT : r.full ? YR_B_FULL_WARHEAD : YR_B_SPLASH)};
    if (s.critOps) a.action|=YR_B_CRITICAL;
    a.index=wh;a.distance=projectile;a.damage=damage;
    a.source=e.actor;a.target=e.target;a.owner=e.owner.slot>=0 ? e.owner : YR_BHouseV1{};a.position=e.position;
    return YR_B_SET;
}
} // namespace CriticalHit
