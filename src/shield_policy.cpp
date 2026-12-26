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
#include <string>

namespace {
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
    if (src.text(key,name)!=PhobosRules::Result::Applied || !_stricmp(name,"none") ||
        !_stricmp(name,"<none>")) return {};
    return name;
}
struct Filter {
    bool enabled=false;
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
    Art(Art&&) noexcept=default;
    Art& operator=(Art&&) noexcept=default;
};
std::map<std::string,Art,CaseLess> shieldArt,warheadArt,attachTypes,removeTypes;
void loadArt(const PhobosRules::Rules& src,const char* key,decltype(shieldArt)& index) {
    using namespace YRpp::Ini;
    if (auto it=index.find(src.section);it!=index.end()) index.erase(it);
    Art selected;
    auto parse=[&](std::string_view text) {
        Art staged;
        while (!text.empty()) {
            const auto end=text.find_first_of(", \t");
            const auto token=Trim(text.substr(0,end));
            if (token.size()>=128) return false;
            if (!token.empty()) {
                if (staged.names.size()==256) return false;
                staged.names.emplace_back(token);
                const auto* name=staged.names.back().c_str();
                if (!_stricmp(name,"none") || !_stricmp(name,"<none>")) {
                    if (staged.names.size()!=1 || end!=text.npos) return false;
                    staged.names.clear();
                }
            }
            if (end==text.npos) break;
            text=Trim(text.substr(end+1));
        }
        selected=std::move(staged);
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
        auto accept=[&](const char* text,int length,int capacity) {
            if (length>0 && length<capacity-1 && !text[length] && !std::memchr(text,0,length))
                parse(Trim({text,size_t(length)}));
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
    if (selected.names.empty()) return;
    selected.view.reserve(selected.names.size());
    for (const auto& name:selected.names) selected.view.push_back(name.c_str());
    index.emplace(src.section,std::move(selected));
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
    Filter pierce,shatter;
    std::string weapon;
    bool psychedelic=false;
};
std::map<std::string,int32_t,CaseLess> byName;
std::vector<Impact> policies;

// Bind only. Visit each configured token once to build a lookup index.
// Special lists override the common filter even when explicitly cleared.
bool loadList(const PhobosRules::Rules& src,const char* key,Filter& dst,const char* fallback=nullptr) {
    using namespace YRpp::Ini;
    auto result=Read<4096>(src.ini,src.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view text) {
        Names parsed;
        while (!text.empty()) {
            const auto end=text.find_first_of(", \t");
            const auto token=Trim(text.substr(0,end));
            if (token.size()>=128) return false;
            if (!token.empty()) {
                std::string name(token);
                if (_stricmp(name.c_str(),"none") && _stricmp(name.c_str(),"<none>"))
                    parsed.emplace(std::move(name));
            }
            if (end==text.npos) break;
            text=Trim(text.substr(end+1));
        }
        dst.types.swap(parsed);
        return true;
    });
    if (result==Result::Missing && fallback) return loadList(src,fallback,dst);
    return result!=Result::Invalid;
}

int32_t __cdecl warhead(const YR_SidebarConfigV2* cfg,const char* id,int32_t* cookie) noexcept try {
    if (!cfg || !cfg->read || !id || !*id || !cookie || registered.empty()) return 0;
    const PhobosRules::Rules src{*cfg,id};
    loadArt(src,"Shield.BreakAnim",warheadArt);
    Impact rule;
    rule.psychedelic=src.flag("Psychedelic",0)!=0;
    rule.pierce.enabled=rule.psychedelic || src.flag("Shield.Penetrate",0);
    rule.shatter.enabled=src.flag("Shield.Break",0)!=0;
    rule.weapon=breakWeapon(src,"Shield.BreakWeapon");
    if (auto i=byName.find(id);i!=byName.end()) policies[i->second]={};
    if (!rule.pierce.enabled && !rule.shatter.enabled && rule.weapon.empty()) return 0;
    if ((rule.pierce.enabled && !loadList(src,"Shield.Penetrate.Types",rule.pierce,"Shield.AffectTypes")) ||
        (rule.shatter.enabled && !loadList(src,"Shield.Break.Types",rule.shatter,"Shield.AffectTypes"))) return 0;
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

int32_t __cdecl impact(int32_t cookie,const char* shield) noexcept {
    if (uint32_t(cookie)>=policies.size() || !shield || !*shield) return -1;
    const auto& rule=policies[cookie];
    // Detonate.cpp applies active shield break independently of penetration.
    // BREAK also passes the original hull damage in the combined host stage.
    if (rule.shatter.matches(shield)) return PH_SHIELD_BREAK;
    if (rule.pierce.matches(shield) && (!rule.psychedelic || !immune.contains(shield)))
        return PH_SHIELD_PIERCE;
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
    if (stage==PH_SHIELD_DETONATE && (!rule || !rule->shatter.matches(shield))) return 0;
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
bool failed{};
int32_t __cdecl begin(const YR_SidebarConfigV2* cfg,YR_ListEntriesV1 values) noexcept {
    registered.clear();immune.clear();byName.clear();policies.clear();inheritance.clear();defaultWeapons.clear();
    shieldArt.clear();warheadArt.clear();attachTypes.clear();removeTypes.clear();
    failed=false;
    if (!cfg || !cfg->read || !values) return 0;
    auto visit=[](void* ctx,const char* name) noexcept {
        if (!name || !*name || !_stricmp(name,"none") || strlen(name)>=128) return;
        try {
            if (!registered.emplace(name).second) return;
            const PhobosRules::Rules src{*static_cast<const YR_SidebarConfigV2*>(ctx),name};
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
        } catch (...) { failed=true; }
    };
    // Registration values are visited once per scenario. Runtime lookups
    // use the host's compiled profiles and never enumerate this list.
    auto view=*cfg;
    values(cfg->context,YR_INI_RULES,"ShieldTypes",visit,&view);
    values(cfg->context,YR_INI_MAP,"ShieldTypes",visit,&view);
    if (failed) registered.clear();
    return !registered.empty();
}
int32_t __cdecl named(const YR_SidebarConfigV2* cfg,const char* type,YR_ShieldRuleV1* out) noexcept {
    if (!cfg || !cfg->read || !type || !*type || !out) return 0;
    auto& r=*out;
    r={};
    using PhobosRules::Rules;
    if (strlen(type)>=sizeof r.name || !registered.contains(type)) return 0;
    strcpy_s(r.name,type);
    const Rules profile{*cfg,r.name};
    r.maximum=profile.number("Strength",0,0,INT32_MAX);
    if (!r.maximum) return 0;
    auto fraction=[&](const char* key,double fallback) {
        return int(std::round(1000.*std::clamp(profile.real(key,fallback,-DBL_MAX,DBL_MAX),0.,1.)));
    };
    r.initial=std::clamp(profile.number("InitialStrength",r.maximum,INT32_MIN,INT32_MAX),0,r.maximum);
    PhobosShield::ReadRecovery(profile,r);
    r.absorb=fraction("AbsorbPercent",1);
    r.pass=fraction("PassPercent",0);
    r.discard=profile.flag("AbsorbOverDamage",0);
    r.offset=std::clamp(profile.number("BracketDelta",0,INT32_MIN,INT32_MAX),-128,128);
    return 1;
}
int32_t __cdecl bindSigned(const YR_SidebarConfigV2* cfg,const char* type,YR_ShieldRuleV1* out) noexcept {
    if (!cfg || !cfg->read || !type || !*type || !out) return 0;
    char name[128]{};
    if (PhobosRules::Rules{*cfg,type}.text("ShieldType",name)!=PhobosRules::Result::Applied) return 0;
    return named(cfg,name,out);
}
int32_t __cdecl idle(const YR_SidebarConfigV2* cfg,const char* name,PH_ShieldIdleV1* out) noexcept {
    if (!cfg || !cfg->read || !name || !out || !registered.contains(name)) return 0;
    *out={};
    const PhobosRules::Rules src{*cfg,name};
    src.text("IdleAnim",out->animation);
    char action[32]{};
    src.text("IdleAnim.TemporalAction",action);
    out->temporal_action=!*action || !_stricmp(action,"hides") ? 1 :
        !_stricmp(action,"temporal") ? 2 : !_stricmp(action,"paused") ? 3 :
        !_stricmp(action,"pausedtemporal") ? 4 : 0;
    return 1;
}
int32_t __cdecl edit(const YR_SidebarConfigV2* cfg,const char* name,PH_ShieldEditV1* out) noexcept try {
    if (!cfg || !cfg->read || !name || !out) return 0;
    *out={};
    const PhobosRules::Rules src{*cfg,name};
    loadArt(src,"Shield.AttachTypes",attachTypes);
    loadArt(src,"Shield.RemoveTypes",removeTypes);
    if (auto i=attachTypes.find(name);i!=attachTypes.end()) {
        out->attach=i->second.view.data(); out->attach_count=uint32_t(i->second.view.size());
    }
    if (auto i=removeTypes.find(name);i!=removeTypes.end()) {
        out->remove=i->second.view.data(); out->remove_count=uint32_t(i->second.view.size());
    }
    out->remove_all=src.flag("Shield.RemoveAll",0);
    out->replace_only=src.flag("Shield.ReplaceOnly",0);
    out->replace_nonrespawning=src.flag("Shield.ReplaceNonRespawning",0);
    out->inherit_state=src.flag("Shield.InheritStateOnReplace",0);
    out->minimum_delay=src.number("Shield.MinimumReplaceDelay",0,0,INT32_MAX);
    return out->attach_count || out->remove_count || out->remove_all;
} catch (...) {return 0;}
// Older callers reject an entire shield profile if its heal is negative.
int32_t __cdecl bind(const YR_SidebarConfigV2* cfg,const char* type,YR_ShieldRuleV1* out) noexcept {
    if (!bindSigned(cfg,type,out)) return 0;
    out->heal=(std::max)(0,out->heal);
    return 1;
}
}
extern "C" const YR_ShieldPolicyV1* PhobosShieldAPI() {
    static const PH_ShieldRuntimeV1 api{
        {{{{{{{sizeof(api),begin,bind},PhobosRules::bind_defense},warhead,impact},inherit},fracture},breakArt},
            bindSigned},edit,named,idle};
    return &api.base.base.base.base.base.base.base;
}
