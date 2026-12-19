// SPDX-License-Identifier: GPL-3.0-or-later
#include "power_enhancer.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <climits>
#include <map>
#include <set>
#include <type_traits>
#include <string>
#include <string_view>

namespace {
struct Rule { int radius{}, amount{}, limit{}; double factor{1.}; };
std::map<int,std::map<int,Rule>> plants;
std::map<int,std::set<int>> targets;
void __cdecl reset() noexcept {plants.clear(); targets.clear();}
int32_t __cdecl source(int32_t id) noexcept {return targets.contains(id);}
void removeSource(int id) noexcept {
    if (const auto it=targets.find(id); it!=targets.end()) {
        for (int target:it->second) {
            auto bucket=plants.find(target);
            if (bucket==plants.end()) continue;
            bucket->second.erase(id);
            if (bucket->second.empty()) plants.erase(bucket);
        }
        targets.erase(it);
    }
}
void __cdecl configure(const YR_SidebarConfigV2* cfg,YR_FindPlantV1 find,int32_t id,const char* name) noexcept {
    removeSource(id);
    if (!cfg || !cfg->read || !find || id<0 || !name) return;
    try {
        char buffer[4096]{};
        auto read=[&](const char* key) {
            if (!cfg->read(cfg->context,YR_INI_MAP,name,key,buffer,sizeof(buffer)) &&
                !cfg->read(cfg->context,YR_INI_RULES,name,key,buffer,sizeof(buffer))) return std::string{};
            buffer[sizeof(buffer)-1]=0;
            std::string_view s(buffer);
            const auto a=s.find_first_not_of(" \t\r\n");
            return a==s.npos ? std::string{} : std::string(s.substr(a,s.find_last_not_of(" \t\r\n")-a+1));
        };
        auto list=read("PowerPlantEnhancer.AffectTypes");
        if (list.empty()) list=read("PowerPlantEnhancer.PowerPlants");
        if (list.empty()) return;
        auto number=[&]<typename T>(const char* key,T fallback) {
            const auto text=read(key);
            if (text.empty()) return fallback;
            auto last=text.data()+text.size();
            bool percent=text.back()=='%' && std::is_floating_point_v<T>;
            if (percent) --last;
            T value{};
            auto r=std::from_chars(text.data()+(text.front()=='+'),last,value);
            if (r.ec!=std::errc{} || r.ptr!=last || !std::isfinite(value)) return fallback;
            if (percent) value/=100;
            return value;
        };
        Rule rule;
        rule.radius=int(std::clamp(number("PowerPlantEnhancer.Range",0.)*256.,0.,double(INT_MAX)));
        rule.limit=number("PowerPlantEnhancer.MaxCount",-1);
        rule.amount=number("PowerPlantEnhancer.Amount",0);
        rule.factor=number("PowerPlantEnhancer.Factor",1.);
        if (!rule.amount && rule.factor==1.) return;
        // Index once when the source is configured. Reconfiguring only
        // visits the old and new target lists for this one source type.
        constexpr char sep[]=", \t\r\n";
        for (auto p=list.find_first_not_of(sep);p!=list.npos;) {
            const auto end=list.find_first_of(sep,p);
            int target=find(list.substr(p,end-p).c_str());
            if (target>=0 && targets[id].insert(target).second) plants[target].emplace(id,rule);
            if (end==list.npos) break;
            p=list.find_first_not_of(sep,end);
        }
    } catch (...) { removeSource(id); }
}
int32_t __cdecl adjust(int32_t plant,void* context,YR_CountEnhancersV1 count,double* factor,int64_t* bonus) noexcept {
    if (!factor || !bonus || !count) return 0;
    const auto it=plants.find(plant);
    if (it==plants.end()) return 0;
    double scale=1.;
    int64_t extra=0;
    bool changed=false;
    // Each source type has its own radius and cap. Ask the host once per
    // matching type, in stable ID order, and batch repeated multipliers.
    for (const auto& [id,rule]:it->second) {
        int n=count(context,id,rule.radius);
        if (n<=0) continue;
        if (rule.limit>0) n=std::min(n,rule.limit);
        changed=true;
        const auto delta=int64_t(rule.amount)*n;
        if (delta>0 && extra>INT64_MAX-delta) extra=INT64_MAX;
        else if (delta<0 && extra<INT64_MIN-delta) extra=INT64_MIN;
        else extra+=delta;
        if (scale!=0.) {
            const auto f=std::pow(rule.factor,double(n));
            scale=f==0. ? 0. : std::clamp(scale*f,-1.e100,1.e100);
        }
    }
    if (!changed) return 0;
    *factor=scale;
    *bonus=extra;
    return 1;
}
}
extern "C" const YR_PowerEnhancerV1* PhobosEnhancerAPI() {
    static const YR_PowerEnhancerV1 api{sizeof(api),reset,configure,source,adjust};
    return &api;
}
