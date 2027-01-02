// SPDX-License-Identifier: GPL-3.0-or-later
#include "rule_views.h"
#include "shield_policy.h"
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstring>
#include <set>
#include <map>
#include <vector>
#include "shield_recovery.h"
#include "passenger_rules.h"
#include <string>

namespace {
using namespace PhobosShield;
struct CaseLess {
    using is_transparent=void;
    bool operator()(const std::string& a,const std::string& b) const noexcept {return _stricmp(a.c_str(),b.c_str())<0;}
    bool operator()(const std::string& a,const char* b) const noexcept {return _stricmp(a.c_str(),b)<0;}
    bool operator()(const char* a,const std::string& b) const noexcept {return _stricmp(a,b.c_str())<0;}
};
using Names=std::set<std::string,CaseLess>;
Names registered,immune;
std::map<std::string,std::string,CaseLess> defaultWeapons;
std::string breakWeapon(const PhobosRules::Rules& src,const char* key) {
    char name[128]{};
    if (src.text(key,name)!=PhobosRules::Result::Applied || IsBlank(name) || IsDefault(name)) return {};
    return name;
}
struct Filter {
    bool enabled=false,overridden=false;
    Names types;
    bool matches(const char* shield) const {
        return enabled && (types.empty() || types.contains(shield));
    }
};
struct Inheritance { Filter allowed,denied; };
std::map<std::string,Inheritance,CaseLess> inheritance;
// Mix ShieldClass::BreakShield. Build ordered names and their pointer
// table once per configured list. Duplicates are selection weights.
// Moving a vector transfers its storage, including inline string buffers.
struct Art {
    std::vector<std::string> names;
    std::vector<const char*> view;
    Art()=default;
    PH_ShieldNamesV1 namesView() const {
        return {view.empty()?nullptr:view.data(),uint32_t(view.size())};
    }
    Art(Art&&) noexcept=default;
    Art& operator=(Art&&) noexcept=default;
};
// Configuration outputs only. A single borrowed result suffices. There is
// no per-warhead retained copy of edit, hit or respawn name lists.
struct {Art hit,respawn,enabled,attach,remove;} scratch;
std::map<std::string,Art,CaseLess> shieldArt,warheadArt;
// One token pass per supplied layer, only when binding. Sets are queried
// directly at impact. Ordered vectors retain duplicate selection weights.
// A rejected map layer never partially overwrites the rules result.
template<class List>
bool readNames(const Rules& src,const char* key,List& selected,bool resolve,
               size_t limit,bool* overridden=nullptr) {
    using namespace YRpp::Ini;
    bool present=false,valid=false;
    auto parse=[&](std::string_view text) {
        List staged;
        const bool cleared=IsDefault(text);
        while (!cleared && !text.empty()) {
            const auto end=text.find_first_of(", \t");
            const auto token=Trim(text.substr(0,end));
            if (token.size()>=128) return false;
            if (!token.empty() && !IsBlank(token)) {
                std::string name(token);
                const auto it=resolve ? registered.find(name) : registered.end();
                if (!resolve || it!=registered.end()) {
                    if (staged.size()==limit) return false;
                    if (resolve) name=*it;
                    staged.insert(staged.end(),std::move(name));
                }
            }
            if (end==text.npos) break;
            text=Trim(text.substr(end+1));
        }
        selected.swap(staged);
        if (overridden) *overridden=!cleared;
        return true;
    };
    // Configuration can run deep in the host's scenario setup. Use a
    // short probe for common lists and allocate only on possible overflow.
    auto layer=[&](uint32_t source) {
        char small[256]{};
        auto read=[&](char* dst,uint32_t size) {
            return src.ini.read(src.ini.context,source,src.section,key,dst,size);
        };
        const int n=read(small,sizeof(small));
        if (!n) return;
        present=true;
        auto accept=[&](const char* text,int length,int capacity) {
            if (length>0 && length<capacity-1 && !text[length] && !std::memchr(text,0,length) &&
                parse(Trim({text,size_t(length)}))) valid=true;
        };
        if (n>0 && n<int(sizeof(small))-1) accept(small,n,sizeof(small));
        else {
            constexpr int capacity=32770;
            std::vector<char> buffer(capacity);
            accept(buffer.data(),read(buffer.data(),capacity),capacity);
        }
    };
    layer(YR_INI_RULES);
    layer(YR_INI_MAP);
    return !present || valid;
}
Art readArt(const Rules& src,const char* key,bool resolve=false) {
    Art selected;
    readNames(src,key,selected.names,resolve,256);
    if (selected.names.empty()) return {};
    selected.view.reserve(selected.names.size());
    for (const auto& name:selected.names) selected.view.push_back(name.c_str());
    return selected;
}
void loadArt(const Rules& src,const char* key,decltype(shieldArt)& index) {
    if (auto it=index.find(src.section);it!=index.end()) index.erase(it);
    auto selected=readArt(src,key);
    if (!selected.names.empty()) index.emplace(src.section,std::move(selected));
}
int32_t __cdecl breakArt(const char* wh,const char* shield,const char* const** names,uint32_t* count) noexcept {
    if (!names || !count || !shield || !*shield || (wh && !*wh) || !registered.contains(shield)) return 0;
    const auto hit=wh ? warheadArt.find(wh) : warheadArt.end();
    const auto it=hit!=warheadArt.end() ? hit : shieldArt.find(shield);
    if (hit==warheadArt.end() && it==shieldArt.end()) return 0;
    *names=it->second.view.data();
    *count=uint32_t(it->second.view.size());
    return 1;
}
struct Impact {
    Filter common,pierce,shatter,heal,respawn;
    std::string weapon;
    bool psychedelic=false;
    int32_t mask(const char* shield) const {
        const bool eligible=common.matches(shield);
        auto applies=[&](const Filter& f) {
            return f.enabled && (f.overridden ? f.matches(shield) : eligible);
        };
        int32_t flags=eligible ? PH_SHIELD_MATCH_ABSORB : 0;
        if (applies(pierce) && (!psychedelic || !immune.contains(shield))) flags|=PH_SHIELD_MATCH_PIERCE;
        if (applies(shatter)) flags|=PH_SHIELD_MATCH_BREAK;
        if (applies(heal)) flags|=PH_SHIELD_MATCH_HEAL;
        if (applies(respawn)) flags|=PH_SHIELD_MATCH_RESPAWN;
        return flags;
    }
};
std::map<std::string,int32_t,CaseLess> byName;
std::vector<Impact> policies;

// Visit each filter only at bind. A shared default avoids duplicating the
// common set four times and leaves an unambiguous explicitly empty list.
bool loadList(const Rules& src,const char* key,Filter& dst,bool resolve=false) {
    return readNames(src,key,dst.types,resolve,INT32_MAX,&dst.overridden);
}

bool bindFilters(const Rules& src,Impact& rule,bool resolve) {
    rule.common.enabled=true;
    rule.heal.enabled=rule.respawn.enabled=resolve;
    return loadList(src,"Shield.AffectTypes",rule.common,resolve) &&
        (!rule.pierce.enabled || loadList(src,"Shield.Penetrate.Types",rule.pierce,resolve)) &&
        (!rule.shatter.enabled || loadList(src,"Shield.Break.Types",rule.shatter,resolve)) &&
        (!resolve || (loadList(src,"Shield.Respawn.Types",rule.respawn,true) &&
                      loadList(src,"Shield.SelfHealing.Types",rule.heal,true)));
}

bool readEdits(const Rules&,PH_ShieldEditV1&);
bool readEffects(const Rules&,const Impact&,PH_ShieldEffectsV1&);
int bindWarhead(const YR_SidebarConfigV2* cfg,const char* id,int32_t* cookie,PH_ShieldEffectsV1* full) noexcept try {
    if (!cfg || !cfg->read || !id || !*id || !cookie || registered.empty()) return 0;
    const Rules src{*cfg,id,full!=nullptr};
    if (auto i=byName.find(id);i!=byName.end()) policies[i->second]={};
    loadArt(src,"Shield.BreakAnim",warheadArt);
    Impact rule;
    rule.psychedelic=src.flag("Psychedelic",0)!=0;
    rule.pierce.enabled=rule.psychedelic || src.flag("Shield.Penetrate",0);
    rule.shatter.enabled=src.flag("Shield.Break",0)!=0;
    rule.weapon=breakWeapon(src,"Shield.BreakWeapon");
    const bool active=rule.pierce.enabled || rule.shatter.enabled || !rule.weapon.empty();
    if (full) {
        if (!readEffects(src,rule,*full)) return 0;
    } else if (!active) return 0;
    if (!bindFilters(src,rule,full!=nullptr)) return 0;
    if (auto it=byName.find(id);it!=byName.end()) {
        policies[it->second]=std::move(rule);
        *cookie=it->second;
    } else {
        if (policies.size()>=INT32_MAX) return 0;
        const auto index=int32_t(policies.size());
        policies.emplace_back(std::move(rule));
        try {byName.emplace(id,index);} catch (...) {policies.pop_back();throw;}
        *cookie=index;
    }
    return 1;
} catch (...) {return 0;}

int32_t __cdecl warhead(const YR_SidebarConfigV2* cfg,const char* id,int32_t* cookie) noexcept {
    return bindWarhead(cfg,id,cookie,nullptr);
}
int32_t __cdecl effects(const YR_SidebarConfigV2* cfg,const char* id,PH_ShieldEffectsV1* out) noexcept {
    if (!out) return 0;
    *out={};
    return bindWarhead(cfg,id,&out->cookie,out);
}
int32_t __cdecl matches(int32_t cookie,const char* shield) noexcept {
    if (uint32_t(cookie)>=policies.size() || !shield || !*shield) return -1;
    const auto& rule=policies[cookie];
    if (!rule.common.enabled || !registered.contains(shield)) return -1;
    return rule.mask(shield);
}
int32_t __cdecl impact(int32_t cookie,const char* shield) noexcept {
    if (uint32_t(cookie)>=policies.size() || !shield || !*shield) return -1;
    // The V1 prefix can express only one result. Preserve its original
    // break priority while the full suffix exposes the independent bits.
    const int mask=policies[cookie].mask(shield);
    if (mask&PH_SHIELD_MATCH_BREAK) return PH_SHIELD_BREAK;
    if (mask&PH_SHIELD_MATCH_PIERCE) return PH_SHIELD_PIERCE;
    return PH_SHIELD_COVER;
}

// Pure selection. Only the host can observe the HP transition and
// validate the carrier after Tag callbacks. Never fire from this query.
int32_t __cdecl fracture(int32_t stage,const char* wh,const char* shield,
                         PH_ShieldBreakV1* out,uint32_t bytes) noexcept {
    if (registered.empty()) return 0;
    if ((!wh && stage!=PH_SHIELD_BROKEN) || (wh && !*wh)) return -1;
    const auto it=wh ? byName.find(wh) : byName.end();
    const auto* rule=it==byName.end() ? nullptr : &policies[it->second];
    if (stage==PH_SHIELD_PROBE) {
        if (shield || out || bytes) return -1;
        return rule && rule->shatter.enabled;
    }
    if ((stage!=PH_SHIELD_DETONATE && stage!=PH_SHIELD_BROKEN) || !out || bytes<sizeof(*out) ||
        !shield || !*shield) return -1;
    if (!registered.contains(shield)) return 0;
    if (stage==PH_SHIELD_DETONATE && (!rule || !(rule->mask(shield)&PH_SHIELD_MATCH_BREAK))) return 0;
    const std::string* selected=nullptr;
    if (rule && !rule->weapon.empty()) selected=&rule->weapon;
    else if (const auto i=defaultWeapons.find(shield);i!=defaultWeapons.end()) selected=&i->second;
    if (!selected && stage==PH_SHIELD_BROKEN) return 0;
    if (selected) std::memcpy(out->weapon,selected->c_str(),selected->size()+1);
    else out->weapon[0]=0;
    return 1;
}

// ShieldClass::GetArmorType checks the deny list only inside the
// nonempty allow branch. The host resolves explicit InheritArmor.From first.
int32_t __cdecl inherit(const char* shield,const char* carrier,int32_t current) noexcept {
    if (!shield || !*shield || !carrier || !*carrier || unsigned(current)>1 ||
        !registered.contains(shield)) return -1;
    if (!current) return 0;
    const auto it=inheritance.find(shield);
    if (it==inheritance.end()) return current;
    const auto& lists=it->second;
    return lists.allowed.types.contains(carrier) && !lists.denied.types.contains(carrier);
}
// ValueableVector<TechnoTypeClass*>::Read drops unresolved pointers.
// Only names in configured allow/deny vectors are visited once at startup.
// Use the host's existing index instead of scanning the four type catalogs.
void __cdecl resolve(int32_t (__cdecl *exists)(const char*)) noexcept {
    if (!exists) return;
    const auto unknown=[&](const std::string& name){return exists(name.c_str())!=1;};
    for (auto it=inheritance.begin();it!=inheritance.end();) {
        auto& gate=it->second;
        std::erase_if(gate.allowed.types,unknown);
        if (gate.allowed.types.empty()) {
            it=inheritance.erase(it);
        } else {
            std::erase_if(gate.denied.types,unknown);
            ++it;
        }
    }
}
void clear() {
    registered.clear();immune.clear();byName.clear();policies.clear();inheritance.clear();defaultWeapons.clear();
    shieldArt.clear();warheadArt.clear();scratch={};
}
int32_t __cdecl begin(const YR_SidebarConfigV2* cfg,YR_ListEntriesV1 values) noexcept {
    clear();
    struct Build { const YR_SidebarConfigV2* cfg; bool failed=false; } context{cfg};
    if (!cfg || !cfg->read || !values) return 0;
    auto visit=[](void* ctx,const char* name) noexcept {
        auto& state=*static_cast<Build*>(ctx);
        if (state.failed || !name || !*name || IsBlank(name) || IsDefault(name) || strlen(name)>=128) return;
        try {
            if (!registered.emplace(name).second) return;
            const Rules src{*state.cfg,name};
            loadArt(src,"BreakAnim",shieldArt);
            if (src.flag("ImmuneToBerserk",0)) immune.emplace(name);
            if (auto w=breakWeapon(src,"BreakWeapon");!w.empty()) defaultWeapons.emplace(name,std::move(w));
            Inheritance gate;
            if (loadList(src,"InheritArmor.Allowed",gate.allowed) && !gate.allowed.types.empty()) {
                // Independent fields. A malformed deny must not drop the
                // valid allow list and broaden inheritance to every type.
                loadList(src,"InheritArmor.Disallowed",gate.denied);
                inheritance.emplace(name,std::move(gate));
            }
        } catch (...) { state.failed=true; }
    };
    // Registration values are visited once per scenario. Runtime lookups
    // use the host's compiled profiles and never enumerate this list.
    values(cfg->context,YR_INI_RULES,"ShieldTypes",visit,&context);
    values(cfg->context,YR_INI_MAP,"ShieldTypes",visit,&context);
    if (context.failed) clear();
    return !registered.empty();
}
static PH_ShieldNamesV1 artNames(const Rules& r,const char* key,Art& storage,bool resolve=false) {
    storage=readArt(r,key,resolve);
    return storage.namesView();
}

template<size_t N>
void readName(const Rules& r,const char* key,char (&name)[N],const char* fallback="") {
    strcpy_s(name,fallback);
    YRpp::Ini::Read<N+2>(r.ini,r.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view text) {
        if (IsBlank(text) || IsDefault(text)) {
            strcpy_s(name,fallback);
            return true;
        }
        return Text::ParseName(text,name);
    });
}

