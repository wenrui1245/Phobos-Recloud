// SPDX-License-Identifier: GPL-3.0-or-later
// Real DLL contract test: no provider implementation is linked into this test.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "extension.h"
#include "attach_effect.h"
#include "../src/laser_trail.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include <type_traits>
#include <cstddef>

namespace {
unsigned checks{};
void Check(bool ok,const char* what) {
    ++checks;
    if (!ok) { std::fprintf(stderr,"FAIL attach rules: %s\n",what); std::exit(1); }
}
bool Equal(double a,double b) { return std::abs(a-b)<1e-12; }
bool Name(const char* p,const char* expected) { return p && !std::strcmp(p,expected); }
struct Entry { std::string section,key,value; uint32_t layer=YR_INI_RULES; };
struct Input {
    std::vector<Entry> entries;
    bool truncated=false;
    void Set(const char* section,const char* key,const char* value,uint32_t layer=YR_INI_RULES) {
        for (auto& e:entries) if (e.layer==layer && !_stricmp(e.section.c_str(),section) && !_stricmp(e.key.c_str(),key)) {
            e.value=value;return;
        }
        entries.push_back({section,key,value,layer});
    }
    static int32_t __cdecl Read(void* ctx,uint32_t layer,const char* section,const char* key,char* out,uint32_t cap) {
        if (static_cast<Input*>(ctx)->truncated && !_stricmp(section,"Fresh") && !_stricmp(key,"RevengeWeapon"))
            return int32_t(cap)-1;
        for (auto& e:static_cast<Input*>(ctx)->entries)
            if (e.layer==layer && !_stricmp(e.section.c_str(),section) && !_stricmp(e.key.c_str(),key))
                return std::snprintf(out,cap,"%s",e.value.c_str());
        return std::snprintf(out,cap,"%s","");
    }
    static int32_t __cdecl Has(void* ctx,uint32_t layer,const char* section,const char* key) {
        for (auto& e:static_cast<Input*>(ctx)->entries)
            if (e.layer==layer && !_stricmp(e.section.c_str(),section) && !_stricmp(e.key.c_str(),key)) return 1;
        return 0;
    }
    static void __cdecl Keys(void* ctx,uint32_t layer,const char* section,YR_EntryVisitV1 visit,void* state) {
        for (auto& e:static_cast<Input*>(ctx)->entries)
            if (e.layer==layer && !_stricmp(e.section.c_str(),section)) visit(state,e.key.c_str());
    }
    void Bind(const YR_AttachEffectV1* ae,const char* id,uint32_t kind=YR_AE_WARHEAD) {
        YR_SidebarConfigV2 cfg{};cfg.context=this;cfg.read=Read;
        ae->bind(&cfg,Has,id,kind);
    }
    void Begin(const YR_AttachEffectV1* ae) {
        YR_SidebarConfigV2 cfg{};cfg.context=this;cfg.read=Read;
        ae->begin(&cfg,Has,Keys);
        // cfg itself is already gone before the first result is inspected.
    }
};
struct Registry {
    struct Slot { const void* value; uint32_t bytes; };
    std::map<std::pair<std::string,uint32_t>,Slot> slots;
    static int32_t __cdecl Add(void* ctx,const char* id,uint32_t abi,const void* value,uint32_t bytes) {
        auto& self=*static_cast<Registry*>(ctx);
        return self.slots.emplace(std::make_pair(id,abi),Slot{value,bytes}).second ? 0 : -1;
    }
    static const void* __cdecl Find(void* ctx,const char* id,uint32_t abi,uint32_t bytes) {
        auto& self=*static_cast<Registry*>(ctx);
        const auto it=self.slots.find({id,abi});
        return it==self.slots.end() || bytes>it->second.bytes ? nullptr : it->second.value;
    }
};
template<class Tail> const Tail& TailOf(const YR_AttachEffectV1* ae,const char* id) {
    const auto* r=ae->rule(id);
    Check(r && r->struct_size>=sizeof(Tail),id);
    return *reinterpret_cast<const Tail*>(r);
}
void Verify(const YR_AttachEffectV1* ae) {
    static_assert(std::is_standard_layout_v<YR_AttachModifiersRuleV1>);
    static_assert(offsetof(YR_AttachCombatRuleV1,base)==0);
    static_assert(offsetof(YR_AttachAnimationVisibilityRuleV1,base)==0);
    static_assert(offsetof(YR_AttachAnimationVisibilityRuleV1,animation_detach_on_cloak)>=sizeof(YR_AttachLifecycleRuleV1));
    static_assert(offsetof(YR_AttachModifiersRuleV1,base)==0);
    static_assert(offsetof(YR_AttachCombatRuleV1,revenge_weapon)>=sizeof(YR_AttachExpireWeaponRuleV1));
    static_assert(offsetof(YR_AttachModifiersRuleV1,armor_allow_count)>=sizeof(YR_AttachCombatRuleV1));
    Input input;
    input.Set("AETypes","1","Defaults");
    input.Set("AETypes","2","Full");
    input.Set("AETypes","3","Zero");
    input.Set("AETypes","4","Aliases");
    input.Set("AETypes","5","Invalid");
    input.Set("AttachEffectTypes","1","Legacy");
    input.Set("Legacy","Duration","23");
    input.Set("Legacy","ExpireWeapon","OldShot");
    input.Set("Full","Duration","37");
    input.Set("Full","DiscardOn.ReceivedDamage.AffectsHouse","Allies");
    input.Set("Zero","DiscardOn.ReceivedDamage.AffectsHouse","none");
    input.Set("Full","FirepowerMultiplier","150%");
    input.Set("Full","ExpireWeapon","OldShot");
    input.Set("Full","ExpireWeapon.TriggerOn","expire,death");
    input.Set("Full","RevengeWeapon","RevengeShot");
    input.Set("Full","RevengeWeapon.AffectsHouses","all");
    input.Set("Full","RevengeWeapon.AffectsHouse","enemy,neutral");
    input.Set("Full","RevengeWeapon.UseInvokerAsOwner","Y");
    input.Set("Full","ReflectDamage","yes");
    input.Set("Full","ReflectDamage.Warhead","ReflectWH");
    input.Set("Full","ReflectDamage.Warhead.Detonate","T");
    input.Set("Full","ReflectDamage.Multiplier","125%");
    input.Set("Full","ReflectDamage.Chance","25%");
    input.Set("Full","ReflectDamage.Delay","17");
    input.Set("Full","ReflectDamage.Override","-7");
    input.Set("Full","ReflectDamage.AffectsHouses","all");
    input.Set("Full","ReflectDamage.AffectsHouse","self,ally");
    input.Set("Full","ReflectDamage.UseInvokerAsOwner","1");
    input.Set("Full","Vampire","true");
    input.Set("Full","Vampire.Warhead","HealWH");
    input.Set("Full","Vampire.Warhead.Detonate","yes");
    input.Set("Full","Vampire.Multiplier","0.4");
    input.Set("Full","Vampire.Chance","80%");
    input.Set("Full","Vampire.Delay","9");
    input.Set("Full","Vampire.Override","12");
    input.Set("Full","Vampire.AffectsHouse","enemy");
    input.Set("Full","Vampire.AffectsTarget","infantry,units,aircraft");
    input.Set("Full","Vampire.UseInvokerAsOwner","yes");
    input.Set("Full","Crit.Multiplier","175%");
    input.Set("Full","Crit.ExtraChance","-15%");
    input.Set("Full","Crit.AllowWarheads","WH1,WH2");
    input.Set("Full","Crit.DisallowWarheads","WH3");
    input.Set("Full","Unkillable","yes");
    input.Set("Full","ArmorMultiplier.AllowWarheads","AWH1,AWH2");
    input.Set("Full","ArmorMultiplier.DisallowWarheads","AWH3");
    input.Set("Full","ArmorMultiplier.Chance","60%");
    input.Set("Full","ArmorMultiplier.Delay","5");
    input.Set("Full","ArmorMultiplier.AffectsHouse","team,neutral");
    input.Set("Full","ArmorMultiplier.HitAnim","ARMHIT,ARMHIT2");
    input.Set("Full","AffectTargets","none");
    input.Set("Full","AffectsTarget","land,buildings");
    input.Set("Full","ForceDecloak","yes");
    input.Set("Full","Duration.ApplyFirepowerMult","yes");
    input.Set("Full","Duration.ApplyArmorMultOnTarget","yes");
    input.Set("Full","WeaponRange.Multiplier","150%");
    input.Set("Full","WeaponRange.ExtraRange","-2.75");
    input.Set("Full","WeaponRange.AllowWeapons","Gun1,Gun2");
    input.Set("Full","WeaponRange.DisallowWeapons","Gun3");
    for (const char* key:{"ReflectDamage.Multiplier","ReflectDamage.Chance","ReflectDamage.Delay","ReflectDamage.Override",
            "Vampire.Multiplier","Vampire.Chance","Vampire.Delay","Vampire.Override","Crit.Multiplier","Crit.ExtraChance",
            "ArmorMultiplier.Chance","ArmorMultiplier.Delay","WeaponRange.Multiplier","WeaponRange.ExtraRange"})
        input.Set("Zero",key,"0");
    for (const char* key:{"RevengeWeapon","ReflectDamage.Warhead","Vampire.Warhead","ArmorMultiplier.HitAnim",
            "Crit.AllowWarheads","Crit.DisallowWarheads","ArmorMultiplier.AllowWarheads","ArmorMultiplier.DisallowWarheads",
            "WeaponRange.AllowWeapons","WeaponRange.DisallowWeapons","RevengeWeapon.AffectsHouse","ReflectDamage.AffectsHouse",
            "Vampire.AffectsHouse","Vampire.AffectsTarget","ArmorMultiplier.AffectsHouse","AffectsTarget"})
        input.Set("Zero",key,"none");
    input.Set("Aliases","RevengeWeapon.AffectsHouses","enemy");
    input.Set("Aliases","ReflectDamage.AffectsHouses","neutral");
    input.Set("Aliases","AffectTargets","water,empty");
    input.Set("Aliases","ReflectDamage.Multiplier","-125%");
    input.Set("Aliases","Vampire.Multiplier","-0.5");
    input.Set("Aliases","RevengeWeapon.UseInvokerAsOwner","N");
    input.Set("Aliases","ForceDecloak","F");
    input.Set("Invalid","ReflectDamage.Chance","250%");
    input.Set("Invalid","Vampire.Chance","-1");
    input.Set("Invalid","ArmorMultiplier.Chance","nan");
    input.Set("Invalid","ReflectDamage.Multiplier","nan");
    input.Set("Invalid","Vampire.Multiplier","inf");
    input.Set("Invalid","Crit.Multiplier","-2");
    input.Set("Invalid","WeaponRange.Multiplier","-2");
    input.Set("Invalid","Crit.ExtraChance","inf");
    input.Set("Invalid","WeaponRange.ExtraRange","nan");
    input.Set("Invalid","ReflectDamage.Override","broken");
    input.Set("Invalid","Vampire.Override","2147483648");
    input.Begin(ae);
    Check(ae->enabled()==6,"registered shared and legacy catalogs");
    Check(TailOf<YR_AttachDamageRuleV1>(ae,"defaults").damage_house==15 &&
        TailOf<YR_AttachDamageRuleV1>(ae,"full").damage_house==2 &&
        TailOf<YR_AttachDamageRuleV1>(ae,"zero").damage_house==0,"damage discard default, allies and explicit none");
    Check(!ae->rule(nullptr) && !ae->rule("") && !ae->rule("missing"),"absent queries");
    {
        const auto& d=TailOf<YR_AttachModifiersRuleV1>(ae,"defaults");const auto& c=d.base;
        Check(!c.revenge_weapon && c.revenge_houses==15 && !c.revenge_use_invoker,"revenge defaults");
        Check(!c.reflect_enabled && !c.reflect_warhead && !c.reflect_detonate && !c.reflect_delay &&
            !c.reflect_has_override && !c.reflect_use_invoker && c.reflect_houses==15 &&
            Equal(c.reflect_multiplier,1) && Equal(c.reflect_chance,1),"reflect defaults");
        Check(!c.vampire_enabled && !c.vampire_warhead && !c.vampire_detonate && !c.vampire_delay &&
            !c.vampire_has_override && !c.vampire_use_invoker && c.vampire_houses==15 && c.vampire_targets==255 &&
            Equal(c.vampire_multiplier,1) && Equal(c.vampire_chance,1),"vampire defaults");
        Check(Equal(c.crit_multiplier,1) && Equal(c.crit_extra_chance,0) && !c.crit_allow_count && !c.crit_deny_count && !c.unkillable,"crit and unkillable defaults");
        Check(!d.armor_allow_count && !d.armor_deny_count && Equal(d.armor_chance,1) && !d.armor_delay && d.armor_houses==15 &&
            !d.armor_hit_anim_count && d.affects_targets==255 && !d.force_decloak && !d.duration_firepower && !d.duration_target_armor,"armor and application defaults");
        Check(Equal(d.range_multiplier,1) && Equal(d.range_extra,0) && !d.range_allow_count && !d.range_deny_count,"range defaults");
    }
    {
        const auto& d=TailOf<YR_AttachModifiersRuleV1>(ae,"FULL");const auto& c=d.base;
        Check(Name(c.revenge_weapon,"RevengeShot") && c.revenge_houses==12 && c.revenge_use_invoker==1,"revenge configured and canonical alias precedence");
        Check(c.reflect_enabled && Name(c.reflect_warhead,"ReflectWH") && c.reflect_detonate && c.reflect_delay==17 &&
            c.reflect_has_override && c.reflect_override==-7 && c.reflect_use_invoker && c.reflect_houses==3 &&
            Equal(c.reflect_multiplier,1.25) && Equal(c.reflect_chance,.25),"reflect configured");
        Check(c.vampire_enabled && Name(c.vampire_warhead,"HealWH") && c.vampire_detonate && c.vampire_delay==9 &&
            c.vampire_has_override && c.vampire_override==12 && c.vampire_use_invoker && c.vampire_houses==4 && c.vampire_targets==88 &&
            Equal(c.vampire_multiplier,.4) && Equal(c.vampire_chance,.8),"vampire configured");
        Check(Equal(c.crit_multiplier,1.75) && Equal(c.crit_extra_chance,-.15) && c.crit_allow_count==2 &&
            Name(c.crit_allow[0],"WH1") && Name(c.crit_allow[1],"WH2") && c.crit_deny_count==1 && Name(c.crit_deny[0],"WH3") && c.unkillable,"crit lists and signed chance");
        Check(d.armor_allow_count==2 && Name(d.armor_allow[0],"AWH1") && Name(d.armor_allow[1],"AWH2") &&
            d.armor_deny_count==1 && Name(d.armor_deny[0],"AWH3") && Equal(d.armor_chance,.6) && d.armor_delay==5 &&
            d.armor_houses==11 && d.armor_hit_anim_count==2 && Name(d.armor_hit_anims[0],"ARMHIT") && Name(d.armor_hit_anims[1],"ARMHIT2"),"conditional armor");
        Check(d.affects_targets==33 && d.force_decloak && d.duration_firepower && d.duration_target_armor,"application mask and duration flags");
        Check(Equal(d.range_multiplier,1.5) && Equal(d.range_extra,-2.75) && d.range_allow_count==2 &&
            Name(d.range_allow[0],"Gun1") && Name(d.range_allow[1],"Gun2") && d.range_deny_count==1 && Name(d.range_deny[0],"Gun3"),"range signed cells and lists");
        // A legacy reader sees unchanged fields and never needs to read a new tail.
        const auto& old=TailOf<YR_AttachExpireWeaponRuleV1>(ae,"Full");
        Check(Name(old.expire_weapon,"OldShot") && old.trigger_on==36,"expire prefix preserved");
        const auto* base=ae->rule("Full");
        Check(base->duration==37 && Equal(base->firepower,1.5) && Name(base->name,"Full"),"original rule prefix preserved");
        YR_AttachExpireWeaponRuleV1 shortView{};
        std::memcpy(&shortView,base,sizeof(shortView));
        reinterpret_cast<YR_AttachRuleV1*>(&shortView)->struct_size=sizeof(shortView);
        Check(reinterpret_cast<const YR_AttachRuleV1*>(&shortView)->struct_size<sizeof(YR_AttachCombatRuleV1),"short old prefix cannot advertise combat tail");
    }
    {
        const auto& d=TailOf<YR_AttachModifiersRuleV1>(ae,"Zero");const auto& c=d.base;
        Check(!c.revenge_weapon && !c.reflect_warhead && !c.vampire_warhead && !d.armor_hit_anim_count,"none clears optional names");
        Check(c.reflect_has_override && c.reflect_override==0 && c.vampire_has_override && c.vampire_override==0,"explicit zero overrides remain present");
        Check(Equal(c.reflect_multiplier,0) && Equal(c.reflect_chance,0) && Equal(c.vampire_multiplier,0) && Equal(c.vampire_chance,0) &&
            Equal(c.crit_multiplier,0) && Equal(c.crit_extra_chance,0) && Equal(d.armor_chance,0) && Equal(d.range_multiplier,0) && Equal(d.range_extra,0),"explicit zero numeric values");
        Check(!c.revenge_houses && !c.reflect_houses && !c.vampire_houses && !c.vampire_targets && !d.armor_houses && !d.affects_targets,"explicit none masks");
        Check(!c.crit_allow_count && !c.crit_deny_count && !d.armor_allow_count && !d.armor_deny_count && !d.range_allow_count && !d.range_deny_count,"none clears lists");
    }
    {
        const auto& d=TailOf<YR_AttachModifiersRuleV1>(ae,"Aliases");
        Check(d.base.revenge_houses==4 && d.base.reflect_houses==8 && d.affects_targets==6,"deprecated aliases alone");
        Check(Equal(d.base.reflect_multiplier,-1.25) && Equal(d.base.vampire_multiplier,-.5) &&
            !d.base.revenge_use_invoker && !d.force_decloak,"signed reflect vampire and legacy false spellings");
        const auto& bad=TailOf<YR_AttachModifiersRuleV1>(ae,"Invalid");
        Check(Equal(bad.base.reflect_chance,1) && Equal(bad.base.vampire_chance,0) && Equal(bad.armor_chance,1),"chance clamp and nonfinite fallback");
        Check(Equal(bad.base.reflect_multiplier,1) && Equal(bad.base.vampire_multiplier,1) && Equal(bad.base.crit_multiplier,0) &&
            Equal(bad.range_multiplier,0) && Equal(bad.base.crit_extra_chance,0) && Equal(bad.range_extra,0),"invalid multipliers and signed finite fallback");
        Check(!bad.base.reflect_has_override && !bad.base.vampire_has_override,"invalid nullable override stays absent");
        Check(TailOf<YR_AttachModifiersRuleV1>(ae,"Legacy").base.base.expire_weapon && ae->rule("Legacy")->duration==23,"legacy catalog receives new optional tails");
    }
    input.Set("Aliases","RevengeWeapon.AffectsHouse","invalid");
    input.Set("Aliases","ReflectDamage.AffectsHouse","invalid");
    input.Set("Aliases","AffectsTarget","invalid");
    // End every reference scope before begin/reset invalidates provider views.
    input.Set("Full","RevengeWeapon","MapShot",YR_INI_MAP);
    input.Set("Full","ReflectDamage.Override","0",YR_INI_MAP);
    input.Set("Full","WeaponRange.AllowWeapons","none",YR_INI_MAP);
    input.Begin(ae);
    {
        const auto& d=TailOf<YR_AttachModifiersRuleV1>(ae,"Full");
        Check(Name(d.base.revenge_weapon,"MapShot") && d.base.reflect_has_override && d.base.reflect_override==0 && !d.range_allow_count,"map overrides rebuild owned names lists and nullable zero");
        const auto& alias=TailOf<YR_AttachModifiersRuleV1>(ae,"Aliases");
        Check(alias.base.revenge_houses==4 && alias.base.reflect_houses==8 && alias.affects_targets==6,"invalid canonical token preserves valid deprecated alias");
    }
    input.entries.clear();input.Set("AETypes","1","Fresh");input.Begin(ae);
    Check(ae->enabled()==1 && !ae->rule("Full") && !ae->rule("Legacy"),"reload retires previous catalog");
    {
        const auto& fresh=TailOf<YR_AttachModifiersRuleV1>(ae,"Fresh");
        Check(!fresh.base.revenge_weapon && !fresh.base.reflect_has_override && !fresh.range_allow_count,"reload has no stale tail payload");
    }
    input.truncated=true;input.Begin(ae);
    Check(!ae->enabled() && !ae->rule("Fresh"),"truncated new-tail input rejects definition atomically");
    input.truncated=false;input.Begin(ae);
    Check(ae->enabled()==1 && ae->rule("Fresh"),"valid reload recovers after truncated input");
    {
        Input transient;transient.Set("AETypes","1","Owned");
        transient.Set("Owned","RevengeWeapon","OwnedShot");
        transient.Set("Owned","Crit.AllowWarheads","OwnedWH1,OwnedWH2");
        transient.Set("Owned","ArmorMultiplier.HitAnim","OwnedAnim1,OwnedAnim2");
        transient.Begin(ae);
    }
    {
        const auto& owned=TailOf<YR_AttachModifiersRuleV1>(ae,"Owned");
        Check(Name(owned.base.revenge_weapon,"OwnedShot") && owned.base.crit_allow_count==2 &&
            Name(owned.base.crit_allow[1],"OwnedWH2") && owned.armor_hit_anim_count==2 &&
            Name(owned.armor_hit_anims[1],"OwnedAnim2"),"provider owns copied names after config context destruction");
    }
    ae->reset();Check(!ae->enabled() && !ae->rule("Owned"),"reset clears rules");
}
void VerifyLifecycle(const YR_AttachEffectV1* ae) {
    static_assert(offsetof(YR_AttachLifecycleRuleV1,base)==0);
    static_assert(offsetof(YR_AttachLifecycleRuleV1,discard_extra)>=sizeof(YR_AttachModifiersRuleV1));
    Input input;
    input.Set("AETypes","1","LifeDefault");
    input.Set("AETypes","2","LifeFull");
    input.Set("AETypes","3","LifeNone");
    input.Set("AETypes","4","LifeInvalid");
    input.Set("LifeFull","DiscardOn","inrange,outofrange,undeploying,harvesting,mission,landtype,sequence,ownerchange");
    input.Set("LifeFull","DiscardOn.Missions","Attack,Move,Area Guard");
    input.Set("LifeFull","DiscardOn.AIMissions","Hunt,Harvest");
    input.Set("LifeFull","DiscardOn.LandTypes","Road,Water,Weeds");
    input.Set("LifeFull","DiscardOn.Sequences","Ready,FireUp");
    input.Set("LifeFull","DiscardOn.Sequences.Immediate","no");
    input.Set("LifeFull","DiscardOn.MoveBasedOnDestination","yes");
    input.Set("LifeFull","DiscardOn.ConsiderHarvestingAsStationary","no");
    input.Set("LifeFull","DiscardOn.RangeOverride","3.25");
    input.Set("LifeFull","DiscardOn.OwnerChange.HumanToComputer","no");
    input.Set("LifeFull","DiscardOn.OwnerChange.ComputerToHuman","no");
    input.Set("LifeFull","DiscardOn.OwnerChange.IgnoreRevertOnExit","yes");
    input.Set("LifeFull","Animation","IdleVisibility");
    input.Set("IdleVisibility","DetachOnCloak","no",YR_INI_ART);
    input.Set("StackAnim1","DetachOnCloak","Y",YR_INI_ART);
    input.Set("StackAnim2","DetachOnCloak","n",YR_INI_ART);
    input.Set("LifeFull","Animation.OfflineAction","pausedtemporal");
    input.Set("LifeFull","Animation.UseInvokerAsOwner","yes");
    input.Set("LifeFull","CumulativeAnimations","StackAnim1,StackAnim2");
    input.Set("LifeFull","CumulativeAnimations.RestartOnChange","no");
    input.Set("LifeFull","CumulativeAnimations.CountIncrement","3");
    input.Set("LifeFull","Animation.HideIfAttachedWith","lifedefault,lifenone,MissingFX");
    input.Set("LifeFull","Animation.DrawOffset0","3,-4");
    input.Set("LifeFull","Animation.DrawOffset0.RequiredTypes","lifedefault,lifenone,MissingFX");
    input.Set("LifeFull","Animation.DrawOffset1","-5,6");
    input.Set("LifeFull","Animation.DrawOffset2","0,0");
    input.Set("LifeFull","Animation.DrawOffset3","99,99");
    input.Set("LaserTrailTypes","0","AE_Trail",YR_INI_ART);
    input.Set("AE_Trail","Color","255,0,0",YR_INI_ART);
    input.Set("LifeFull","LaserTrail.Type","ae_trail");
    input.Set("LifeFull","SHPScale.Multiplier","125%");
    input.Set("LifeFull","SHPScale.Transition","7");
    input.Set("LifeNone","DiscardOn","none");
    input.Set("LifeNone","DiscardOn.Missions","none");
    input.Set("LifeNone","DiscardOn.AIMissions","none");
    input.Set("LifeNone","DiscardOn.LandTypes","none");
    input.Set("LifeNone","DiscardOn.Sequences","none");
    input.Set("LifeNone","DiscardOn.RangeOverride","0");
    input.Set("LifeNone","Animation.OfflineAction","none");
    input.Set("LifeNone","CumulativeAnimations","none");
    input.Set("LifeNone","CumulativeAnimations.CountIncrement","0");
    input.Set("LifeNone","Animation.HideIfAttachedWith","none");
    input.Set("LifeNone","Animation.DrawOffset0","0,0");
    input.Set("LifeNone","Animation.DrawOffset1","9,9");
    input.Set("LifeNone","LaserTrail.Type","none");
    input.Set("LifeNone","SHPScale.Multiplier","0");
    input.Set("LifeNone","SHPScale.Transition","0");
    input.Set("LifeInvalid","LaserTrail.Type","0"); // registry key is not a numeric type ordinal
    input.Set("LifeInvalid","DiscardOn.RangeOverride","nan");
    input.Set("LifeInvalid","Animation.OfflineAction","invalid");
    input.Set("LifeInvalid","CumulativeAnimations.CountIncrement","-7");
    input.Set("LifeInvalid","Animation.DrawOffset0","broken");
    input.Set("LifeInvalid","Animation.DrawOffset1","9,9");
    input.Set("LifeInvalid","SHPScale.Multiplier","inf");
    input.Set("LifeInvalid","SHPScale.Transition","-9");
    input.Begin(ae);
    Check(ae->enabled()==4,"lifecycle catalog");
    {
        const auto& d=TailOf<YR_AttachLifecycleRuleV1>(ae,"LifeDefault");
        Check(!d.discard_extra && !d.mission_count && !d.ai_mission_count && !d.ai_missions_set && !d.sequence_count && !d.land_types,"lifecycle discard defaults");
        Check(d.sequence_immediate && !d.move_by_destination && d.harvesting_stationary && !d.has_range_override,"lifecycle effective fallback defaults");
        Check(d.owner_human_to_computer && d.owner_computer_to_human && !d.owner_ignore_revert,"owner-change defaults");
        Check(d.animation_offline_action==1 && !d.animation_use_invoker && !d.cumulative_animation_count && d.cumulative_restart &&
            d.cumulative_increment==1 && !d.animation_hide_count && !d.draw_offset_count,"animation lifecycle defaults");
        Check(!d.laser_trail_name && Equal(d.shp_scale_multiplier,1) && d.shp_scale_transition==15,"trail and SHP defaults");
        const auto& visibility=TailOf<YR_AttachAnimationVisibilityRuleV1>(ae,"LifeDefault");
        Check(visibility.animation_detach_on_cloak==1 && !visibility.cumulative_detach_count,"animation cloak policy defaults to detach with no cumulative rows");
    }
    {
        const auto& d=TailOf<YR_AttachLifecycleRuleV1>(ae,"LifeFull");
        Check(d.discard_extra==255,"all new discard reasons");
        Check(d.mission_count==3 && d.missions[0]==1 && d.missions[1]==2 && d.missions[2]==11,"mission named list with internal space");
        Check(d.ai_missions_set && d.ai_mission_count==2 && d.ai_missions[0]==15 && d.ai_missions[1]==10,"separate AI mission list");
        Check(d.land_types==2054 && d.sequence_count==2 && d.sequences[0]==0 && d.sequences[1]==4,"land mask and sequence named list");
        Check(!d.sequence_immediate && d.move_by_destination && !d.harvesting_stationary && d.has_range_override && Equal(d.range_override_cells,3.25),"discard options and fractional cell range");
        Check(!d.owner_human_to_computer && !d.owner_computer_to_human && d.owner_ignore_revert,"owner-change configured flags");
        Check(d.animation_offline_action==4 && d.animation_use_invoker && !d.cumulative_restart && d.cumulative_increment==3,"animation action and cumulative policy");
        Check(d.cumulative_animation_count==2 && Name(d.cumulative_animations[0],"StackAnim1") && Name(d.cumulative_animations[1],"StackAnim2") &&
            d.animation_hide_count==2 && Name(d.animation_hide[0],"LifeDefault") && Name(d.animation_hide[1],"LifeNone"),"animation lists");
        Check(d.draw_offset_count==2 && d.draw_offsets[0].dx==3 && d.draw_offsets[0].dy==-4 &&
            d.draw_offsets[0].required_count==2 && Name(d.draw_offsets[0].required[0],"LifeDefault") && Name(d.draw_offsets[0].required[1],"LifeNone") &&
            d.draw_offsets[1].dx==-5 && d.draw_offsets[1].dy==6 && !d.draw_offsets[1].required_count,"indexed offsets stop on zero pair and retain required-type lists");
        Check(Name(d.laser_trail_name,"AE_Trail") && Equal(d.shp_scale_multiplier,1.25) && d.shp_scale_transition==7,"registered trail name and SHP scale configured");
        const auto& visibility=TailOf<YR_AttachAnimationVisibilityRuleV1>(ae,"LifeFull");
        Check(!visibility.animation_detach_on_cloak && visibility.cumulative_detach_count==2 &&
            visibility.cumulative_detach_on_cloak[0]==1 && visibility.cumulative_detach_on_cloak[1]==0,"basic and cumulative per-animation cloak policies read art and retain old bool spellings");
    }
    {
        const auto& n=TailOf<YR_AttachLifecycleRuleV1>(ae,"LifeNone");
        Check(!n.discard_extra && !n.mission_count && n.ai_missions_set && !n.ai_mission_count && !n.sequence_count && !n.land_types,"none clears discard lists while marking explicit AI policy");
        Check(n.has_range_override && Equal(n.range_override_cells,0) && n.animation_offline_action==0 && !n.cumulative_animation_count &&
            n.cumulative_increment==1 && !n.animation_hide_count && !n.draw_offset_count,"explicit zero range and animation none");
        Check(!n.laser_trail_name && Equal(n.shp_scale_multiplier,1) && n.shp_scale_transition==0,"zero SHP factor reverts to neutral and zero transition survives");
        const auto& bad=TailOf<YR_AttachLifecycleRuleV1>(ae,"LifeInvalid");
        Check(!bad.laser_trail_name && !bad.has_range_override && bad.animation_offline_action==1 && bad.cumulative_increment==1 && !bad.draw_offset_count &&
            Equal(bad.shp_scale_multiplier,1) && bad.shp_scale_transition==0,"invalid lifecycle values and bounds");
    }
    input.Set("General","DiscardOn.Sequences.Immediate","no");
    input.Set("General","DiscardOn.MoveBasedOnDestination","yes");
    input.Set("General","DiscardOn.ConsiderHarvestingAsStationary","no");
    input.Set("LifeFull","DiscardOn.RangeOverride","0",YR_INI_MAP);
    input.Set("LifeFull","CumulativeAnimations","none",YR_INI_MAP);
    input.Set("LifeFull","Animation.DrawOffset0","0,0",YR_INI_MAP);
    input.Set("LifeFull","DiscardOn.Sequences.Immediate","yes",YR_INI_MAP);
    input.Begin(ae);
    {
        const auto& d=TailOf<YR_AttachLifecycleRuleV1>(ae,"LifeDefault");
        Check(!d.sequence_immediate && d.move_by_destination && !d.harvesting_stationary,"General fallback inherited");
        const auto& f=TailOf<YR_AttachLifecycleRuleV1>(ae,"LifeFull");
        Check(f.sequence_immediate && f.has_range_override && Equal(f.range_override_cells,0) && !f.cumulative_animation_count && !f.draw_offset_count,"map override clears lifecycle borrowed lists");
    }
    input.Set("LifeFull","DiscardOn.AIMissions","<default>",YR_INI_MAP);
    input.Set("LifeFull","DiscardOn.RangeOverride","-2.5",YR_INI_MAP);
    input.Set("LifeInvalid","DiscardOn.RangeOverride","8388608");
    input.Begin(ae);
    {
        const auto& f=TailOf<YR_AttachLifecycleRuleV1>(ae,"LifeFull");
        Check(!f.ai_missions_set && !f.ai_mission_count && f.has_range_override && Equal(f.range_override_cells,-2.5),"default marker clears AI nullable list and signed cell range survives");
        Check(!TailOf<YR_AttachLifecycleRuleV1>(ae,"LifeInvalid").has_range_override,"cell range rejects overflow after leptons conversion");
    }
    input.entries.clear();input.Set("AETypes","1","LifeFresh");input.Begin(ae);
    {
        const auto& f=TailOf<YR_AttachLifecycleRuleV1>(ae,"LifeFresh");
        Check(!ae->rule("LifeFull") && !f.discard_extra && !f.draw_offset_count && !f.cumulative_animation_count &&
            !f.has_range_override && f.sequence_immediate && !f.laser_trail_name,"lifecycle reload removes old lists and effective settings");
    }
    ae->reset();Check(!ae->enabled(),"lifecycle reset");
}
void VerifyResponseBindings(const YR_AttachEffectV1* ae) {
    static_assert(offsetof(YR_AttachResponseBindingV1,base)==0);
    static_assert(offsetof(YR_AttachResponseBindingV1,response_set)>=sizeof(YR_AttachCumulativeRemoveV1));
    Input input;input.Set("AETypes","1","ResponseFX");
    input.Set("BaseWH","AttachEffect.AttachTypes","ResponseFX");
    input.Set("RemoveWH","AttachEffect.RemoveTypes","ResponseFX");
    input.Set("RemoveWH","AttachEffect.CumulativeRemoveMinCounts","2");
    input.Set("RemoveWH","AttachEffect.CumulativeRemoveMaxCounts","3");
    input.Set("FullWH","AttachEffect.AttachTypes","ResponseFX");
    input.Set("FullWH","AttachEffect.RemoveTypes","ResponseFX");
    input.Set("FullWH","AttachEffect.CumulativeRemoveMinCounts","2");
    input.Set("FullWH","AttachEffect.CumulativeRemoveMaxCounts","3");
    input.Set("FullWH","SuppressRevengeWeapons","yes");
    input.Set("FullWH","SuppressReflectDamage","yes");
    input.Set("FullWH","SuppressRevengeWeapons.Types","WeaponOne,WeaponTwo");
    input.Set("FullWH","SuppressReflectDamage.Types","ResponseFX,Missing");
    input.Set("FullWH","SuppressReflectDamage.Groups","G One,G2");
    input.Set("OnlyWH","SuppressRevengeWeapons","yes");
    input.Set("OnlyWH","SuppressReflectDamage","yes");
    input.Set("NoneWH","SuppressRevengeWeapons","yes");
    input.Set("NoneWH","SuppressReflectDamage","yes");
    input.Set("NoneWH","SuppressRevengeWeapons.Types","none");
    input.Set("NoneWH","SuppressReflectDamage.Types","none");
    input.Set("NoneWH","SuppressReflectDamage.Groups","none");
    input.Set("FalseWH","SuppressRevengeWeapons","no");
    input.Set("FalseWH","SuppressReflectDamage","no");
    input.Set("EmptyWH","SuppressReflectDamage","yes");
    input.Set("EmptyWH","SuppressReflectDamage.Groups","");
    input.Set("ListOnlyWH","SuppressReflectDamage.Types","ResponseFX");
    input.Begin(ae);
    for (const auto* id:{"PlainWH","BaseWH","RemoveWH","FullWH","OnlyWH","NoneWH","FalseWH","EmptyWH","ListOnlyWH"}) input.Bind(ae,id);
    Check(!ae->binding("PlainWH",YR_AE_WARHEAD),"unconfigured response leaves old absent-binding branch");
    Check(ae->binding("BaseWH",YR_AE_WARHEAD)->struct_size==sizeof(YR_AttachBindingV1),"unconfigured response keeps old base binding size");
    Check(ae->binding("RemoveWH",YR_AE_WARHEAD)->struct_size==sizeof(YR_AttachCumulativeRemoveV1),"unconfigured response keeps cumulative-removal size");
    const auto response=[&](const char* id) -> const YR_AttachResponseBindingV1& {
        const auto* b=ae->binding(id,YR_AE_WARHEAD);
        Check(b && b->struct_size>=sizeof(YR_AttachResponseBindingV1),id);
        return *reinterpret_cast<const YR_AttachResponseBindingV1*>(b);
    };
    {
        const auto& full=response("FullWH");
        Check(full.response_set==31 && full.suppress_revenge && full.suppress_reflect,"response configured presence and booleans");
        Check(full.base.base.add.count==1 && full.base.base.remove.count==1 && full.base.remove_min_count==1 && full.base.remove_min[0]==2 && full.base.remove_max[0]==3,"response preserves cumulative-removal prefix and add/remove lists");
        Check(full.revenge_type_count==2 && Name(full.revenge_types[0],"WeaponOne") && Name(full.revenge_types[1],"WeaponTwo"),"revenge filters are weapon IDs");
        Check(full.reflect_type_count==1 && Name(full.reflect_types[0],"ResponseFX") && full.reflect_group_count==2 && Name(full.reflect_groups[0],"G One") && Name(full.reflect_groups[1],"G2"),"reflect filters keep registered AE IDs and literal group names");
        const auto& only=response("OnlyWH");
        Check(only.response_set==3 && !only.base.base.add.count && !only.base.base.remove.count && !only.revenge_type_count && !only.reflect_type_count && !only.reflect_group_count,"suppression-only WH publishes queryable response without add/remove");
        const auto& none=response("NoneWH");
        Check(none.response_set==31 && !none.revenge_type_count && !none.reflect_type_count && none.reflect_group_count==1 && Name(none.reflect_groups[0],"none"),"type none clears filters while group none remains a literal filter");
        const auto& off=response("FalseWH");
        Check(off.response_set==3 && !off.suppress_revenge && !off.suppress_reflect,"explicit false differs from absent flags");
        const auto& empty=response("EmptyWH");
        Check(empty.response_set==(YR_AE_RESPONSE_REFLECT|YR_AE_RESPONSE_REFLECT_GROUPS) && empty.suppress_reflect && !empty.reflect_group_count,"explicit empty group list differs from absent list via presence");
        const auto& list=response("ListOnlyWH");
        Check(list.response_set==YR_AE_RESPONSE_REFLECT_TYPES && !list.suppress_reflect && list.reflect_type_count==1,"list-only WH leaves suppression flag unconfigured");
    }
    input.Set("FullWH","SuppressRevengeWeapons","no",YR_INI_MAP);
    input.Set("FullWH","SuppressRevengeWeapons.Types","none",YR_INI_MAP);
    input.Set("FullWH","SuppressReflectDamage.Groups","",YR_INI_MAP);
    input.Bind(ae,"FullWH");
    {
        const auto& full=response("FullWH");
        Check(!full.suppress_revenge && !full.revenge_type_count && !full.reflect_group_count && full.reflect_type_count==1 && full.base.remove_min[0]==2,"response map override rebuilds borrowed filters without changing prefix");
    }
    input.Bind(ae,"OnlyWH",YR_AE_UNIT);
    Check(!ae->binding("OnlyWH",YR_AE_UNIT),"warhead-only response tags do not create unit bindings");
    input.entries.clear();input.Set("NoAEWH","SuppressReflectDamage","yes");input.Begin(ae);input.Bind(ae,"NoAEWH");
    Check(!ae->enabled() && ae->binding("NoAEWH",YR_AE_WARHEAD) && !ae->binding("FullWH",YR_AE_WARHEAD),"suppression-only query survives empty AE catalog and reload clears stale response rows");
    ae->reset();Check(!ae->binding("NoAEWH",YR_AE_WARHEAD),"reset releases response-only borrowed storage");
}

YR_BPointV1 trailPoint{};
int32_t __cdecl TrailSample(YR_BPointV1,uint32_t,YR_BMotionSampleV1* sample) {
    if (!sample || sample->struct_size<sizeof(*sample)) return 0;
    *sample={sizeof(*sample),trailPoint,0,0,1,1,1,0,0};return 1;
}
void VerifyAttachedTrails() {
    PhobosTrails::Runtime runtime;
    PhobosTrails::Style style;style.lease=1;
    const YR_TechnoRefV1 ref{1,2,7,YR_TECHNO_UNIT};
    runtime.types.emplace(5,PhobosTrails::Runtime::List{style});
    runtime.setAttached(ref,{style});
    const auto key=PhobosTrails::Runtime::attachment|7u;
    Check(runtime.attached.size()==1 && runtime.types.count(key)==1,"AE trail mount indexed by recipient");
    YR_BEventV1 e{};e.struct_size=sizeof(e);e.actor=ref;e.instance=7;e.type_index=3;e.tick=1;
    e.owner.generation=1;e.owner.id=10;e.data.motion.sample=TrailSample;
    trailPoint={0,0,0};runtime.observeAttached(e,false);
    Check(runtime.active.count(key)==1 && runtime.segments.empty(),"AE trail first sample rebases");
    e.tick=2;trailPoint={256,0,0};runtime.observeAttached(e,false);
    Check(runtime.segments.size()==1,"AE trail emits real retained laser segment");
    trailPoint={512,0,0};runtime.observeAttached(e,false);
    Check(runtime.segments.size()==1,"paused or duplicate tick emits nothing");
    runtime.setAttached(ref,{style});
    Check(runtime.active.at(key).tick==2,"unchanged published mount keeps anchor");
    e.tick=3;runtime.observeAttached(e,true);
    e.tick=4;trailPoint={768,0,0};runtime.observeAttached(e,false);
    Check(runtime.segments.size()==1,"hidden trail rebases without bridging hidden interval");
    e.tick=5;trailPoint={1024,0,0};runtime.observeAttached(e,false);
    Check(runtime.segments.size()==2,"visible AE trail resumes after hidden rebase");
    runtime.setAttached(ref,{});
    Check(runtime.attached.empty() && !runtime.types.count(key) && !runtime.active.count(key) && runtime.segments.size()==2,"detach removes mount and anchor while old segments fade");
    runtime.setAttached(ref,{style});
    e.tick=6;e.actor.registration=3;runtime.observeAttached(e,false);
    Check(runtime.attached.empty() && !runtime.types.count(key),"reused actor ID cannot inherit AE mount");
    runtime.setAttached(ref,{style});runtime.clear();
    Check(runtime.attached.empty() && !runtime.types.count(key) && runtime.types.count(5) && runtime.active.empty() && runtime.segments.empty(),"restore and disconnect clear AE visual state while retaining immutable type mounts");
    style.plots=8;runtime.setAttached(ref,{style});e.actor=ref;e.tick=10;trailPoint={0,0,0};runtime.observeAttached(e,false);
    e.tick=11;trailPoint={256,0,0};runtime.observeAttached(e,false);
    Check(runtime.bolts.size()==1 && runtime.segments.empty(),"AE EBolt style uses existing retained bolt path");
    runtime.retire(7);
    Check(runtime.attached.empty() && !runtime.types.count(key) && !runtime.active.count(key),"retirement removes AE trail association");
    runtime.expire(100);
    Check(runtime.bolts.empty(),"retained AE primitives expire on logic time");
}

}
int wmain(int argc,wchar_t** argv) {
    Check(argc==2,"usage: yr_phobos_attach_rules <Phobos-x64.dll>");
    const auto dll=LoadLibraryW(argv[1]);Check(dll!=nullptr,"LoadLibrary");
    const auto query=reinterpret_cast<YR_ExtensionQuery>(GetProcAddress(dll,YR_EXTENSION_QUERY_EXPORT));
    const auto services=reinterpret_cast<YR_ExtensionServicesQuery>(GetProcAddress(dll,YR_SERVICES_QUERY_EXPORT));
    Check(query && services,"exports");
    const auto* api=query(2);const auto* hooks=services(1);
    Check(api && api->struct_size>=sizeof(*api) && api->abi_version==2 && api->start && api->stop &&
        hooks && hooks->abi_version==1 && hooks->struct_size>=sizeof(*hooks) && hooks->publish && hooks->disconnect,"ABI");
    YR_ExtensionHostV1 host{sizeof(host),2};void* state{};
    Check(!api->start(&host,&state),"start");
    Registry registry;
    YR_ServicesV1 svc{sizeof(svc),1,&registry,Registry::Add,Registry::Find};
    Check(!hooks->publish(state,&svc),"publish");
    const auto* ae=static_cast<const YR_AttachEffectV1*>(Registry::Find(&registry,YR_ATTACH_EFFECT_SERVICE,1,sizeof(YR_AttachEffectV1)));
    Check(ae && ae->struct_size>=sizeof(*ae) && ae->begin && ae->rule && ae->reset && ae->enabled,"AE service");
    Check(!Registry::Find(&registry,YR_ATTACH_EFFECT_SERVICE,2,1),"unsupported ABI absent");
    Verify(ae);
    VerifyLifecycle(ae);
    VerifyAttachedTrails();
    VerifyResponseBindings(ae);
    hooks->disconnect(state);
    // Discard every borrowed rule/service reference before stop and unload.
    ae=nullptr;registry.slots.clear();
    api->stop(state);state=nullptr;
    Check(FreeLibrary(dll)!=0,"unload");
    std::printf("PASS attach rules service (%u checks)\n",checks);
}
