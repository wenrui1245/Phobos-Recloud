// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "yrpp_b_api.h"
#include "bolt_trails_api.h"
#include <algorithm>
#include <cmath>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <memory>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

namespace PhobosTrails {
using namespace PhobosRules;
using Point=YR_BPointV1;
struct AnimationStyle { std::vector<std::string> start,step,stop; };
struct Style {
    Point flh{};
    int length=128,width=4,life=64;
    int32_t rgb[3]{255,0,0};
    int plots{},depth{},hidden{},colors[3]{-1,-1,-1};
    bool alternate{},house{},intense{},beam{};
    int beam_rgb=-1;
    double amplitude=40.;
    bool turret{},vertical{},cloak{},detect{},pod{},hideable=true;
    uint64_t lease{}; // AE-only identity; zero means an older host omitted it.
    std::shared_ptr<const AnimationStyle> animation;
};
inline bool parse(const Rules& art,Style& style,bool* animated=nullptr,bool attach=false) {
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
    if ((animated || attach) && draw==Result::Applied && !_stricmp(name,"Anim")) {
        if (animated) *animated=true;
        number("SegmentLength",style.length);
        style.vertical=flag("IgnoreVertical",false);
        style.cloak=flag("CloakVisible",false);
        style.detect=flag("CloakVisible.DetectedOnly",false);
        style.pod=flag("DropPodOnly",false);
        style.hideable=flag("IsHideable",true);
        if (attach) {
            auto choices=std::make_shared<AnimationStyle>();
            const auto names=[&](const char* key,std::vector<std::string>& out) {
                if (YRpp::Ini::Read<32770>(art.ini,art.section,key,YR_INI_ART,YR_INI_ART,[&](std::string_view list) {
                    for (;;) {
                        const auto split=list.find(',');
                        const auto token=YRpp::Ini::Trim(list.substr(0,split));
                        if (token.empty() || token.size()>127 || out.size()>=256) return false;
                        if (!(token.size()==4 && !_strnicmp(token.data(),"none",4)) &&
                            !(token.size()==6 && !_strnicmp(token.data(),"<none>",6))) out.emplace_back(token);
                        if (split==list.npos) return true;
                        list.remove_prefix(split+1);
                    }
                })==Result::Invalid) valid=false;
            };
            names("Anim.Start",choices->start);names("Anim.While",choices->step);names("Anim.Stop",choices->stop);
            if (choices->start.empty() && choices->step.empty() && choices->stop.empty()) return false;
            style.animation=std::move(choices);
        }
        return valid && style.length>=0;
    }
    if (draw==Result::Applied && !_stricmp(name,"RadBeam")) {
        style.beam=true;style.life=15;
        number("SegmentLength",style.length);number("FadeDuration",style.life);
        style.life=std::clamp(style.life,1,4096);
        style.vertical=flag("IgnoreVertical",false);style.cloak=flag("CloakVisible",false);
        style.detect=flag("CloakVisible.DetectedOnly",false);style.pod=flag("DropPodOnly",false);
        style.hideable=flag("IsHideable",true);
        if (YRpp::Ini::Read<80>(art.ini,art.section,"Beam.Color",YR_INI_ART,YR_INI_ART,[&](std::string_view value) {
            int32_t rgb[3]{};if (!Text::ParseRGB(value,rgb)) return false;
            style.beam_rgb=(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];return true;
        })==Result::Invalid) valid=false;
        if (YRpp::Ini::Read<80>(art.ini,art.section,"Beam.Amplitude",YR_INI_ART,YR_INI_ART,[&](std::string_view value) {
            double amplitude{};if (!Text::ParseReal(value,amplitude) || !std::isfinite(amplitude)) return false;
            style.amplitude=std::clamp(amplitude,0.,4096.);return true;
        })==Result::Invalid) valid=false;
        return valid && style.length>=0;
    }
    if (draw==Result::Invalid || (draw==Result::Applied && _stricmp(name,"Laser"))) return false;
    style.house=flag("IsHouseColor",false);style.intense=flag("IsIntense",false);
    number("SegmentLength",style.length);number("FadeDuration",style.life);
    // Mix reads Thickness with %d. Preserve its leading decimal conversion
    // (including existing art with a trailing dash) without tolerating overflow.
    if (YRpp::Ini::Read<48>(art.ini,art.section,"Thickness",YR_INI_ART,YR_INI_ART,
        [&](std::string_view v) {
            if (Text::ParseInt(v,style.width)) return true;
            v=YRpp::Ini::Trim(v);
            return !v.empty() && std::from_chars(v.data(),v.data()+v.size(),style.width).ec==std::errc{};
        })==Result::Invalid) return false;
    if (style.length<0 || style.width<1 || style.life<1 || style.life>4096) return false;
    style.width=(std::min)(style.width,4096); // same bound as native Draw_Laser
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
    std::deque<Segment> segments,bolts,beams;
    static constexpr size_t beamCapacity=1024,beamDrawBudget=256;
    static constexpr uint64_t bullet=1ULL<<63,attachment=1ULL<<62,debris=1ULL<<61;
    struct Definition {Style value;bool valid{},animated{};};
    std::unordered_map<std::string,Definition> catalog;
    bool catalogRead{};
    static std::string folded(const char* name) {
        std::string id(name);
        for (auto& c:id) if (c>='a' && c<='z') c=char(c-'a'+'A');
        return id;
    }
    void define(const Rules& r) {
        auto [it,created]=catalog.try_emplace(folded(r.section));
        auto& d=it->second;
        if (created) d.valid=parse(r,d.value,&d.animated);
    }
    bool lookup(const Rules& r,Style& style,bool& animated) const {
        if (!_stricmp(r.section,"none") || !_stricmp(r.section,"<none>")) return false;
        // An older host can lack ART key enumeration. Keep direct resolution
        // in that case, but never turn typos in a real catalog into red lasers.
        if (catalog.empty()) return parse(r,style,&animated);
        const auto it=catalog.find(folded(r.section));
        if (it==catalog.end() || !it->second.valid) return false;
        style=it->second.value;animated=it->second.animated;return true;
    }
    std::unordered_map<uint32_t,YR_TechnoRefV1> attached;
    static bool same(const Style& a,const Style& b) noexcept {
        return a.flh.x==b.flh.x && a.flh.y==b.flh.y && a.flh.z==b.flh.z &&
            a.length==b.length && a.width==b.width && a.life==b.life &&
            a.rgb[0]==b.rgb[0] && a.rgb[1]==b.rgb[1] && a.rgb[2]==b.rgb[2] &&
            a.plots==b.plots && a.depth==b.depth && a.hidden==b.hidden &&
            a.colors[0]==b.colors[0] && a.colors[1]==b.colors[1] && a.colors[2]==b.colors[2] &&
            a.alternate==b.alternate && a.house==b.house && a.intense==b.intense && a.beam==b.beam &&
            a.beam_rgb==b.beam_rgb && a.amplitude==b.amplitude && a.turret==b.turret && a.vertical==b.vertical &&
            a.cloak==b.cloak && a.detect==b.detect && a.pod==b.pod && a.hideable==b.hideable &&
            a.lease==b.lease && a.animation==b.animation;
    }
    void detach(uint32_t id) noexcept {
        if (attached.empty()) return;
        attached.erase(id);types.erase(attachment|id);active.erase(attachment|id);
    }
    void retire(uint32_t id) noexcept {active.erase(id);detach(id);}
    void setAttached(const YR_TechnoRefV1& ref,List list) {
        const uint32_t id=uint32_t(ref.id);
        if (ref.id<=0 || !ref.generation || !ref.registration || unsigned(ref.kind)>YR_TECHNO_BUILDING || list.empty()) {detach(id);return;}
        const uint64_t key=attachment|id;
        const auto old=types.find(key);
        const auto actor=attached.find(id);
        bool changed=old==types.end() || actor==attached.end() ||
            actor->second.generation!=ref.generation || actor->second.registration!=ref.registration || actor->second.kind!=ref.kind ||
            old->second.size()!=list.size();
        // Only on a committed lease-list change. Comparing the actual mounts
        // preserves anchors across unrelated AE publications and refreshes.
        for (size_t i=0;!changed && i<list.size();++i) changed=!list[i].lease || !same(old->second[i],list[i]);
        if (!changed) return;
        const auto track=active.find(key);
        if (track!=active.end() && actor!=attached.end() && old!=types.end() &&
            actor->second.generation==ref.generation && actor->second.registration==ref.registration && actor->second.kind==ref.kind) {
            // Committed local changes only. Preserve surviving lease anchors,
            // without a second per-tick walk or a world-object reverse index.
            std::unordered_map<uint64_t,size_t> byLease;
            for (size_t i=0;i<old->second.size();++i) if (old->second[i].lease) byLease.emplace(old->second[i].lease,i);
            std::vector<Track::Anchor> anchors(list.size());
            for (size_t i=0;i<list.size();++i) if (list[i].lease) {
                const auto found=byLease.find(list[i].lease);
                if (found!=byLease.end() && found->second<track->second.anchors.size() &&
                    same(old->second[found->second],list[i])) anchors[i]=track->second.anchors[found->second];
            }
            track->second.anchors=std::move(anchors);
        } else active.erase(key);
        attached.insert_or_assign(id,ref);types.insert_or_assign(key,std::move(list));
    }
    void observeAttached(const YR_BEventV1& e,bool hide) {
        if (attached.empty()) return;
        const auto it=attached.find(uint32_t(e.instance));
        if (it==attached.end()) return;
        const auto& ref=it->second;
        if (e.data.motion.removed || e.actor.id!=e.instance || e.actor.generation!=e.owner.generation ||
            ref.generation!=e.actor.generation || ref.registration!=e.actor.registration || ref.kind!=e.actor.kind) {detach(uint32_t(e.instance));return;}
        observe(e,attachment|uint32_t(e.instance),hide);
    }
    bool hasShots{};
    void clear() {
        // Session/restore/disconnect only: erase the indexed AE mounts while
        // retaining immutable type mounts. No per-tick world or catalog scan.
        for (const auto& row:attached) types.erase(attachment|row.first);
        attached.clear();active.clear();segments.clear();bolts.clear();beams.clear();
    }
    template<class Accept=std::nullptr_t>
    void bind(const Rules& c,uint64_t key,Accept accept=nullptr,bool keepLasers=true) {
        types.erase(key);
        char image[128]{};
        const bool voxel=(key&debris)!=0;
        const char* section=!voxel && c.text("Image",image)==Result::Applied ? image : c.section;
        List list;
        // Art defines ordered mounts and indexed keys have no count.
        // Once per type, bounded at 32, stop at the first missing key.
        if (key&(bullet|debris)) {
            // VoxelAnim reads rules/map directly. BulletType uses its art
            // image. Resolve the final list first so a map replacement cannot
            // append to the rules list or leave stale animation mounts.
            std::string text;
            if (YRpp::Ini::Read<4098>(c.ini,section,"LaserTrail.Types",
                voxel ? YR_INI_RULES : YR_INI_ART,voxel ? YR_INI_MAP : YR_INI_ART,
                [&](std::string_view v) {text.assign(v);return true;})!=Result::Applied) return;
            std::string_view names=text;
            for (int n=0;n<32 && !names.empty();++n) {
                const auto pos=names.find(',');
                const auto name=YRpp::Ini::Trim(names.substr(0,pos));
                char id[128]{};
                Style s;
                bool animated=false;
                if (Text::ParseName(name,id) && lookup(Rules{c.ini,id},s,animated)) {
                    if (animated) {
                        if constexpr (!std::is_same_v<Accept,std::nullptr_t>) accept(Rules{c.ini,id},s);
                    } else if (keepLasers) list.push_back(s);
                }
                if (pos==names.npos) break;
                names.remove_prefix(pos+1);
            }
        } else {
            const Rules art{c.ini,section};
            for (int i=0;i<32;++i) {
                char field[48]{},name[128]{};
                std::snprintf(field,sizeof(field),"LaserTrail%d.Type",i);
                if (art.text(field,name,YR_INI_ART,YR_INI_ART)!=Result::Applied) break;
                Style s;
                bool animated=false;
                if (!lookup(Rules{c.ini,name},s,animated)) continue;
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
        while (!beams.empty() && int64_t(tick)-beams.front().tick>=beams.front().style.life)
            beams.pop_front();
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
    void visitBeams(int tick,bool hide,void* user,YR_RadSinkV1 sink) const noexcept {
        if (!sink) return;
        size_t budget=beamDrawBudget;
        // Local retained beams only. Host rechecks current fog/viewport;
        // drawing cannot create simulation objects, consume RNG or advance age.
        for (const auto& s:beams) {
            const auto& p=s.style;const int64_t age=int64_t(tick)-s.tick;
            if (age<0 || age>=p.life || (hide && p.hideable)) continue;
            const YR_RadTrailV1 data{sizeof(data),s.a.x,s.a.y,s.a.z,s.b.x,s.b.y,s.b.z,
                int(age),p.life,p.beam_rgb,p.amplitude};
            if (!sink(user,&data) || !--budget) break;
        }
    }
    void observe(const YR_BEventV1& e,uint64_t key,bool hide) {
        const bool shot=(key&bullet)!=0,voxel=(key&debris)!=0;
        if (e.tick<0 || e.instance<=0) return;
        const auto id=(key&(bullet|attachment|debris))|uint32_t(e.instance);
        const bool freeStep=e.stage==YR_B_TRAIL_PLAN && e.data.trail.struct_size>=sizeof(e.data.trail);
        const auto generation=freeStep ? e.data.trail.generation : e.owner.generation;
        const auto it=types.find(key);
        if (it==types.end() || !generation || (voxel && !freeStep) ||
            (freeStep && (e.data.trail.invisible || e.data.trail.removed))) {
            if (!active.empty()) active.erase(id);
            return;
        }
        const auto& mounts=it->second;
        auto& a=active[id];
        const auto registration=shot || voxel ? uint64_t(e.instance) : e.actor.registration;
        if ((freeStep && e.data.trail.rebase) || a.generation!=generation || a.registration!=registration || a.key!=key ||
            a.ownerSlot!=e.owner.slot || a.ownerId!=e.owner.id ||
            e.tick<a.tick || int64_t(e.tick)-a.tick>1 || a.anchors.size()!=mounts.size()) {
            a={generation,registration,key,-1,e.owner.slot,e.owner.id};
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
            int ownerColor=-1;
            if (hide && style.hideable) {anchor.valid=false;continue;}
            if (shot || voxel) {
                if (style.house && freeStep && unsigned(e.data.trail.house_rgb)<=0xffffff)
                    ownerColor=e.data.trail.house_rgb;
            } else {
                const auto& m=e.data.motion;
                YR_BMotionColorV1 colored{};colored.house_rgb=-1;
                auto& sample=colored.base;
                const bool wantsColor=style.house;
                sample.struct_size=wantsColor ? sizeof(colored) : sizeof(sample);
                if (!m.sample || !registration || (m.spawn_owner>0 && !m.airborne && !(e.original&YR_B_MOTION_MISSILE)) ||
                    m.sample(style.flh,(style.turret ? 1u : 0u)|(style.pod ? 2u : 0u),&sample)!=1 ||
                    sample.struct_size<sizeof(sample) || sample.underground || (style.pod && !sample.drop_pod) ||
                    (!sample.observer && (sample.shrouded || sample.fog)) ||
                    (m.cloaked && (!style.cloak || (style.detect && !sample.observer && !sample.allied && !sample.sensed)))) {
                    anchor.valid=false;continue;
                }
                current=sample.point;
                if (wantsColor && sample.struct_size>=sizeof(colored) &&
                    colored.house_rgb>=0 && colored.house_rgb<=0xffffff) ownerColor=colored.house_rgb;
                // Mix UpdateLaserTrails rebases every uncloaking tick.
                if (m.uncloaking && !style.cloak) {anchor={current,true};continue;}
            }
            if (!anchor.valid) {
                anchor={shot ? (freeStep ? e.data.trail.source : e.data.path.source) : current,true};
                if (!shot) continue;
            }
            const double x=double(current.x)-anchor.last.x,y=double(current.y)-anchor.last.y,z=double(current.z)-anchor.last.z;
            if (x*x+y*y+z*z<=double(style.length)*style.length) continue;
            if (!style.vertical || std::abs(x)>16. || std::abs(y)>16.) {
                auto& queue=style.beam ? beams : style.plots ? bolts : segments;
                const size_t capacity=style.beam ? beamCapacity : 4096;
                if (queue.size()>=capacity) queue.pop_front();
                Style emitted=style;
                if (ownerColor>=0) {
                    emitted.rgb[0]=(ownerColor>>16)&255;emitted.rgb[1]=(ownerColor>>8)&255;emitted.rgb[2]=ownerColor&255;
                }
                queue.push_back({anchor.last,current,e.tick,std::move(emitted)});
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
        if (unsigned(e.kind)>1 || !r.project || r.width<=0 || r.height<=0 || e.tick<0) return;
        // The legacy render payload is also used by MARKER. Never read the
        // laser tail unless this render event explicitly advertises it.
        const auto submit=e.stage==YR_B_RENDER && e.original>=int(sizeof(r)) ? r.lasers : nullptr;
        if (!submit && !r.draw) return;
        YR_BTrailSegmentV1 ribbons[64];
        YR_BPrimitiveV1 lines[128];
        uint32_t n=0,budget=4096;
        // Only retained local segments; no sampling, timer changes or RNG
        // on repaint. Recheck local visibility each frame, including
        // retained segments whose endpoints are now in fog.
        for (const auto& s:segments) {
            int64_t age=int64_t(e.tick)-s.tick;
            const auto& p=s.style;
            if (age<0 || age>=p.life || (hide && p.hideable)) continue;
            Point a{},b{};
            if (r.project(s.a,&a)!=1 || r.project(s.b,&b)!=1) continue;
            if (!e.kind && (a.z!=1 || b.z!=1 || !visibleBetween(r,s.a,s.b))) continue;
            const auto channel=[&](int v){return unsigned(p.intense ? (std::min)(255,2*v) : v);};
            if (submit) {
                // Retain RGB888 and lifetime independently. The native pass
                // handles depth, soft edges, viewport clipping and bloom.
                const uint32_t alpha=uint32_t(((p.life-age)*256+p.life/2)/p.life);
                if (!alpha || (a.x==b.x && a.y==b.y)) continue;
                const auto rgb=(channel(p.rgb[0])<<16)|(channel(p.rgb[1])<<8)|channel(p.rgb[2]);
                a.z=s.a.z;b.z=s.b.z;
                ribbons[n++]={sizeof(YR_BTrailSegmentV1),a,b,rgb,unsigned(p.width),alpha};
                if (n==64) {submit(ribbons,n);n=0;}
                if (!--budget) break;
                continue;
            }
            // Older hosts expose opaque RGB565 lines only. Keep bounded
            // work and draw the center first if the legacy budget runs out.
            if (unsigned(a.x)>=unsigned(r.width) || unsigned(a.y)>=unsigned(r.height) ||
                unsigned(b.x)>=unsigned(r.width) || unsigned(b.y)>=unsigned(r.height)) continue;
            const auto fade=[&](int v){return unsigned(channel(v)*(p.life-age)/p.life);};
            const auto color=(fade(p.rgb[0])>>3)<<11 | (fade(p.rgb[1])>>2)<<5 | (fade(p.rgb[2])>>3);
            const bool horizontal=std::abs(b.x-a.x)>=std::abs(b.y-a.y);
            const int width=(std::min)(p.width,128);
            for (int j=0;j<width && budget;++j) {
                const int offset=(j&1) ? -(j+1)/2 : j/2;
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
        if (n) {
            if (submit) submit(ribbons,n);
            else r.draw(lines,n);
        }
    }
};
}