void readFx(const Rules& r,bool wh,PH_ShieldFXV1& fx) {
    auto& animations=wh ? warheadArt : shieldArt;
    if (auto i=animations.find(r.section);i!=animations.end()) fx.break_anim=i->second.namesView();
    fx.hit_anim=artNames(r,wh?"Shield.HitAnim":"HitAnim",scratch.hit);
    fx.respawn_anim=artNames(r,wh?"Shield.Respawn.Anim":"Respawn.Anim",scratch.respawn);
    readName(r,wh?"Shield.Respawn.Weapon":"Respawn.Weapon",fx.respawn_weapon);
    fx.flash=r.flag(wh?"Shield.HitFlash":"HitFlash",wh);
    if (wh) fx.skip_hit=r.flag("Shield.SkipHitAnim",0);
    else {
        if (auto i=defaultWeapons.find(r.section);i!=defaultWeapons.end())
            strcpy_s(fx.break_weapon,i->second.c_str());
        fx.flash_size=Nullable(r,"HitFlash.FixedSize",-1,ShieldInt);
        fx.flash_red=r.flag("HitFlash.Red",1);
        fx.flash_green=r.flag("HitFlash.Green",1);
        fx.flash_blue=r.flag("HitFlash.Blue",1);
        fx.flash_black=r.flag("HitFlash.Black",0);
    }
}

