// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "yrpp_b_api.h"
#include "bolt_trails_api.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace PhobosTrails {
using namespace PhobosRules;
using Point=YR_BPointV1;
struct Style {
    Point flh{};
    int length=128,width=4,life=64;
    int32_t rgb[3]{255,0,0};
    int plots{},depth{},hidden{},colors[3]{-1,-1,-1};
    bool alternate{};
    bool turret{},vertical{},cloak{},detect{},pod{},hideable=true;
};
inline bool parse(const Rules& art,Style& style,bool* animated=nullptr) {
    bool valid=true;
    auto flag=[&](const char* key,bool fallback) {
        int n=fallback;
        if (YRpp::Ini::Read<48>(art.ini,art.section,key,YR_INI_ART,YR_INI_ART,
            [&](std::string_view v){return Text::ParseBool(v,n);})==Result::Invalid) valid=false;
        return n!=0;
    };
    auto number=[&](const char* key,int& out) {
        if (YRpp::Ini::Read<48>(art.ini,art.section,key,YR_INI_ART,YR_INI_ART,
            [&](std::string_view v){return Text::ParseInt(v,out);})==Result::Invalid) valid=false;
    };
    char name[48]{};
    const auto draw=art.text("DrawType",name,YR_INI_ART,YR_INI_ART);
    if (draw==Result::Applied && !_stricmp(name,"EBolt")) {
        style.life=17;
        style.plots=8;
        number("SegmentLength",style.length);
        number("FadeDuration",style.life);
        number("Bolt.Arcs",style.plots);
        number("Bolt.ZAdjust",style.depth);
        style.life=std::clamp(style.life,1,31);
        style.plots=std::clamp(style.plots,0,32);
        style.depth=std::clamp(style.depth,-4096,4096);
        style.alternate=flag("IsAlternateColor",false);
        style.vertical=flag("IgnoreVertical",false);
        style.cloak=flag("CloakVisible",false);
        style.detect=flag("CloakVisible.DetectedOnly",false);
        style.pod=flag("DropPodOnly",false);
        style.hideable=flag("IsHideable",true);
        for (int i=0;i<3;++i) {
            char field[32]{};
            std::snprintf(field,sizeof(field),"Bolt.Disable%d",i+1);
            if (flag(field,false)) {style.hidden|=1<<i;continue;}
            std::snprintf(field,sizeof(field),"Bolt.Color%d",i+1);
            if (YRpp::Ini::Read<80>(art.ini,art.section,field,YR_INI_ART,YR_INI_ART,
                [&](std::string_view v) {
                    int32_t color[3]{};
                    if (!Text::ParseRGB(v,color)) return false;
                    style.colors[i]=(color[0]<<16)|(color[1]<<8)|color[2];
                    return true;
                })==Result::Invalid) valid=false;
        }
        return valid && style.length>=0 && style.plots && style.hidden!=7;
    }
    if (animated && draw==Result::Applied && !_stricmp(name,"Anim")) {
        *animated=true;
        number("SegmentLength",style.length);
        style.vertical=flag("IgnoreVertical",false);
        style.cloak=flag("CloakVisible",false);
        style.detect=flag("CloakVisible.DetectedOnly",false);
        style.pod=flag("DropPodOnly",false);
        style.hideable=flag("IsHideable",true);
        return valid && style.length>=0;
    }
    if (draw==Result::Invalid || (draw==Result::Applied && _stricmp(name,"Laser")) ||
        flag("IsHouseColor",false) || flag("IsIntense",false)) return false;
    number("SegmentLength",style.length);number("Thickness",style.width);number("FadeDuration",style.life);
    if (style.length<0 || style.width<1 || style.width>32 || style.life<1 || style.life>4096) return false;
    style.vertical=flag("IgnoreVertical",false);
    style.cloak=flag("CloakVisible",false);
    style.detect=flag("CloakVisible.DetectedOnly",false);
    style.pod=flag("DropPodOnly",false);
    style.hideable=flag("IsHideable",true);
    return valid && YRpp::Ini::Read<80>(art.ini,art.section,"Color",YR_INI_ART,YR_INI_ART,
        [&](std::string_view v){return Text::ParseRGB(v,style.rgb);})!=Result::Invalid;
}
struct Track {
    uint64_t generation{},registration{},key{};
    int tick=-1,ownerSlot{},ownerId{};
    struct Anchor {Point last{};bool valid{};};
    std::vector<Anchor> anchors;
};
struct Segment {Point a,b;int tick;Style style;};
struct Runtime {
    using List=std::vector<Style>;
    std::unordered_map<uint64_t,List> types;
    std::unordered_map<uint64_t,Track> active;
    std::deque<Segment> segments,bolts;
    static constexpr uint64_t bullet=1ULL<<63;
    bool hasShots{};
    void clear() {active.clear();segments.clear();bolts.clear();}
    template<class Accept=std::nullptr_t>
    void bind(const Rules& c,uint64_t key,Accept accept=nullptr,bool keepLasers=true) {
        types.erase(key);
        char image[128]{};
        const char* section=c.text("Image",image)==Result::Applied ? image : c.section;
        List list;
        // Art defines ordered mounts and indexed keys have no count.
        // Once per type, bounded at 32, stop at the first missing key.
        if (key&bullet) {
            YRpp::Ini::Read<2048>(c.ini,section,"LaserTrail.Types",YR_INI_ART,YR_INI_ART,
                [&](std::string_view names) {
                    for (int n=0;n<32;++n) {
                        const auto pos=names.find(',');
                        auto name=YRpp::Ini::Trim(names.substr(0,pos));
                        char id[128]{};
                        if (!Text::ParseName(name,id)) {list.clear();return false;}
                        Style s;
                        if (parse(Rules{c.ini,id},s) && keepLasers) list.push_back(s);
                        if (pos==names.npos) return true;
                        names.remove_prefix(pos+1);
                    }
                    list.clear();return false;
                });
        } else {
            const Rules art{c.ini,section};
            for (int i=0;i<32;++i) {
                char field[48]{},name[128]{};
                std::snprintf(field,sizeof(field),"LaserTrail%d.Type",i);
                if (art.text(field,name,YR_INI_ART,YR_INI_ART)!=Result::Applied) break;
                Style s;
                bool animated=false;
                if (!parse(Rules{c.ini,name},s,&animated)) continue;
                std::snprintf(field,sizeof(field),"LaserTrail%d.FLH",i);
                auto result=YRpp::Ini::Read<128>(c.ini,section,field,YR_INI_ART,YR_INI_ART,
                    [&](std::string_view v) {
                        auto x=v.find(','),y=v.rfind(',');
                        return x!=y && Text::ParseInt(v.substr(0,x),s.flh.x) &&
                            Text::ParseInt(v.substr(x+1,y-x-1),s.flh.y) && Text::ParseInt(v.substr(y+1),s.flh.z);
                    });
                if (result==Result::Invalid || s.flh.x< -32768 || s.flh.x>32767 ||
                    s.flh.y< -32768 || s.flh.y>32767 || s.flh.z< -32768 || s.flh.z>32767) continue;
                int turret=0;
                std::snprintf(field,sizeof(field),"LaserTrail%d.IsOnTurret",i);
                if (YRpp::Ini::Read<48>(c.ini,section,field,YR_INI_ART,YR_INI_ART,
                    [&](std::string_view v){return Text::ParseBool(v,turret);})==Result::Invalid) continue;
                s.turret=turret!=0;
                if (animated) {
                    if constexpr (!std::is_same_v<Accept,std::nullptr_t>) accept(Rules{c.ini,name},s);
                } else if (keepLasers) list.push_back(s);
            }
        }
        if (!list.empty()) {
            types.emplace(key,std::move(list));
            if (key&bullet) hasShots=true;
        }
    }
    void expire(int tick) {
        // FIFO reclamation on logic ticks only. Varying fade durations
        // can delay reuse, never exceed the provider's primitive budget.
        while (!segments.empty() && int64_t(tick)-segments.front().tick>=segments.front().style.life)
            segments.pop_front();
        while (!bolts.empty() && int64_t(tick)-bolts.front().tick>=bolts.front().style.life)
            bolts.pop_front();
    }
    void visitBolts(int tick,bool hide,void* user,YR_BoltSinkV1 sink) const noexcept {
        for (const auto& s:bolts) {
            const auto& p=s.style;
            const int64_t age=int64_t(tick)-s.tick;
            if (age<0 || age>=p.life || (hide && p.hideable)) continue;
            const YR_BoltTrailV1 data{sizeof(data),s.a.x,s.a.y,s.a.z,s.b.x,s.b.y,s.b.z,
                int(age),p.plots,p.depth,p.alternate,p.hidden,{p.colors[0],p.colors[1],p.colors[2]}};
            if (!sink(user,&data)) break;
        }
    }
    void observe(const YR_BEventV1& e,uint64_t key,bool hide) {
        const bool shot=(key&bullet)!=0;
        if (e.tick<0 || e.instance<=0) return;
        const auto id=(key&bullet)|uint32_t(e.instance);
        const auto it=types.find(key);
        if (it==types.end() || !e.owner.generation) {if (!active.empty()) active.erase(id);return;}
        const auto& mounts=it->second;
        auto& a=active[id];
        const auto registration=shot ? uint64_t(e.instance) : e.actor.registration;
        if (a.generation!=e.owner.generation || a.registration!=registration || a.key!=key ||
            a.ownerSlot!=e.owner.slot || a.ownerId!=e.owner.id ||
            e.tick<a.tick || int64_t(e.tick)-a.tick>1 || a.anchors.size()!=mounts.size()) {
            a={e.owner.generation,registration,key,-1,e.owner.slot,e.owner.id};
            a.anchors.resize(mounts.size());
        }
        if (a.tick==e.tick) return;
        a.tick=e.tick;
        // One sample per actual mount. No world roster or trail catalog
        // walk; distance uses the last emitted anchor, not last tick.
        for (size_t i=0;i<mounts.size();++i) {
            const auto& style=mounts[i];
            auto& anchor=a.anchors[i];
            Point current=e.position;
            if (hide && style.hideable) {anchor.valid=false;continue;}
            if (!shot) {
                const auto& m=e.data.motion;
                YR_BMotionSampleV1 sample{sizeof(sample)};
                if (!m.sample || !registration || (m.spawn_owner>0 && !m.airborne) ||
                    m.sample(style.flh,(style.turret ? 1u : 0u)|(style.pod ? 2u : 0u),&sample)!=1 ||
                    sample.struct_size<sizeof(sample) || sample.underground || (style.pod && !sample.drop_pod) ||
                    (!sample.observer && (sample.shrouded || sample.fog)) ||
                    (m.cloaked && (!style.cloak || (style.detect && !sample.observer && !sample.allied && !sample.sensed)))) {
                    anchor.valid=false;continue;
                }
                current=sample.point;
                // Mix UpdateLaserTrails rebases every uncloaking tick.
                if (m.uncloaking && !style.cloak) {anchor={current,true};continue;}
            }
            if (!anchor.valid) {
                anchor={shot ? e.data.path.source : current,true};
                if (!shot) continue;
            }
            const double x=double(current.x)-anchor.last.x,y=double(current.y)-anchor.last.y,z=double(current.z)-anchor.last.z;
            if (x*x+y*y+z*z<=double(style.length)*style.length) continue;
            if (!style.vertical || std::abs(x)>16. || std::abs(y)>16.) {
                auto& queue=style.plots ? bolts : segments;
                if (queue.size()==4096) queue.pop_front();
                queue.push_back({anchor.last,current,e.tick,style});
            }
            anchor.last=current;
        }
    }
    // Endpoints were already projected. Walk only intermediate cells in
    // boundary-crossing order. A corner crossing advances both axes.
    static bool visibleBetween(const YR_BRenderV1& r,Point a,Point b) {
        constexpr int cell=256;
        int x=a.x/cell,y=a.y/cell;
        const int tx=b.x/cell,ty=b.y/cell;
        if (x==tx && y==ty) return true;
        const int sx=b.x>a.x ? 1 : -1,sy=b.y>a.y ? 1 : -1;
        const int64_t dx=std::abs(int64_t(b.x)-a.x),dy=std::abs(int64_t(b.y)-a.y);
        int64_t u=(sx>0 ? cell-a.x%cell : a.x%cell)*dy;
        int64_t v=(sy>0 ? cell-a.y%cell : a.y%cell)*dx;
        // Bound work on pathological long trails. Never assume visibility.
        for (int i=0;i<128;++i) {
            const bool stepX=x!=tx && (y==ty || u<=v);
            const bool stepY=y!=ty && (x==tx || v<=u);
            if (stepX) {x+=sx;u+=cell*dy;}
            if (stepY) {y+=sy;v+=cell*dx;}
            if (x==tx && y==ty) return true;
            Point test{};
            if (r.project({x*cell+cell/2,y*cell+cell/2,a.z},&test)!=1 || test.z!=1) return false;
        }
        return false;
    }
    void render(const YR_BEventV1& e,bool hide) const {
        const auto& r=e.data.render;
        if (unsigned(e.kind)>1 || !r.project || !r.draw || r.width<=0 || r.height<=0 || e.tick<0) return;
        YR_BPrimitiveV1 lines[128]{};
        uint32_t n=0,budget=4096;
        // Only retained local segments; no sampling, timer changes or RNG
        // on repaint. Recheck local visibility each frame, including
        // retained segments whose endpoints are now in fog.
        for (const auto& s:segments) {
            int64_t age=int64_t(e.tick)-s.tick;
            const auto& p=s.style;
            if (age<0 || age>=p.life || (hide && p.hideable)) continue;
            Point a{},b{};
            if (r.project(s.a,&a)!=1 || r.project(s.b,&b)!=1 ||
                unsigned(a.x)>=unsigned(r.width) || unsigned(a.y)>=unsigned(r.height) ||
                unsigned(b.x)>=unsigned(r.width) || unsigned(b.y)>=unsigned(r.height)) continue;
            if (!e.kind && (a.z!=1 || b.z!=1 || !visibleBetween(r,s.a,s.b))) continue;
            auto fade=[&](int v){return unsigned(v*(p.life-age)/p.life);};
            const auto color=(fade(p.rgb[0])>>3)<<11 | (fade(p.rgb[1])>>2)<<5 | (fade(p.rgb[2])>>3);
            bool horizontal=std::abs(b.x-a.x)>=std::abs(b.y-a.y);
            for (int j=0;j<p.width && budget;++j) {
                const int offset=j-p.width/2;
                const int dx=horizontal ? 0 : offset,dy=horizontal ? offset : 0;
                if (a.x+int64_t(dx)<0 || b.x+int64_t(dx)<0 || a.y+int64_t(dy)<0 || b.y+int64_t(dy)<0 ||
                    int64_t(a.x)+dx>=r.width || int64_t(b.x)+dx>=r.width ||
                    int64_t(a.y)+dy>=r.height || int64_t(b.y)+dy>=r.height) continue;
                lines[n++]={YR_B_LINE,color,a.x+dx,a.y+dy,b.x+dx,b.y+dy};
                --budget;
                if (n==128) {r.draw(lines,n);n=0;}
            }
            if (!budget) break;
        }
        if (n) r.draw(lines,n);
    }
};
}
