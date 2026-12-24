// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "radiation.h"
#include "type_values.h"

namespace PhobosSimulation {
namespace FieldRules {
using PhobosRules::Rules;
using YRpp::Ini::Result;
inline std::string key(std::string_view name) {
    std::string id(name);
    for (auto& c:id) if (c>='a' && c<='z') c-=32;
    return id;
}
inline void bindType(Radiation& a,const Rules& c,bool globalDelay) {
    const auto name=key(c.section);
    if (a.byName.contains(name)) return;
    const bool base=a.types.empty();
    auto p=base ? Radiation::Profile{} : a.types.front();
    p.duration=c.number("RadDurationMultiple",p.duration,1,INT_MAX);
    if (base || !globalDelay) {
        p.delay=c.number("RadApplicationDelay",p.delay,1,INT_MAX);
        p.building=c.number("RadApplicationDelay.Building",p.building,0,INT_MAX);
    }
    p.cap=c.number("RadBuildingDamageMaxCount",p.cap,INT_MIN,INT_MAX);
    p.maximum=c.number("RadLevelMax",p.maximum,1,INT_MAX);
    p.decay=(std::max)(1,c.number("RadLevelDelay",p.decay,INT_MIN,INT_MAX));
    p.fade=(std::max)(1,c.number("RadLightDelay",p.fade,INT_MIN,INT_MAX));
    p.factor=c.real("RadLevelFactor",p.factor,0.,INT_MAX);
    p.light=c.real("RadLightFactor",p.light,0.,1.e6);
    p.tint=c.real("RadTintFactor",p.tint,0.,1.e6);
    p.detonate=c.flag("RadSiteWarhead.Detonate",p.detonate)!=0;
    p.full=c.flag("RadSiteWarhead.Detonate.Full",p.full)!=0;
    p.owner=c.flag("RadHasOwner",p.owner)!=0;
    p.invoker=c.flag("RadHasInvoker",p.invoker)!=0;
    YRpp::Ini::Read<96>(c.ini,c.section,"RadColor",YR_INI_RULES,YR_INI_MAP,[&](auto v) {
        return PhobosRules::Text::ParseRGB(v,p.color);
    });
    char warhead[128]{};
    const auto read=c.text("RadSiteWarhead",warhead);
    if (read==Result::Applied) p.warhead=warhead;
    if (read==Result::Invalid) p.warhead.clear();
    a.byName.emplace(name,int(a.types.size()));a.types.push_back(std::move(p));
}
inline void bindWeapon(Radiation& a,const Rules& c,int index) {
    if (a.types.empty() || c.number("RadLevel",0,1,INT_MAX)<=0) return;
    char name[128]{};
    const auto read=c.text("RadType",name);
    if (read==Result::Invalid) return;
    const auto found=a.byName.find(read==Result::Applied ? key(name) : "RADIATION");
    if (found==a.byName.end()) return;
    const int type=found->second;
    if ((!type && !a.types[type].enhanced()) || !a.types[type].valid()) return;
    char head[128]{};
    // Mix RadSite/Hooks.cpp:82 compares a configured float with the
    // integer spread of an *existing* site. Only FIELD_EMIT supplies
    // actual site radii. Never invent a zero for an unknown selection.
    int deploySpread=-1;
    if (c.text("Warhead",head)==Result::Applied) {
        const float spread=float(Rules{c.ini,head}.real("CellSpread",-1,0.,Radiation::radiusLimit+1.));
        if (spread>=0 && spread<Radiation::radiusLimit+1) deploySpread=int(spread);
    }
    a.weapons.insert_or_assign(index,Radiation::Weapon{type,deploySpread});
}
inline int answer(Radiation& a,const YR_BOperationsV1& ops,const YR_BEventV1& e,YR_BReplyV1& out) {
    if (e.struct_size<sizeof(e) || out.struct_size<sizeof(out) || e.tick<0 ||
        unsigned(e.position.x)>=32768*256 || unsigned(e.position.y)>=32768*256) return YR_B_PASS;
    const auto& f=e.data.field;
    if (!f.generation || (a.book.generation && a.book.generation!=f.generation)) return YR_B_PASS;
    if (e.stage==YR_B_FIELD_LIGHT)
        return a.lightAt(e.position.x/256,e.position.y/256,out) ? YR_B_SET : YR_B_PASS;
    if ((e.stage!=YR_B_FIELD_EMIT && e.stage!=YR_B_FIELD_LEVEL) || a.weapons.empty() ||
        e.type_index<0 || !Radiation::available(&ops,a.refs)) return YR_B_PASS;
    const int id=ops.asset(f.generation,YR_TYPE_WEAPON,nullptr,e.type_index);
    const auto it=a.weapons.find(id);
    if (it==a.weapons.end()) return YR_B_PASS;
    const auto& w=it->second;
    if (e.stage==YR_B_FIELD_LEVEL) {
        if (w.deploySpread<0) return YR_B_PASS;
        const int level=a.levelAt(e.position.x/256,e.position.y/256,w.type,w.deploySpread,e.tick);
        if (level<0) return YR_B_PASS;
        out.value=level;return YR_B_SET;
    }
    if (!f.defaults || f.defaults->struct_size<sizeof(*f.defaults)) return YR_B_PASS;
    const auto& p=a.types[w.type];
    const int wh=ops.asset(f.generation,YR_TYPE_WARHEAD,p.warhead.c_str(),-1);
    const int bullet=p.detonate && p.full ? ops.asset(f.generation,YR_TYPE_BULLET,"<none>",-1) : -1;
    if (!a.emitSite(e,w.type,wh,bullet)) return YR_B_PASS;
    out.value=1;return YR_B_STOP;
}
}
}