bool readEffects(const Rules& r,const Impact& plan,PH_ShieldEffectsV1& fx) {
    fx.shatter=plan.shatter.enabled;
    fx.absorb=Nullable(r,"Shield.AbsorbPercent",1.,ShieldReal,&fx.has_absorb);
    fx.pass=Nullable(r,"Shield.PassPercent",0.,ShieldReal,&fx.has_pass);
    fx.minimum=Nullable(r,"Shield.ReceivedDamage.Minimum",INT32_MIN,ShieldInt,&fx.has_min);
    fx.maximum=Nullable(r,"Shield.ReceivedDamage.Maximum",INT32_MAX,ShieldInt,&fx.has_max);
    fx.min_multiplier=Real(r,"Shield.ReceivedDamage.MinMultiplier",1.);
    fx.max_multiplier=Real(r,"Shield.ReceivedDamage.MaxMultiplier",1.);
    ReadOverride(r,true,fx.heal);
    ReadOverride(r,false,fx.respawn);
    readFx(r,true,fx.fx);
    strcpy_s(fx.fx.break_weapon,plan.weapon.c_str());
    // Reuse the edit reader so pure attach/remove effects have the same
    // timing, and unknown IDs cannot create an otherwise empty rule.
    const bool edits=readEdits(r,fx.edits);
    if (!plan.pierce.enabled && !fx.shatter && plan.weapon.empty() &&
        !fx.has_absorb && !fx.has_pass && !fx.has_min && !fx.has_max &&
        fx.min_multiplier==1. && fx.max_multiplier==1. &&
        !fx.heal.duration && !fx.heal.reset && !fx.respawn.duration && !fx.respawn.reset &&
        !fx.fx.hit_anim.count && !fx.fx.break_anim.count && !fx.fx.skip_hit && fx.fx.flash &&
        !edits) return false;
    fx.detonate=Nullable(r,"ApplyPerTargetEffectsOnDetonate",
        Rules{r.ini,"CombatDamage"}.flag("ApplyPerTargetEffectsOnDetonate",1),ShieldBool);
    fx.require_verses=r.flag("EffectsRequireVerses",1);
    return true;
}

