// SPDX-License-Identifier: GPL-3.0-or-later
#include "attach_effect.h"
#include "interceptor_policy.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <map>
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
    std::string text(const char* key,int layer=-1) const {
        if (layer<0) layer=has(cfg.context,YR_INI_MAP,id,key)?YR_INI_MAP:YR_INI_RULES;
        char buf[4096]{};
        cfg.read(cfg.context,uint32_t(layer),id,key,buf,sizeof(buf));
        buf[sizeof(buf)-1]=0;
        auto value=std::string(buf);
        value.erase(0,value.find_first_not_of(" \t\r\n"));
        value.erase(value.find_last_not_of(" \t\r\n")+1);
        return value;
    }
    bool flag(const char* key,bool fallback=false) const {
        auto s=text(key);
        return s.empty()?fallback:std::strchr("1YyTt",s.front())!=nullptr;
    }
    static int parse(const std::string& s,int fallback) {
        char* e{};
        auto n=std::strtol(s.c_str(),&e,10);
        return e!=s.c_str() && !*e ? int(n) : fallback;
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
    YR_AttachBindingV1 output{};
    Items add,remove,passenger,required,blocked;
};
struct GroupedRule {
    YR_AttachTransferRuleV1 output{};
    std::vector<std::string> allow,deny;
    std::vector<const char*> accepted,rejected;
    std::vector<const char*> names;
};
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
std::map<std::string,Row,Less> rows[3];
void __cdecl reset() noexcept {
    for (auto& table:rows) table.clear();
    groups.clear();
    definitions.clear();
}
uint32_t __cdecl enabled() noexcept { return uint32_t(definitions.size()); }
const YR_AttachRuleV1* __cdecl rule(const char* id) noexcept {
    if (!id || definitions.empty()) return nullptr;
    const auto it=definitions.find(id);
    return it==definitions.end() ? nullptr : &it->second.output.prefix.base;
}
const YR_AttachBindingV1* __cdecl binding(const char* id,uint32_t kind) noexcept {
    if (!id || kind>YR_AE_WEAPON || rows[kind].empty()) return nullptr;
    auto& table=rows[kind];
    const auto it=table.find(id);
    return it==table.end() ? nullptr : &it->second.output;
}
void register_type(const Read& ini) {
    if (!*ini.id || std::strlen(ini.id)>=64) return;
    auto [it,inserted]=definitions.try_emplace(ini.id);
    if (!inserted) return;
    auto& data=it->second;
    auto& r=data.output.prefix.base;
    r.struct_size=sizeof(data.output);
    r.name=it->first.c_str();
    data.output.transfer=ini.text("AllowTransfer").empty() ? -1 : int(ini.flag("AllowTransfer"));
    data.allow=ini.list("AffectTypes");
    data.deny=ini.list("IgnoreTypes");
    for (const auto& id:data.allow) data.accepted.push_back(id.c_str());
    for (const auto& id:data.deny) data.rejected.push_back(id.c_str());
    data.output.allow_count=uint32_t(data.accepted.size());
    data.output.deny_count=uint32_t(data.rejected.size());
    data.output.allow=data.accepted.data();
    data.output.deny=data.rejected.data();
    r.duration=ini.integer("Duration");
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
    for (const auto& group:ini.list("Groups")) {
        auto pos=groups.try_emplace(group).first;
        pos->second.push_back({r.name,0,0,-1,-1});
        data.names.push_back(pos->first.c_str());
    }
    data.output.prefix.groups=data.names.data();
    data.output.prefix.group_count=uint32_t(data.names.size());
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
        const Read catalog{*cfg,has,"AttachEffectTypes"};
        // One registry walk per layer. Copy keys first, because read() may
        // reposition the host's section cursor. Never retain the INI view.
        for (auto layer:{YR_INI_RULES,YR_INI_MAP}) {
            Keys list;
            keys(cfg->context,layer,catalog.id,Keys::add,&list);
            if (list.failed) { reset(); return; }
            for (const auto& key:list.names) {
                auto id=catalog.text(key.c_str(),layer);
                register_type({*cfg,has,id.c_str()});
            }
        }
    } catch (...) { reset(); }
}
void __cdecl bind(const YR_SidebarConfigV2* cfg,YR_AttachHasV1 has,const char* id,uint32_t kind) noexcept {
    if (!id || !*id || kind>YR_AE_WEAPON || definitions.empty() || !cfg || !cfg->read || !has) return;
    try {
        const Read ini{*cfg,has,id};
        auto& table=rows[kind];
        if (auto it=table.find(id);it!=table.end()) table.erase(it);
        Row row;
        auto& b=row.output;
        b.struct_size=sizeof(b);
        const auto select=[&](Items& out,const char* key,const char* grouping=nullptr) {
            for (const auto& name:ini.list(key))
                if (auto* r=rule(name.c_str())) out.push_back({r->name,0,0,-1,-1});
            if (grouping) for (const auto& group:ini.list(grouping)) {
                const auto found=groups.find(group);
                if (found!=groups.end()) out.insert(out.end(),found->second.begin(),found->second.end());
            }
        };
        if (kind==YR_AE_WEAPON) {
            select(row.required,"AttachEffect.RequiredTypes","AttachEffect.RequiredGroups");
            select(row.blocked,"AttachEffect.DisallowedTypes","AttachEffect.DisallowedGroups");
            b.self=ini.flag("AttachEffect.CheckOnFirer");
        } else {
            if (kind==YR_AE_UNIT) select(row.passenger,"Passenger.AttachEffect.AttachTypes");
            else select(row.remove,"AttachEffect.RemoveTypes","AttachEffect.RemoveGroups");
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
                        kind==YR_AE_UNIT ? at(delays,0) : -1,kind==YR_AE_UNIT ? at(recreate,-1) : -1});
                }
                b.refresh_all=ini.flag("AttachEffect.CumulativeRefreshAll");
                b.refresh_on_attach=ini.flag("AttachEffect.CumulativeRefreshAll.OnAttach");
                b.same_source=ini.flag("AttachEffect.CumulativeRefreshSameSourceOnly",true);
            }
        }
        if (row.add.empty() && row.remove.empty() && row.passenger.empty() && row.required.empty() && row.blocked.empty()) return;
        const auto view=[](const Items& v){return YR_AttachListV1{v.data(),uint32_t(v.size())};};
        b.add=view(row.add); b.remove=view(row.remove); b.passenger=view(row.passenger);
        b.required=view(row.required); b.blocked=view(row.blocked);
        table.emplace(id,std::move(row));
    } catch (...) {}
}
}
extern "C" const YR_AttachEffectV1* PhobosAttachAPI() {
    static const YR_AttachEffectV1 api{sizeof(api),reset,begin,bind,rule,binding,enabled};
    return &api;
}
extern "C" const YR_InterceptorV1* PhobosInterceptorAPI() {
    static const YR_InterceptorV1 api{sizeof(api),clear_interceptors,configure_interceptor,interceptor};
    return &api;
}
