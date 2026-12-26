// SPDX-License-Identifier: GPL-3.0-or-later
#include "attach_effect.h"
#include "attach_events.h"
#include "passenger_rules.h"
#include "phase3_rule_text.h"
#include "taunt_rules.h"
#include "yrpp_a_refs_api.h"
#include <climits>
#include "interceptor_policy.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <map>
#include <limits>
#include <string>
#include <vector>
namespace {
struct Less {
    using is_transparent=void;
    bool operator()(const std::string& a,const std::string& b) const { return _stricmp(a.c_str(),b.c_str())<0; }
    bool operator()(const std::string& a,const char* b) const { return _stricmp(a.c_str(),b)<0; }
    bool operator()(const char* a,const std::string& b) const { return _stricmp(a,b.c_str())<0; }
};
struct Read {
    const YR_SidebarConfigV2& cfg;
    YR_AttachHasV1 has;
    const char* id;
    mutable bool invalid=false;
    std::string text(const char* key,int layer=-1) const {
        // Prefer the short spelling within a layer. A map's explicit legacy
        // override still beats rules, including an empty clearing value.
        std::string shortKey;
        if (layer<0) {
            const auto* prefix=std::strstr(key,"AttachEffect.");
            if (prefix && (prefix==key || prefix[-1]=='.')) {
                shortKey.assign(key,size_t(prefix-key));
                shortKey+="AE.";
                shortKey+=prefix+sizeof("AttachEffect.")-1;
                if (has(cfg.context,YR_INI_MAP,id,shortKey.c_str()) ||
                    (!has(cfg.context,YR_INI_MAP,id,key) && has(cfg.context,YR_INI_RULES,id,shortKey.c_str())))
                    key=shortKey.c_str();
            }
            layer=has(cfg.context,YR_INI_MAP,id,key)?YR_INI_MAP:YR_INI_RULES;
        }
        char buf[4096]{};
        const auto n=cfg.read(cfg.context,uint32_t(layer),id,key,buf,sizeof(buf));
        if (n<0 || size_t(n)>=sizeof(buf)-1 || buf[n] || std::memchr(buf,0,n)) {
            invalid=true;
            return {};
        }
        auto value=std::string(buf,size_t(n));
        value.erase(0,value.find_first_not_of(" \t\r\n"));
        value.erase(value.find_last_not_of(" \t\r\n")+1);
        return value;
    }
    int boolean(const char* key,int fallback) const {
        const auto token=text(key);
        // Retain the single-letter spellings accepted by legacy rules.
        if (token.size()==1) {
            if (std::strchr("YyTt",token.front())) return 1;
            if (std::strchr("NnFf",token.front())) return 0;
        }
        int32_t value{};
        return PhobosRules::Text::ParseBool(token,value) ? value : fallback;
    }
    bool flag(const char* key,bool fallback=false) const { return boolean(key,fallback)!=0; }
    static int parse(const std::string& s,int fallback) {
        int32_t value{};
        return PhobosRules::Text::ParseInt(s,value) ? value : fallback;
    }
    int integer(const char* key,int fallback=0) const { return parse(text(key),fallback); }
    double number(const char* key,double fallback=1.) const {
        auto s=text(key);
        char* e{};
        double n=std::strtod(s.c_str(),&e);
        if (e==s.c_str() || !std::isfinite(n) || n<0) return fallback;
        if (*e=='%') { ++e; n*=.01; }
        return *e ? fallback : n;
    }
    std::vector<std::string> list(const char* key) const {
        auto s=text(key);
        std::vector<std::string> parts;
        char* ctx=nullptr;
        for (auto* p=strtok_s(s.data(),", \t",&ctx);p;p=strtok_s(nullptr,", \t",&ctx))
            if (_stricmp(p,"none") && _stricmp(p,"<none>")) parts.emplace_back(p);
        return parts;
    }
};
using Items=std::vector<YR_AttachItemV1>;
struct Row {
    // The host reinterprets the binding pointer as the published tail, so
    // every tail overlays the binding's storage. Only one tail is live.
    union {
        YR_AttachBindingV1 output{};
        YR_AttachWeaponFilterV1 filter;
        YR_AttachCumulativeRemoveV1 cumrem;
    };
    Items add,remove,passenger,required,blocked;
    int sourceLimit=-1;
    bool replaceLonger=false;
    YR_BLayerEditV1 edit{};
    std::vector<YR_EffectItemV1> grants;
    std::vector<YR_BLayerDropV1> drops;
    std::vector<int32_t> reqMin,reqMax,blkMin,blkMax;
    std::vector<int32_t> remMin,remMax;
};
struct OneShot {
    std::string name;
    bool hide=true;
    void read(const Read& ini,const char* key) {
        name=ini.text(key);
        if (name.empty() || name.size()>=96 || !_stricmp(name.c_str(),"none") ||
            !_stricmp(name.c_str(),"<none>")) {name.clear();return;}
        const auto setting=Read{ini.cfg,ini.has,name.c_str()}.text("DetachOnCloak",YR_INI_ART);
        int32_t detach=1;
        hide=!PhobosRules::Text::ParseBool(setting,detach) || detach!=0;
    }
};
unsigned Triggers(const Read& ini,const char* key) {
    auto text=ini.text(key);
    if (text.empty()) return 1u<<YR_B_EXPIRE_LAYER;
    unsigned mask=0;
    // Parse the configured tokens once in the binding buffer. Missing and
    // explicit none differ: the latter disables even the default expiry.
    char* context=nullptr;
    for (auto* word=strtok_s(text.data(),", \t",&context);word;word=strtok_s(nullptr,", \t",&context)) {
        if (!_stricmp(word,"all")) return 0x3c;
        if (!_stricmp(word,"expire")) mask|=1u<<YR_B_EXPIRE_LAYER;
        else if (!_stricmp(word,"discard")) mask|=1u<<YR_B_DISCARD_LAYER;
        else if (!_stricmp(word,"remove")) mask|=1u<<YR_B_REMOVE_LAYER;
        else if (!_stricmp(word,"death")) mask|=1u<<YR_B_DEATH_LAYER;
    }
    return mask;
}
struct GroupedRule {
    OneShot first,stack,finish;
    PhobosAttach::IconRange icons;
    double scale=1.;
    int transition=15;
    std::string successor;
    unsigned endMask{},nextMask{};
    bool endOnce{},nextOnce{};
    int duration{};
    YR_AttachExpireWeaponRuleV1 tint{};
    std::string idleAnimation;
    std::string expireWeapon;
    std::vector<std::string> animations;
    std::vector<const char*> art;
    std::vector<std::string> allow,deny;
    std::vector<const char*> accepted,rejected;
    std::vector<const char*> names;
};
std::map<std::string,PhobosTaunt::Rule,Less> auras;
bool anyScale=false;
std::map<std::string,GroupedRule,Less> definitions;
std::map<std::string,Items,Less> groups;
std::map<std::string,int,Less> interceptors;
void __cdecl clear_interceptors() noexcept { interceptors.clear(); }
void __cdecl configure_interceptor(const YR_SidebarConfigV2* cfg,const char* id,YR_AttachHasV1 has) noexcept {
    if (!cfg || !cfg->read || !has || !id || !*id) return;
    try {
        Read ini{*cfg,has,id};
        if (ini.flag("Interceptor")) interceptors.insert_or_assign(id,ini.integer("Interceptor.Weapon",0));
        else if (auto i=interceptors.find(id);i!=interceptors.end()) interceptors.erase(i);
    } catch (...) {}
}
int32_t __cdecl interceptor(const char* id) noexcept {
    if (!id || interceptors.empty()) return -1;
    const auto it=interceptors.find(id);
    return it==interceptors.end() ? -1 : it->second;
}
std::map<std::string,Row,Less> rows[4];
// Original descriptors only. A command-synthesized temporary is never
// indexed or retained. The host's candidate and live actors are borrowed.
std::map<const YR_AttachBindingV1*,const Row*> policies;
void __cdecl reset() noexcept {
    auras.clear();
    anyScale=false;
    policies.clear();
    for (auto& table:rows) table.clear();
    groups.clear();
    definitions.clear();
}
uint32_t __cdecl enabled() noexcept { return uint32_t(definitions.size()); }
const YR_AttachRuleV1* __cdecl rule(const char* id) noexcept {
    if (!id || definitions.empty()) return nullptr;
    const auto it=definitions.find(id);
    return it==definitions.end() ? nullptr : &it->second.tint.base.base.base.base.base.prefix.prefix.prefix.base;
}
const YR_AttachBindingV1* __cdecl binding(const char* id,uint32_t kind) noexcept {
    if (!id || kind>YR_AE_HOUSE || rows[kind].empty()) return nullptr;
    auto& table=rows[kind];
    const auto it=table.find(id);
    return it==table.end() || !it->second.output.struct_size ? nullptr : &it->second.output;
}
// The shared AffectedHouse token mask: owner 1, allies 2, enemies 4,
// neutral 8, all 15. none and an unset key both leave the mask empty.
unsigned HouseMask(const Read& ini,const char* key) {
    unsigned mask=0;
    for (const auto& t:ini.list(key)) {
        const char* word=t.c_str();
        if (!_stricmp(word,"owner") || !_stricmp(word,"self")) mask|=1;
        else if (!_stricmp(word,"allies") || !_stricmp(word,"ally") || !_stricmp(word,"team")) mask|=3;
        else if (!_stricmp(word,"enemies") || !_stricmp(word,"enemy")) mask|=4;
        else if (!_stricmp(word,"neutral")) mask|=8;
        else if (!_stricmp(word,"all")) mask|=15;
    }
    return mask;
}
void register_type(const Read& ini,bool unified) {
    if (!*ini.id || std::strlen(ini.id)>=64) return;
    auto [it,inserted]=definitions.try_emplace(ini.id);
    if (!inserted) return;
    auto& data=it->second;
    const bool aura=!ini.text("Taunt.Warhead").empty();
    auto& icons=data.icons;
    // The old range rule clamps a negative multiplier but permits
    // signed additive range. Read both once at registry bind.
    const auto signedNumber=[&](const char* key,double fallback) {
        auto v=ini.text(key);
        char* end{};
        double n=std::strtod(v.c_str(),&end);
        if (end==v.c_str() || !std::isfinite(n)) return fallback;
        if (*end=='%') {n*=.01;++end;}
        return *end ? fallback : n;
    };
    icons.factor=(std::max)(0.,signedNumber("WeaponRange.Multiplier",1.));
    icons.extra=signedNumber("WeaponRange.ExtraRange",0.);
    icons.delayedArmor=ini.integer("ArmorMultiplier.Delay")>0;
    if (icons.factor!=1. || icons.extra!=0.) {
        for (auto& name:ini.list("WeaponRange.AllowWeapons")) icons.allow.emplace(std::move(name));
        for (auto& name:ini.list("WeaponRange.DisallowWeapons")) icons.deny.emplace(std::move(name));
    }
    data.scale=ini.number("VoxelScale.Multiplier");
    if (data.scale<=0.) data.scale=1.;
    data.transition=(std::max)(0,ini.integer("VoxelScale.Transition",15));
    data.first.read(ini,"ActiveAnim");
    data.stack.read(ini,"ActiveAnim.Cumulative");
    data.finish.read(ini,"ExpireAnim");
    data.endMask=Triggers(ini,"ExpireAnim.TriggerOn");
    data.endOnce=ini.flag("ExpireAnim.CumulativeOnlyOnce");
    data.nextMask=Triggers(ini,"NextAttachEffect.TriggerOn");
    data.nextOnce=ini.flag("NextAttachEffect.CumulativeOnlyOnce");
    data.successor=ini.text("NextAttachEffect");
    // Mix ApplyNextAttachEffects: all negative durations are indefinite.
    // The public LAYER_CHANGE reply encodes that case as exactly -1.
    int32_t duration{};
    if (PhobosRules::Text::ParseInt(ini.text("NextAttachEffect.DurationOverride"),duration))
        data.duration=(std::max)(-1,duration);
    // Mix AttachEffectTypeClass reads these on the effect itself. A unit's
    // AutoDeath triggers must never gate a counter or a protocol reward.
    const auto mode=ini.text("AutoDeath.Behavior");
    auto& output=data.tint.base.base.base.base;
    const bool iron=ini.flag("PenetratesIronCurtain");
    data.tint.base.base.base.penetrates=(iron?1u:0u)|(ini.flag("PenetratesForceShield",iron)?2u:0u);
    int32_t rgb[3]{};
    if (PhobosRules::Text::ParseRGB(ini.text("Tint.Color"),rgb))
        data.tint.base.base.base.rgb=(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];
    data.tint.base.base.base.intensity=int(1000.*std::clamp(signedNumber("Tint.Intensity",0.),-4.,4.));
    if (data.tint.base.base.base.rgb || data.tint.base.base.base.intensity) {
        unsigned mask=15;
        if (PhobosCargo::Houses({ini.cfg,ini.id},"Tint.VisibleToHouses",mask)) data.tint.base.base.base.visible=mask;
        data.tint.base.base.base.cumulative=ini.flag("Tint.Cumulative",true);
    }
    output.base.prefix.behavior=!_stricmp(mode.c_str(),"vanish") ? YR_AE_DEATH_VANISH :
        !_stricmp(mode.c_str(),"kill") ? YR_AE_DEATH_KILL : !_stricmp(mode.c_str(),"sell") ? YR_AE_DEATH_SELL : 0;
    if (output.base.prefix.behavior==YR_AE_DEATH_VANISH) {
        data.animations=ini.list("AutoDeath.VanishAnimation");
        data.art.reserve(data.animations.size());
        for (const auto& id:data.animations) data.art.push_back(id.c_str());
        output.base.prefix.animation_count=uint32_t(data.art.size());
        output.base.prefix.animations=data.art.data();
    }
    auto& r=output.base.prefix.prefix.prefix.base;
    r.struct_size=sizeof(data.tint);
    data.idleAnimation=ini.text("Animation");
    if (data.idleAnimation.size()>=128 || !_stricmp(data.idleAnimation.c_str(),"none") ||
        !_stricmp(data.idleAnimation.c_str(),"<none>")) data.idleAnimation.clear();
    output.animation=data.idleAnimation.c_str();
    output.reset_on_reapply=ini.flag("Animation.ResetOnReapply");
    const auto temporal=ini.text("Animation.TemporalAction");
    output.temporal_action=!_stricmp(temporal.c_str(),"hides") ? 1 :
        !_stricmp(temporal.c_str(),"temporal") ? 2 : !_stricmp(temporal.c_str(),"paused") ? 3 :
        !_stricmp(temporal.c_str(),"pausedtemporal") ? 4 : 0;
    output.base.unified=unified;
    if (unified) output.base.initial=(std::max)(0,ini.integer("Delay.Init"));
    r.name=it->first.c_str();
    output.base.prefix.prefix.transfer=ini.boolean("AllowTransfer",-1);
    data.tint.base.transfer_convert=ini.boolean("AllowTransfer.Convert",-1);
    // ExpireWeapon fires at the recipient's position when a lease leaves
    // any of the configured layers. Zero tokens keep the expire default.
    data.expireWeapon=ini.text("ExpireWeapon");
    if (data.expireWeapon.size()>=96 || !_stricmp(data.expireWeapon.c_str(),"none") ||
        !_stricmp(data.expireWeapon.c_str(),"<none>")) data.expireWeapon.clear();
    if (!data.expireWeapon.empty()) data.tint.expire_weapon=data.expireWeapon.c_str();
    data.tint.trigger_on=Triggers(ini,"ExpireWeapon.TriggerOn");
    data.tint.cumulative_only_once=ini.flag("ExpireWeapon.CumulativeOnlyOnce")?1:0;
    data.tint.use_invoker_as_owner=ini.flag("ExpireWeapon.UseInvokerAsOwner")?1:0;
    data.allow=ini.list("AffectTypes");
    data.deny=ini.list("IgnoreTypes");
    for (const auto& id:data.allow) data.accepted.push_back(id.c_str());
    for (const auto& id:data.deny) data.rejected.push_back(id.c_str());
    output.base.prefix.prefix.allow_count=uint32_t(data.accepted.size());
    output.base.prefix.prefix.deny_count=uint32_t(data.rejected.size());
    output.base.prefix.prefix.allow=data.accepted.data();
    output.base.prefix.prefix.deny=data.rejected.data();
    r.duration=ini.integer("Duration",unified ? -1 : 0);
    r.cumulative=ini.flag("Cumulative");
    r.limit=r.cumulative ? ini.integer("Cumulative.MaxCount",-1) : 1;
    r.powered=ini.flag("Powered");
    r.cloak=ini.flag("Cloakable");
    r.disable_weapons=ini.flag("DisableWeapons");
    r.apply_timer=ini.flag("ROFMultiplier.ApplyOnCurrentTimer",true);
    r.firepower=ini.number("FirepowerMultiplier");
    r.armor=ini.number("ArmorMultiplier");
    r.rof=ini.number("ROFMultiplier");
    r.speed=ini.number("SpeedMultiplier");
    r.experience=ini.number("ExperienceMultiplier");
    r.fire_count=(std::max)(1,ini.integer("DiscardOn.Firing.Count",1));
    r.damage_count=(std::max)(1,ini.integer("DiscardOn.ReceivedDamage.Count",1));
    data.tint.base.base.damage_house=HouseMask(ini,"DiscardOn.ReceivedDamage.AffectsHouse");
    r.ammo_min=ini.integer("DiscardOn.Ammo.MinimumAmount",-1);
    r.ammo_max=ini.integer("DiscardOn.Ammo.MaximumAmount",-1);
    r.health_min=ini.number("DiscardOn.Health.AbovePercent",-1);
    r.health_max=ini.number("DiscardOn.Health.BelowPercent",-1);
    static const std::map<std::string,unsigned,Less> reasons={
        {"entry",YR_AE_ENTRY},{"move",YR_AE_MOVING},{"stationary",YR_AE_STILL},
        {"drain",YR_AE_DRAIN},{"firing",YR_AE_FIRE},{"receiveddamage",YR_AE_DAMAGE},
        {"invokerdie",YR_AE_INVOKER_DIE},{"selling",YR_AE_SELL},{"ammo",YR_AE_AMMO},{"health",YR_AE_HEALTH}};
    for (const auto& word:ini.list("DiscardOn"))
        if (const auto found=reasons.find(word);found!=reasons.end()) r.discard|=found->second;
    if (unified && r.cumulative && r.limit<0) r.limit=-1;
    if (unified && ini.integer("DiscardOn.ReceivedDamage.Count")>0) r.discard|=YR_AE_DAMAGE;
    const auto memberships=ini.list("Groups");
    // Only publish references after every definition read succeeded.
    // A later erase would leave dangling names in the group index.
    if (ini.invalid) { definitions.erase(it); return; }
    if (aura) auras.try_emplace(ini.id);
    anyScale|=data.scale!=1.;
    for (const auto& group:memberships) {
        auto pos=groups.try_emplace(group).first;
        // One definition is registered atomically. A second occurrence of
        // this group can only repeat its last canonical member.
        if (!pos->second.empty() && pos->second.back().name==r.name) continue;
        pos->second.push_back({r.name,0,0,-1,-1});
        data.names.push_back(pos->first.c_str());
    }
    output.base.prefix.prefix.prefix.groups=data.names.data();
    output.base.prefix.prefix.prefix.group_count=uint32_t(data.names.size());
}
struct Keys {
    bool failed=false;
    std::vector<std::string> names;
    static void __cdecl add(void* state,const char* key) noexcept {
        auto& self=*static_cast<Keys*>(state);
        if (!key || !*key || self.failed) return;
        try { self.names.emplace_back(key); } catch (...) { self.failed=true; }
    }
};
void __cdecl begin(const YR_SidebarConfigV2* cfg,YR_AttachHasV1 has,YR_ListEntriesV1 keys) noexcept {
    reset();
    if (!cfg || !cfg->read || !has || !keys) return;
    try {
        // Shared registration explicitly opts this ID into one lifecycle.
        // Process it first so an old redundant registration cannot mask it.
        // One registry walk per layer. Copy keys first, because read() may
        // reposition the host's section cursor. Never retain the INI view.
        for (const auto* section:{"AETypes","AttachEffectTypes"}) for (auto layer:{YR_INI_RULES,YR_INI_MAP}) {
            const Read catalog{*cfg,has,section};
            Keys list;
            keys(cfg->context,layer,catalog.id,Keys::add,&list);
            if (list.failed) { reset(); return; }
            for (const auto& key:list.names) {
                auto id=catalog.text(key.c_str(),layer);
                register_type({*cfg,has,id.c_str()},!_stricmp(section,"AETypes"));
            }
        }
        // Visit only declared emitters, once after all layers, so required
        // marker names can resolve forward references. No per-tick INI reads.
        for (auto it=auras.begin();it!=auras.end();) {
            const Read ini{*cfg,has,it->first.c_str()};
            if (!it->second.bind(ini,[](const char* id){return definitions.contains(id);}) || ini.invalid)
                it=auras.erase(it);
            else ++it;
        }
    } catch (...) { reset(); }
}
// Prepare one immutable edit per configured weapon / infiltrated building.
// Each source list is expanded only during bind. No group search, borrowed
// INI, scratch allocation or lookup of individual effects on each shot.
void bindEdit(Row& row,const Read& ini,bool spy) {
    const std::string prefix=spy ? "SpyEffect.AttachEffect." : "AttachEffect.";
    const auto list=[&](const char* suffix){return ini.list((prefix+suffix).c_str());};
    const auto add=list("AttachTypes"),remove=list("RemoveTypes"),sets=list("RemoveGroups");
    if (add.empty() && remove.empty() && sets.empty()) return;
    const auto durations=list("DurationOverrides"),low=list("CumulativeRemoveMinCounts"),
        high=list("CumulativeRemoveMaxCounts");
    const auto at=[](const auto& v,size_t i) {
        return v.empty() ? 0 : Read::parse(v[(std::min)(i,v.size()-1)],0);
    };
    for (size_t i=0;i<add.size();++i) {
        if (const auto* r=rule(add[i].c_str()))
            row.grants.push_back({r->name,(std::max)(-1,at(durations,i)),0,-1,-1,0});
    }
    // ABI requires unique removal names. An explicit entry takes precedence
    // over an overlapping group, and group expansion retains registry order.
    // Both paths use the same registry-owned name pointer. The value
    // tracks first membership in the group list, whose count indices
    // restart at zero independently of explicit RemoveTypes.
    std::map<const char*,bool> seen;
    const auto drop=[&](const char* name,size_t i) {
        row.drops.push_back({name,uint32_t((std::max)(0,at(low,i))),uint32_t((std::max)(0,at(high,i)))});
    };
    for (size_t i=0;i<remove.size();++i) {
        const auto* r=rule(remove[i].c_str());
        if (r && seen.try_emplace(r->name,false).second) drop(r->name,i);
    }
    size_t pos=0;
    for (const auto& name:sets) {
        const auto it=groups.find(name);
        if (it==groups.end()) continue;
        for (const auto& item:it->second) {
            const auto [slot,fresh]=seen.try_emplace(item.name,false);
            if (slot->second) continue;
            slot->second=true;
            if (fresh) drop(item.name,pos);
            ++pos;
        }
    }
    if (row.grants.size()+row.drops.size()>YR_EFFECT_MAX_ITEMS ||
        (row.grants.empty() && row.drops.empty())) return;
    auto& edit=row.edit;
    edit.struct_size=sizeof(edit);
    if (ini.flag((prefix+"CumulativeRefreshAll").c_str())) edit.flags|=YR_B_REFRESH_ALL;
    if (ini.flag((prefix+"CumulativeRefreshAll.OnAttach").c_str())) edit.flags|=YR_B_REFRESH_ATTACH;
    if (ini.flag((prefix+"CumulativeRefreshSameSourceOnly").c_str(),true)) edit.flags|=YR_B_SAME_SOURCE;
    edit.add_count=uint32_t(row.grants.size());edit.add=row.grants.data();
    edit.remove_count=uint32_t(row.drops.size());edit.remove=row.drops.data();
}
void __cdecl bind(const YR_SidebarConfigV2* cfg,YR_AttachHasV1 has,const char* id,uint32_t kind) noexcept {
    if (!id || !*id || kind>YR_AE_HOUSE || definitions.empty() || !cfg || !cfg->read || !has) return;
    try {
        const Read ini{*cfg,has,id};
        auto& table=rows[kind];
        if (auto it=table.find(id);it!=table.end()) {
            policies.erase(&it->second.output);
            table.erase(it);
        }
        Row row;
        auto& b=row.output;
        b.struct_size=sizeof(b);
        uint32_t reqPlain=0,blkPlain=0;
        int reqHouses=0,blkHouses=0;
        const auto select=[&](Items& out,const char* key,const char* grouping=nullptr) -> uint32_t {
            for (const auto& name:ini.list(key))
                if (auto* r=rule(name.c_str())) out.push_back({r->name,0,0,-1,-1});
            // Original passes index their counts per list, so the plain
            // names before group expansions need their own split point.
            const uint32_t plain=uint32_t(out.size());
            if (grouping) for (const auto& group:ini.list(grouping)) {
                const auto found=groups.find(group);
                if (found!=groups.end()) out.insert(out.end(),found->second.begin(),found->second.end());
            }
            return plain;
        };
        // A negative count can only fail a comparison in the original, so
        // the values pass through unclamped.
        const auto counts=[&](const char* key) {
            std::vector<int32_t> out;
            for (const auto& s:ini.list(key)) out.push_back(Read::parse(s,0));
            return out;
        };
        if (kind==YR_AE_WEAPON) {
            reqPlain=select(row.required,"AttachEffect.RequiredTypes","AttachEffect.RequiredGroups");
            blkPlain=select(row.blocked,"AttachEffect.DisallowedTypes","AttachEffect.DisallowedGroups");
            b.self=ini.flag("AttachEffect.CheckOnFirer");
            row.reqMin=counts("AttachEffect.RequiredMinCounts");
            row.reqMax=counts("AttachEffect.RequiredMaxCounts");
            row.blkMin=counts("AttachEffect.DisallowedMinCounts");
            row.blkMax=counts("AttachEffect.DisallowedMaxCounts");
            reqHouses=int(HouseMask(ini,"AttachEffect.Required.Houses"));
            blkHouses=int(HouseMask(ini,"AttachEffect.Disallowed.Houses"));
        } else if (kind==YR_AE_HOUSE) {
            // AttachOnOwnerChange gate. The country section decides; the
            // General section supplies the default. Nothing publishes for
            // a closed gate or an empty list.
            if (!ini.flag("AttachEffect.AttachOnOwnerChange",
                Read{*cfg,has,"General"}.flag("AttachEffects.AttachOnOwnerChange"))) return;
        } else {
            if (kind==YR_AE_UNIT) select(row.passenger,"Passenger.AttachEffect.AttachTypes");
            else {
                const uint32_t remPlain=select(row.remove,"AttachEffect.RemoveTypes","AttachEffect.RemoveGroups");
                // Plain RemoveTypes index their own count list and group
                // members restart at zero, as the edit path does. The
                // pre-expanded arrays line up with the merged remove list.
                const auto low=counts("AttachEffect.CumulativeRemoveMinCounts"),
                    high=counts("AttachEffect.CumulativeRemoveMaxCounts");
                if (!low.empty() || !high.empty()) {
                    const auto at=[&](const std::vector<int32_t>& v,size_t i) {
                        return v.empty() ? 0 : uint32_t((std::max)(0,v[(std::min)(i,v.size()-1)]));
                    };
                    for (size_t i=0;i<row.remove.size();++i) {
                        const size_t k=i<remPlain ? i : i-remPlain;
                        row.remMin.push_back(int32_t(at(low,k)));
                        row.remMax.push_back(int32_t(at(high,k)));
                    }
                }
            }
            const auto add=ini.list("AttachEffect.AttachTypes");
            if (!add.empty()) {
                const auto durations=ini.list("AttachEffect.DurationOverrides");
                const auto initial=ini.list("AttachEffect.InitialDelays");
                const auto delays=ini.list("AttachEffect.Delays");
                const auto recreate=ini.list("AttachEffect.RecreationDelays");
                for (size_t n=0;n<add.size();++n) {
                    const auto* r=rule(add[n].c_str());
                    if (!r) continue;
                    auto at=[&](const auto& values,int def) {
                        return values.empty() ? def : Read::parse(values[(std::min)(n,values.size()-1)],def);
                    };
                    row.add.push_back({r->name,at(durations,0),(std::max)(0,at(initial,0)),
                        kind==YR_AE_UNIT || kind==YR_AE_HOUSE ? at(delays,r->struct_size>=sizeof(YR_AttachUnifiedRuleV1) && reinterpret_cast<const YR_AttachUnifiedRuleV1*>(r)->unified ? -1 : 0) : -1,
                        kind==YR_AE_UNIT || kind==YR_AE_HOUSE ? at(recreate,-1) : -1});
                }
                if (kind==YR_AE_WARHEAD) {
                    row.sourceLimit=ini.integer("AttachEffect.CumulativeSourceMaxCount",-1);
                    const Read general{*cfg,has,"General"};
                    row.replaceLonger=ini.flag("AttachEffect.ReplaceLongerDuration",
                        general.flag("AttachEffect.ReplaceLongerDuration"));
                    if (general.invalid && !has(cfg->context,YR_INI_MAP,id,"AttachEffect.ReplaceLongerDuration") &&
                        !has(cfg->context,YR_INI_RULES,id,"AttachEffect.ReplaceLongerDuration")) return;
                }
                b.refresh_all=ini.flag("AttachEffect.CumulativeRefreshAll");
                b.refresh_on_attach=ini.flag("AttachEffect.CumulativeRefreshAll.OnAttach");
                b.same_source=ini.flag("AttachEffect.CumulativeRefreshSameSourceOnly",true);
            }
        }
        if (kind==YR_AE_UNIT || kind==YR_AE_WEAPON) bindEdit(row,ini,kind==YR_AE_UNIT);
        // The previous binding has already been retired. Do not publish a
        // partial edit if even one list, including passenger edits, was cut.
        if (ini.invalid) return;
        if (row.add.empty() && row.remove.empty() && row.passenger.empty() && row.required.empty() && row.blocked.empty()) {
            if (!row.edit.struct_size) return;
            b.struct_size=0;
        }
        const auto view=[](const Items& v){return YR_AttachListV1{v.data(),uint32_t(v.size())};};
        b.add=view(row.add); b.remove=view(row.remove); b.passenger=view(row.passenger);
        b.required=view(row.required); b.blocked=view(row.blocked);
        // Count arrays without names are a no-op in the original, so the
        // tail only publishes alongside a non-empty name list.
        if (kind==YR_AE_WEAPON && (row.required.size() || row.blocked.size())) {
            auto& f=row.filter;
            f.required_min_count=uint32_t(row.reqMin.size());
            f.required_max_count=uint32_t(row.reqMax.size());
            f.blocked_min_count=uint32_t(row.blkMin.size());
            f.blocked_max_count=uint32_t(row.blkMax.size());
            f.required_types=reqPlain;
            f.blocked_types=blkPlain;
            f.required_min=row.reqMin.data();
            f.required_max=row.reqMax.data();
            f.blocked_min=row.blkMin.data();
            f.blocked_max=row.blkMax.data();
            f.required_any=ini.flag("AttachEffect.Required.Any");
            f.blocked_any=ini.flag("AttachEffect.Disallowed.Any");
            f.required_houses=reqHouses;
            f.blocked_houses=blkHouses;
            f.ignore_same_source=ini.flag("AttachEffect.IgnoreFromSameSource");
            f.same_source_only=ini.flag("AttachEffect.SameSourceOnly");
            if (f.required_min_count || f.required_max_count || f.blocked_min_count ||
                f.blocked_max_count || f.required_any || f.blocked_any ||
                f.required_houses || f.blocked_houses ||
                f.ignore_same_source || f.same_source_only)
                b.struct_size=sizeof(YR_AttachWeaponFilterV1);
        }
        if (kind==YR_AE_WARHEAD && row.remove.size() &&
            (row.remMin.size() || row.remMax.size())) {
            auto& t=row.cumrem;
            t.remove_min_count=uint32_t(row.remMin.size());
            t.remove_max_count=uint32_t(row.remMax.size());
            t.remove_min=row.remMin.data();
            t.remove_max=row.remMax.data();
            b.struct_size=sizeof(YR_AttachCumulativeRemoveV1);
        }
        const auto& stored=table.emplace(id,std::move(row)).first->second;
        if (!stored.add.empty()) policies.emplace(&stored.output,&stored);
    } catch (...) {}
}
}
namespace {
// The host already excluded passenger-owned leases and mismatched sources
// when reporting a candidate. A full stack with no eligible lease cannot
// refresh. Normal insertion retains the binding's RefreshAll behavior.
int32_t __cdecl InsertEffect(const char* name,int32_t count,int32_t limit,int32_t duration,
    int32_t candidate,int32_t) noexcept {
    if (!name || !*name || count<0 || limit< -1) return -1;
    if (!duration || !limit) return 0;
    if (limit<0 || count<limit) return 1;
    if (!candidate) return 0;
    const auto* type=rule(name);
    if (!type) return -1;
    return type->cumulative ? 1 : 2;
}
int32_t __cdecl DecideEffect(const YR_AttachCandidateV1* c) noexcept {
    if (!c || c->struct_size<sizeof(*c) || !c->effect || !*c->effect ||
        !c->binding || !c->item || c->count<0 || c->limit< -1 ||
        c->source_count<0 || c->source_count>c->count ||
        c->eligible_count<0 || c->eligible_count>c->count || c->remaining< -1 ||
        ((c->eligible_count==0)!=(c->remaining==0))) return -1;
    const auto found=policies.find(c->binding);
    if (found==policies.end()) return -1;
    // Validate the item address without dereferencing a foreign descriptor.
    const auto& p=*found->second;
    const auto first=reinterpret_cast<uintptr_t>(p.add.data());
    const auto offset=reinterpret_cast<uintptr_t>(c->item)-first;
    if (offset%sizeof(YR_AttachItemV1) || offset/sizeof(YR_AttachItemV1)>=p.add.size()) return -1;
    const auto& item=p.add[offset/sizeof(YR_AttachItemV1)];
    if (_stricmp(item.name,c->effect)) return -1;
    const auto* type=rule(item.name);
    if (!type || type->limit!=c->limit) return -1;
    if (!c->duration || !c->limit) return 0;
    const bool full=c->limit>0 && c->count>=c->limit;
    const bool capped=type->cumulative && p.sourceLimit>=0 && c->source_count>=p.sourceLimit;
    if (!full && !capped) return 1;
    if (!c->eligible_count) return 0;
    if (type->cumulative && p.output.refresh_all) return 3;
    // Match CreateAndAttach's signed comparison, including permanent -1.
    auto remaining=c->remaining;
    if (remaining>0 && c->struct_size>=sizeof(YR_AttachTimingV1)) {
        const auto wait=reinterpret_cast<const YR_AttachTimingV1*>(c)->pending;
        if (wait<0 || wait>=remaining) return -1;
        remaining-=wait;
    }
    return p.replaceLonger || c->duration>=remaining ? 2 : 0;
}
// Mix Techno/Hooks.cpp GetExperienceMultiplier. The engine supplies the
// same active effects in both preview and commit, so no second walk here.
double __cdecl Experience(const char* name,double accumulated,double factor) noexcept {
    if (!name || !*name || !std::isfinite(accumulated) || !std::isfinite(factor) ||
        accumulated<0 || factor<0) return -1.;
    if (!factor || !accumulated) return 0.;
    if (factor==1.) return accumulated;
    const auto maximum=(std::numeric_limits<double>::max)();
    return factor>1. && accumulated>maximum/factor ? maximum : accumulated*factor;
}
}
const PhobosTaunt::Rule* PhobosAttach::Aura(const char* id) noexcept {
    if (!id) return nullptr;
    auto it=auras.find(id);
    return it!=auras.end() && !it->second.required.empty() ? &it->second : nullptr;
}
const PhobosAttach::IconRange* PhobosAttach::IconPolicy(const char* id) noexcept {
    const auto it=definitions.find(id);
    return it==definitions.end() ? nullptr : &it->second.icons;
}
bool PhobosAttach::Taunting() noexcept {return !auras.empty();}
bool PhobosAttach::Scaling() noexcept {return anyScale;}
void PhobosAttach::Scale(const char* id,double& product,int& frames) noexcept {
    const auto it=definitions.find(id);
    if (it!=definitions.end() && it->second.scale!=1.) {
        product*=it->second.scale;
        frames=(std::max)(frames,it->second.transition);
    }
}
int PhobosAttach::Input(const YR_BEventV1& event,YR_BReplyV1& out) noexcept {
    if (!event.data.edit.name || (event.kind!=1 && event.kind!=2)) return YR_B_PASS;
    const auto& table=rows[event.kind==1 ? YR_AE_WEAPON : YR_AE_UNIT];
    const auto it=table.find(event.data.edit.name);
    if (it==table.end() || !it->second.edit.struct_size) return YR_B_PASS;
    out.value=1;
    out.edits=&it->second.edit;
    return YR_B_SET;
}
int PhobosAttach::Change(const YR_BEventV1& event,YR_BReplyV1& out,const YR_BOperationsV1* ops) noexcept {
    const auto& c=event.data.change;
    if (event.kind<YR_B_ACTIVATE_LAYER || event.kind>YR_B_DEATH_LAYER ||
        unsigned(c.first)>1 || unsigned(c.last)>1 || unsigned(c.cloaked)>1 ||
        (event.actor.generation && event.owner.generation && event.actor.generation!=event.owner.generation) ||
        !c.layer || c.layer->struct_size<sizeof(*c.layer) ||
        !std::memchr(c.layer->name,0,sizeof(c.layer->name))) return YR_B_PASS;
    // A dying recipient can already have lost its live registration.
    // Only its one-shot can still use the committed position and house.
    const auto& actor=event.actor;
    if (event.instance<=0 || (!actor.generation && !event.owner.generation) ||
        (actor.registration ? (!actor.generation || actor.id!=event.instance ||
            unsigned(actor.kind)>YR_TECHNO_BUILDING) : event.kind!=YR_B_DEATH_LAYER) ||
        (c.first && (event.kind!=YR_B_ACTIVATE_LAYER || !c.layer->count)) ||
        (c.last && (event.kind==YR_B_ACTIVATE_LAYER || c.layer->count))) return YR_B_PASS;
    const auto it=definitions.find(c.layer->name);
    if (it==definitions.end()) return YR_B_PASS;
    const auto& d=it->second;
    const bool cumulative=d.tint.base.base.base.base.base.prefix.prefix.prefix.base.cumulative!=0;
    const OneShot* fx=nullptr;
    const char* next=nullptr;
    if (event.kind==YR_B_ACTIVATE_LAYER) {
        fx=cumulative && !c.first ? &d.stack : &d.first;
    } else {
        const unsigned bit=1u<<event.kind;
        if ((d.endMask&bit) && (!cumulative || !d.endOnce || c.last)) fx=&d.finish;
        if (event.kind!=YR_B_DEATH_LAYER && (d.nextMask&bit) &&
            (!cumulative || !d.nextOnce || c.last) && !d.successor.empty()) {
            if (const auto* target=rule(d.successor.c_str())) next=target->name;
        }
    }
    int anim=-1;
    const auto generation=event.owner.generation ? event.owner.generation : event.actor.generation;
    if (fx && !fx->name.empty() && !(c.cloaked && fx->hide) && ops &&
        ops->struct_size>=offsetof(YR_BOperationsV1,asset)+sizeof(ops->asset) && ops->asset && generation)
        anim=ops->asset(generation,YR_TYPE_ANIM,fx->name.c_str(),-1);
    if (anim==INT_MAX) anim=-1;
    if (anim<0 && !next) return YR_B_PASS;
    out.value=1;
    out.dx=anim<0 ? 0 : anim+1;
    out.next_layer=next;
    out.dy=next ? d.duration : 0;
    return YR_B_SET;
}
extern "C" const YR_AttachEffectV1* PhobosAttachAPI() {
    static const YR_AttachSyncV1 api{{{{sizeof(api),reset,begin,bind,rule,binding,enabled},
        InsertEffect,Experience},DecideEffect},PhobosAttach::moduleKey,PhobosAttach::moduleConfig};
    return &api.base.base.base;
}
extern "C" const YR_InterceptorV1* PhobosInterceptorAPI() {
    static const YR_InterceptorV1 api{sizeof(api),clear_interceptors,configure_interceptor,interceptor};
    return &api;
}