int animationAction(const Rules& r,const char* key) {
    int result=1;
    YRpp::Ini::Read(r.ini,r.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view text) {
        using Text::detail::EqualIgnoreCase;
        if (EqualIgnoreCase(text,"none")) result=0;
        else if (EqualIgnoreCase(text,"hides")) result=1;
        else if (EqualIgnoreCase(text,"temporal")) result=2;
        else if (EqualIgnoreCase(text,"paused")) result=3;
        else if (EqualIgnoreCase(text,"pausedtemporal")) result=4;
        else return false;
        return true;
    });
    return result;
}

void readPips(const Rules& rules,const char* globalKey,const char* localKey,int32_t (&out)[3]) {
    std::array<int32_t,3> global{-1,-1,-1},local=global;
    auto bind=[&](const char* section,const char* key,auto& target) {
        YRpp::Ini::Read<128>(rules.ini,section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view text) {
            std::array<int32_t,3> parsed{};
            uint32_t count=0;
            if (!YRpp::Ini::List(text,parsed,count,ShieldInt) || count!=3) return false;
            target=parsed;
            return true;
        });
    };
    bind("AudioVisual",globalKey,global);
    bind(rules.section,localKey,local);
    const auto& applied=local[0]==-1 ? global : local;
    out[0]=applied[0]; out[1]=applied[1]; out[2]=applied[2];
}

