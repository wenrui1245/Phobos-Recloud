// SPDX-License-Identifier: GPL-3.0-or-later
#include "directional_armor.h"
#include <algorithm>
#include "type_values.h"
#include <limits>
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

    // The published service takes the reverse bearing. Mix compares the
    // raw 16-bit flight direction, including its asymmetric rear interval.
    const int hitDirection = (incoming + 32768) & 65535;
    const int angle = hitDirection >= facing ? hitDirection - facing : facing - hitDirection;
    if (angle >= 32768 - front && angle <= 32768 + front) return 1;
    if ((angle < rear && angle >= 0) || (angle > 49152 + rear && angle <= 65536)) return 2;
    return 0;
}

static_assert(sector(10, 110, 100, 0) == 1);
static_assert(sector(10, 65446, 100, 0) == 1);
static_assert(sector(10, 111, 100, 0) == 0);
static_assert(sector(10, 65445, 100, 0) == 0);
// Mix 314a8b2 Hooks.ReceiveDamage.cpp:96-104. SDK inputs 16484/16485
// mean flight directions 49252/49253. Only the latter exceeds 49152 + 100.
static_assert(sector(0, 16484, 0, 100) == 0);
static_assert(sector(0, 16485, 0, 100) == 2);
static_assert(sector(0, 32668, 0, 100) == 2);
static_assert(sector(0, 32669, 0, 100) == 2);
static_assert(sector(1000, 33868, 0, 100) == 0);
static_assert(sector(0, 28672, 8192, 4096) == 2);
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
    // Mix stores vehicle and global armor as floats. The warhead promotes
    // the selected multiplier to double before the final damage truncation.
    float front{1.f}, side{1.f}, rear{1.f};
    int forward{8192}, backward{8192};
    bool operator==(const Profile&) const = default;
};
Profile defaults;
std::map<std::string,Profile,Less> vehicles;
std::map<std::string,double,Less> directionalHeads;
struct Reader {
    const YR_SidebarConfigV2& cfg;
    const char* section;
    // Parse the two providers independently. A truncated, missing or
    // malformed map key must not erase a valid rules-layer override.
    bool flag(const char* key,bool fallback=false) const noexcept {
        return PhobosRules::Rules{cfg,section}.flag(key,fallback)!=0;
    }
    template<class T> T number(const char* key,T fallback) const noexcept {
        constexpr auto limit=(std::numeric_limits<T>::max)();
        return static_cast<T>(PhobosRules::Rules{cfg,section}.real(key,fallback,-limit,limit));
    }
    Profile profile(Profile p) noexcept {
        p.enabled=flag("DirectionalArmor",p.enabled);
        if (_stricmp(section,"CombatDamage") && !p.enabled) return p;
        p.front=number("DirectionalArmor.FrontMultiplier",p.front);
        p.side=number("DirectionalArmor.SideMultiplier",p.side);
        p.rear=number("DirectionalArmor.BackMultiplier",p.rear);
        p.forward=int(16384.f*std::clamp(number("DirectionalArmor.FrontField",p.forward/16384.f),0.f,1.f));
        p.backward=int(16384.f*std::clamp(number("DirectionalArmor.BackField",p.backward/16384.f),0.f,1.f));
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
double __cdecl factor(const char* type,const char* head,int32_t facing,int32_t incoming) noexcept {
    if (!type || !head) return 1.;
    const auto wh=directionalHeads.find(head);
    if (wh==directionalHeads.end()) return 1.;
    const auto it=vehicles.find(type);
    const auto& p=it==vehicles.end() ? defaults : it->second;
    if (!p.enabled) return 1.;
    const int where=sector(facing,incoming,p.forward,p.backward);
    return where<0 ? 1. : wh->second*(where==1 ? p.front : where==2 ? p.rear : p.side);
}
int32_t __cdecl damage(const char* type,const char* head,int32_t facing,int32_t incoming,int32_t value) noexcept {
    return value ? scale(value,factor(type,head,facing,incoming)) : 0;
}
}
extern "C" const YR_DirectionalArmorV1* PhobosArmorAPI() {
    static const YR_DirectionalFactorV1 api{{sizeof(api),begin,vehicle,warhead,directional,damage},factor};
    return &api.base;
}
