// SPDX-License-Identifier: GPL-3.0-or-later
#include "directional_armor.h"
#include <algorithm>
#include <charconv>
#include <climits>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <string_view>

namespace {
constexpr int sector(int facing, int incoming, int front, int rear) noexcept {
    if (facing < 0 || facing > 65535 || incoming < 0 || incoming > 65535 ||
        front < 0 || front > 16384 || rear < 0 || rear > 16384)
        return -1;

    int d = incoming - facing;
    if (d < 0) d += 65536;
    if (d > 32768) d -= 65536;
    if (d < 0) d = -d;

    if (d <= front) return 1;
    if (d > 32768 - rear) return 2;
    return 0;
}

static_assert(sector(10, 110, 100, 0) == 1);
static_assert(sector(10, 65446, 100, 0) == 1);
static_assert(sector(10, 111, 100, 0) == 0);
static_assert(sector(10, 65445, 100, 0) == 0);
static_assert(sector(0, 32668, 0, 100) == 0);
static_assert(sector(0, 32669, 0, 100) == 2);
static_assert(sector(1000, 33868, 0, 100) == 0);
static_assert(sector(-1, 0, 0, 0) == -1 && sector(65536, 0, 0, 0) == -1 &&
              sector(0, 65536, 0, 0) == -1 && sector(0, 0, -1, 0) == -1 &&
              sector(0, 0, 0, 16385) == -1);

int scale(int v, double mult) noexcept {
    if (!std::isfinite(mult) || v == 0) return v;

    const long double p = static_cast<long double>(v) *
                          static_cast<long double>(mult);
    const long double lo = static_cast<long double>(INT_MIN);
    const long double hi = static_cast<long double>(INT_MAX);

    if (std::isinf(p)) return p > 0 ? INT_MAX : INT_MIN;
    if (p >= hi + 1.0L) return INT_MAX;
    if (p <= lo - 1.0L) return INT_MIN;

    const int r = static_cast<int>(std::trunc(p));
    if (r == 0) return v > 0 ? 1 : -1;
    return r;
}

struct Less {
    using is_transparent=void;
    bool operator()(const std::string& a,const std::string& b) const noexcept { return _stricmp(a.c_str(),b.c_str())<0; }
    bool operator()(const std::string& a,const char* b) const noexcept { return _stricmp(a.c_str(),b)<0; }
    bool operator()(const char* a,const std::string& b) const noexcept { return _stricmp(a,b.c_str())<0; }
};
struct Profile {
    bool enabled{};
    double front{1.}, side{1.}, rear{1.};
    int forward{8192}, backward{8192};
    bool operator==(const Profile&) const = default;
};
Profile defaults;
std::map<std::string,Profile,Less> vehicles;
std::map<std::string,double,Less> directionalHeads;
struct Reader {
    const YR_SidebarConfigV2& cfg;
    const char* section;
    char buffer[96]{};
    std::string_view read(const char* key) noexcept {
        if (!cfg.read(cfg.context,YR_INI_MAP,section,key,buffer,sizeof(buffer)) &&
            !cfg.read(cfg.context,YR_INI_RULES,section,key,buffer,sizeof(buffer))) return {};
        buffer[sizeof(buffer)-1]=0;
        const std::string_view s(buffer);
        const auto start=s.find_first_not_of(" \t\n\r");
        return start==s.npos ? std::string_view{} : s.substr(start,s.find_last_not_of(" \t\n\r")-start+1);
    }
    bool flag(const char* key,bool fallback=false) noexcept {
        const auto s=read(key);
        if (s=="1" || (s.size()==3 && !_strnicmp(s.data(),"yes",3)) ||
            (s.size()==4 && !_strnicmp(s.data(),"true",4))) return true;
        if (s=="0" || (s.size()==2 && !_strnicmp(s.data(),"no",2)) ||
            (s.size()==5 && !_strnicmp(s.data(),"false",5))) return false;
        return fallback;
    }
    double number(const char* key,double fallback) noexcept {
        auto s=read(key);
        if (!s.empty() && s.front()=='+') s.remove_prefix(1);
        const bool percentage=!s.empty() && s.back()=='%';
        if (percentage) s.remove_suffix(1);
        if (s.empty()) return fallback;
        double value{};
        auto end=s.data()+s.size();
        auto parse=std::from_chars(s.data(),end,value);
        if (parse.ec!=std::errc{} || parse.ptr!=end || !std::isfinite(value)) return fallback;
        return percentage ? value/100. : value;
    }
    Profile profile(Profile p) noexcept {
        p.enabled=flag("DirectionalArmor",p.enabled);
        if (_stricmp(section,"CombatDamage") && !p.enabled) return p;
        p.front=number("DirectionalArmor.FrontMultiplier",p.front);
        p.side=number("DirectionalArmor.SideMultiplier",p.side);
        p.rear=number("DirectionalArmor.BackMultiplier",p.rear);
        p.forward=int(16384.*std::clamp(number("DirectionalArmor.FrontField",p.forward/16384.),0.,1.));
        p.backward=int(16384.*std::clamp(number("DirectionalArmor.BackField",p.backward/16384.),0.,1.));
        return p;
    }
};
void __cdecl begin(const YR_SidebarConfigV2* cfg) noexcept {
    vehicles.clear();
    directionalHeads.clear();
    defaults={};
    if (cfg && cfg->read) defaults=Reader{*cfg,"CombatDamage"}.profile({});
}
void __cdecl vehicle(const YR_SidebarConfigV2* cfg,const char* id) noexcept {
    if (!id || !*id) return;
    if (auto it=vehicles.find(id);it!=vehicles.end()) vehicles.erase(it);
    if (!cfg || !cfg->read) return;
    const auto p=Reader{*cfg,id}.profile(defaults);
    if (p!=defaults) try { vehicles.emplace(id,p); } catch (...) {}
}
void __cdecl warhead(const YR_SidebarConfigV2* cfg,const char* id) noexcept {
    if (!id || !*id) return;
    if (auto it=directionalHeads.find(id);it!=directionalHeads.end()) directionalHeads.erase(it);
    if (!cfg || !cfg->read) return;
    Reader r{*cfg,id};
    if (r.flag("Directional")) try { directionalHeads.emplace(id,r.number("Directional.Multiplier",1.)); } catch (...) {}
}
int32_t __cdecl directional(const char* name) noexcept {
    return name && directionalHeads.contains(name);
}
int32_t __cdecl damage(const char* type,const char* head,int32_t facing,int32_t incoming,int32_t value) noexcept {
    if (!type || !head || !value) return value;
    const auto wh=directionalHeads.find(head);
    if (wh==directionalHeads.end()) return value;
    const auto it=vehicles.find(type);
    const auto& p=it==vehicles.end() ? defaults : it->second;
    if (!p.enabled) return value;
    const int where=sector(facing,incoming,p.forward,p.backward);
    if (where<0) return value;
    return scale(value,wh->second*(where==1 ? p.front : where==2 ? p.rear : p.side));
}
}
extern "C" const YR_DirectionalArmorV1* PhobosArmorAPI() {
    static const YR_DirectionalArmorV1 api{sizeof(api),begin,vehicle,warhead,directional,damage};
    return &api;
}