void readVisual(const Rules& r,PH_ShieldVisualV1& v) {
    const Rules global{r.ini,"AudioVisual"};
    v.yellow=Nullable(r,"ConditionYellow",Nullable(global,"Shield.ConditionYellow",-1.,ShieldReal),ShieldReal);
    v.red=Nullable(r,"ConditionRed",Nullable(global,"Shield.ConditionRed",-1.,ShieldReal),ShieldReal);
    readPips(r,"Pips.Shield","Pips",v.pips);
    readPips(r,"Pips.Shield.Building","Pips.Building",v.building);
    v.empty=Nullable(r,"Pips.Building.Empty",Nullable(global,"Pips.Shield.Building.Empty",0,ShieldInt),ShieldInt);
    v.hide=r.flag("Pips.HideIfNoStrength",0);
    char background[128]{};
    readName(global,"Pips.Shield.Background",background,"PIPBRD.SHP");
    readName(r,"Pips.Background",v.background,background);
    readName(r,"IdleAnim",v.idle[0]);
    readName(r,"IdleAnim.ConditionYellow",v.idle[1]);
    readName(r,"IdleAnim.ConditionRed",v.idle[2]);
    readName(r,"IdleAnimDamaged",v.idle[3]);
    readName(r,"IdleAnimDamaged.ConditionYellow",v.idle[4]);
    readName(r,"IdleAnimDamaged.ConditionRed",v.idle[5]);
    v.temporal_action=animationAction(r,"IdleAnim.TemporalAction");
    v.offline_action=animationAction(r,"IdleAnim.OfflineAction");
    v.tint[0]=v.tint[1]=v.tint[2]=-1;
    YRpp::Ini::Read<96>(r.ini,r.section,"Tint.Color",YR_INI_RULES,YR_INI_MAP,[&](std::string_view text) {
        std::array<int32_t,3> color{};
        uint32_t count=0;
        if (!YRpp::Ini::List(text,color,count,ShieldInt) || count!=3 ||
            unsigned(color[0])>255 || unsigned(color[1])>255 || unsigned(color[2])>255) return false;
        v.tint[0]=color[0]; v.tint[1]=color[1]; v.tint[2]=color[2];
        return true;
    });
    v.tint_intensity=Real(r,"Tint.Intensity",0.);
    unsigned houses=15;
    PhobosCargo::Houses(r,"Tint.VisibleToHouses",houses);
    v.tint_houses=int32_t(houses);
    readFx(r,false,v.fx);
}

