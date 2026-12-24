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
    if (flag("Crit.ExtraDamage.ApplyFirepowerMult") || flag("Crit.SuppressWhenIntercepted")) return;
    auto simple=[&](const char* key,bool all) {
        char value[96]{};
        const auto result=c.text(key,value);
        return result==Result::Missing || (all && result==Result::Applied && EqualIgnoreCase(value,"all"));
    };
    if (!simple("Crit.AffectsTarget",true) || !simple("Crit.AffectsHouse",true) ||
        !simple("Crit.AnimList",false) || !simple("Crit.ActiveChanceAnims",false)) return;
    HitOrders::Crit rule;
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
    } else if (rule.damage<=0) return;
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
               HitOrders::Samples& rolls,unsigned& n) {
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
    if (!(chance>0.)) return YR_B_PASS;
    if (!rolls.hit(e,true,!r.perTarget,chance)) return YR_B_PASS;
    // Mix draws before testing critical immunity or the critical HP band.
    // A shield's immunity is not implied by the unit type.
    HitOrders::Ability target;
    const auto& base=victim.launcher.base;
    const double hp=double(base.strength)/victim.maximum;
    if (hp<=r.above || hp>r.below || base.shield>0 || !lookup(s,e.target,target) ||
        (target.immune&(1u<<victim.rank))) return YR_B_PASS;
    auto& a=h.actions[n++];
    a={sizeof(a),uint32_t(r.warhead.empty() ? YR_B_DIRECT : r.full ? YR_B_FULL_WARHEAD : YR_B_SPLASH)};
    a.index=wh;a.distance=projectile;a.damage=r.damage;
    a.source=e.actor;a.target=e.target;a.owner=e.owner;a.position=e.position;
    return YR_B_SET;
}
} // namespace CriticalHit