bool readRule(const Rules& profile,YR_ShieldRuleV1& r,PH_ShieldTypeV1* full) {
    strcpy_s(r.name,profile.section);
    r.maximum=profile.number("Strength",0,0,INT32_MAX);
    if (!r.maximum) return false;
    // Mix ShieldClass::SetHP caps only at the top.
    r.initial=std::clamp(Nullable(profile,"InitialStrength",r.maximum,full ? ShieldInt : Text::ParseInt),
                         full ? INT32_MIN : 0,r.maximum);
    PH_ShieldClockV1 heal{},respawn{};
    ReadRecovery(profile,r,heal,respawn,full!=nullptr);
    const double absorb=full ? Real(profile,"AbsorbPercent",1.) : profile.real("AbsorbPercent",1.,-DBL_MAX,DBL_MAX);
    const double pass=full ? Real(profile,"PassPercent",0.) : profile.real("PassPercent",0.,-DBL_MAX,DBL_MAX);
    // Only the backwards-compatible view quantizes rates to thousandths.
    r.absorb=int(std::round(1000.*std::clamp(absorb,0.,1.)));
    r.pass=int(std::round(1000.*std::clamp(pass,0.,1.)));
    r.discard=profile.flag("AbsorbOverDamage",0);
    r.offset=profile.number("BracketDelta",0,INT32_MIN,INT32_MAX);
    if (!full) r.offset=std::clamp(r.offset,-128,128);
    if (full) {
        full->heal=heal;
        full->respawn=respawn;
        full->absorb=absorb;
        full->pass=pass;
    }
    return true;
}

int32_t __cdecl typeInfo(const YR_SidebarConfigV2* cfg,const char* name,PH_ShieldTypeV1* out) noexcept try {
    if (!cfg || !cfg->read || !name || !*name || !out) return 0;
    *out={};
    const auto found=registered.find(name);
    if (found==registered.end()) return 0;
    const Rules r{*cfg,found->c_str()};
    if (!readRule(r,out->rule,out)) return 0;
    out->minimum=r.number("ReceivedDamage.Minimum",INT32_MIN,INT32_MIN,INT32_MAX);
    out->maximum=r.number("ReceivedDamage.Maximum",INT32_MAX,INT32_MIN,INT32_MAX);
    out->apply_armor=Nullable(r,"ApplyArmorMult",Rules{*cfg,"CombatDamage"}.flag("ShieldApplyArmorMult",0),ShieldBool);
    out->transfer=Nullable(r,"AllowTransfer",-1,ShieldBool);
    out->convert=Nullable(r,"AllowTransfer.Convert",-1,ShieldBool);
    out->immune_crit=r.flag("ImmuneToCrit",0);
    out->immune_berserk=immune.contains(name);
    out->powered=r.flag("Powered",0);
    readName(r,"Armor",out->armor,"none");
    readName(r,"InheritArmor.From",out->inherit_from);
    out->inherit=r.flag("InheritArmorFromTechno",0);
    out->enabled_by=artNames(r,"SelfHealing.EnabledBy",scratch.enabled);
    readVisual(r,out->visual);
    return 1;
} catch (...) {return 0;}
int32_t __cdecl named(const YR_SidebarConfigV2* cfg,const char* type,YR_ShieldRuleV1* out) noexcept {
    if (!cfg || !cfg->read || !type || !*type || !out) return 0;
    *out={};
    const auto it=registered.find(type);
    return it!=registered.end() && readRule({*cfg,it->c_str(),false},*out,nullptr);
}

int32_t __cdecl carrier(const YR_SidebarConfigV2* cfg,const char* type,char* out,uint32_t bytes) noexcept {
    if (!cfg || !cfg->read || !type || !*type || !out || !bytes || registered.empty()) return 0;
    char name[128]{};
    if (PhobosRules::Rules{*cfg,type}.text("ShieldType",name)!=PhobosRules::Result::Applied) return 0;
    const auto it=registered.find(name);
    if (it==registered.end() || it->size()>=bytes) return 0;
    std::memcpy(out,it->c_str(),it->size()+1);
    return 1;
}
int32_t __cdecl bindSigned(const YR_SidebarConfigV2* cfg,const char* type,YR_ShieldRuleV1* out) noexcept {
    char name[128]{};
    if (!out || !carrier(cfg,type,name,sizeof(name))) return 0;
    *out={};
    return readRule({*cfg,name,false},*out,nullptr);
}
int32_t __cdecl idle(const YR_SidebarConfigV2* cfg,const char* name,PH_ShieldIdleV1* out) noexcept {
    if (!cfg || !cfg->read || !name || !out || !registered.contains(name)) return 0;
    *out={};
    const Rules src{*cfg,name,false};
    readName(src,"IdleAnim",out->animation);
    out->temporal_action=animationAction(src,"IdleAnim.TemporalAction");
    return 1;
}
bool readEdits(const Rules& src,PH_ShieldEditV1& out) {
    const auto add=artNames(src,"Shield.AttachTypes",scratch.attach,true);
    const auto remove=artNames(src,"Shield.RemoveTypes",scratch.remove,true);
    out.attach=add.names;
    out.attach_count=add.count;
    out.remove=remove.names;
    out.remove_count=remove.count;
    out.remove_all=src.flag("Shield.RemoveAll",0);
    if (!add.count && !remove.count && !out.remove_all) return false;
    out.replace_only=src.flag("Shield.ReplaceOnly",0);
    out.replace_nonrespawning=src.flag("Shield.ReplaceNonRespawning",0);
    out.inherit_state=src.flag("Shield.InheritStateOnReplace",0);
    out.minimum_delay=src.number("Shield.MinimumReplaceDelay",0,0,INT32_MAX);
    return true;
}
int32_t __cdecl edit(const YR_SidebarConfigV2* cfg,const char* name,PH_ShieldEditV1* out) noexcept try {
    if (!cfg || !cfg->read || !name || !*name || !out) return 0;
    *out={};
    return readEdits({*cfg,name,false},*out);
} catch (...) {return 0;}
// Older callers reject an entire shield profile if its heal is negative.
int32_t __cdecl bind(const YR_SidebarConfigV2* cfg,const char* type,YR_ShieldRuleV1* out) noexcept {
    if (!bindSigned(cfg,type,out)) return 0;
    out->heal=(std::max)(0,out->heal);
    return 1;
}
}
extern "C" const YR_ShieldPolicyV1* PhobosShieldAPI() {
    static const PH_ShieldBindingV1 api{{{
        {{{{{{{sizeof(api),begin,bind},PhobosRules::bind_defense},warhead,impact},inherit},fracture},breakArt},
            bindSigned},edit,named,idle}, typeInfo,effects,matches},carrier,resolve};
    return &api.base.base.base.base.base.base.base.base.base;
}
