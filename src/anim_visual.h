// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "anim_keyframes.h"
#include "yrpp_b_api.h"
#include <string>
#include <unordered_map>

namespace PhobosVisual {
using namespace PhobosRules;
struct Art {
    Rules r;
    int number(const char* key,int lo,int hi,int fallback=0) const {
        int result=fallback;
        YRpp::Ini::Read<64>(r.ini,r.section,key,YR_INI_ART,YR_INI_ART,[&](auto v) {
            int n{};
            if (!Text::ParseInt(v,n) || n<lo || n>hi) return false;
            result=n;return true;
        });
        return result;
    }
    bool flag(const char* key,bool fallback=false) const {
        int result=fallback;
        YRpp::Ini::Read<48>(r.ini,r.section,key,YR_INI_ART,YR_INI_ART,
            [&](auto v){return Text::ParseBool(v,result);});
        return result!=0;
    }
    int alpha(const char* key) const {
        const int v=number(key,0,75,-1);
        return v<0 || v%25 ? 0 : 1+v/25;
    }
    void palette(char (&file)[32]) const {
        char name[32]{};
        if (r.text("CustomPalette",name,YR_INI_ART,YR_INI_ART)!=Result::Applied) return;
        const std::string_view s(name);
        if (s.size()<=4 || _stricmp(name+s.size()-4,".pal") ||
            s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-~")!=s.size()-4) return;
        std::memcpy(file,name,sizeof(name));
    }
};
struct Anim {
    std::string name;
    AlphaTrack normal,concealed;
    bool lit{},bracketY{};
    bool observer=true,restrictCloak{},invoker{},center{},extend{};
    int interval{},x{},anchor{},alpha{},cloaked{},mask=15;
    char palette[32]{},system[96]{};
    template<class Parse> bool bind(const Rules& r,Parse parse) {
        const Art art{r};
        observer=art.flag("VisibleToObserver",true);
        restrictCloak=art.flag("RestrictVisibilityIfCloaked");
        invoker=art.flag("VisibleTo.ConsiderInvokerAsOwner");
        YRpp::Ini::Read<256>(r.ini,r.section,"VisibleTo",YR_INI_ART,YR_INI_ART,[&](auto v){
            const int m=parse(v);
            if (m<0) return false;
            mask=m;return true;
        });
        interval=art.number("Tiled.Interval",1,32767);
        center=art.flag("Tiled.AlignToCenter");
        extend=art.flag("RenderIfOutOfScreen");
        normal.bind(r,"Translucency");
        concealed.bind(r,"Translucency.Cloaked");
        lit=art.flag("AltPalette.ApplyLighting");
        alpha=art.alpha("Translucency");
        cloaked=art.alpha("Translucency.Cloaked");
        x=art.number("XDrawOffset",-4096,4096);
        bracketY=art.flag("YDrawOffset.ApplyBracketHeight");
        art.palette(palette);
        if (r.text("AttachedSystem",system,YR_INI_ART,YR_INI_ART)!=Result::Applied) system[0]=0;
        char pos[24]{};
        if (r.text("AttachedAnimPosition",pos,YR_INI_ART,YR_INI_ART)==Result::Applied) {
            if (!_stricmp(pos,"center") || !_stricmp(pos,"centre")) anchor=1;
            if (!_stricmp(pos,"ground")) anchor=2;
        }
        if (observer && !restrictCloak && mask==15 && !interval && !center && !extend &&
            !lit && !art.flag("AltPalette") && normal.empty() && concealed.empty() &&
            !alpha && !cloaked && !x && !bracketY && !anchor && !*palette && !*system) return false;
        name=r.section;return true;
    }
    bool hidden(const YR_BEventV1& e,const YR_TechnoReaderV1* reader,
        decltype(YR_TechnoReaderV1::read_house) house) const noexcept {
        const auto& d=e.data.anim_draw;
        if (d.observer) return !observer;
        if (restrictCloak && d.cloaked && !d.allied && !d.sensed) return true;
        if (mask==15) return false;
        if (!mask) return true;
        const auto& a=d.parent_owner;
        const auto& b=d.viewer;
        if (!b.generation || b.id<=0 || b.slot<0) return true;
        // The draw callback supplies the invoker's alliance but not its owner.
        // Check the live object only when this particular mask needs its identity.
        const auto invokerOwner=[&] {
            if (!reader || reader->struct_size<offsetof(YR_TechnoReaderV1,read)+sizeof(reader->read) ||
                !reader->read || e.target.generation!=b.generation) return -1;
            YR_TechnoSnapshotV1 snapshot{};
            if (reader->read(&e.target,YR_TECHNO_ANY_TYPE,&snapshot)!=YR_TECHNO_OK) return -1;
            return snapshot.owner_id;
        };
        bool matches=false;
        if (invoker && e.target.registration) {
            if (e.target.generation!=b.generation) return true;
            const int id=invokerOwner();
            if (id<=0) return true;
            if (id==b.id) return !(mask&1);
            matches=(mask&(d.invoker_allied ? 2 : 4))!=0;
        } else {
            if (a.generation!=b.generation || a.id<=0 || a.slot<0 ||
                ((a.slot==b.slot)!=(a.id==b.id))) return true;
            if (a.id==b.id) return !(mask&1);
            if (e.actor.registration) {
                if (e.actor.generation!=b.generation) return true;
                matches=(mask&(d.allied ? 2 : 4))!=0;
            } else if ((mask&6)==6) {
                matches=true;
            } else if ((mask&6) && e.target.registration && invokerOwner()==a.id) {
                matches=(mask&(d.invoker_allied ? 2 : 4))!=0;
            }
            // Without an attached techno, allied describes the invoker (or
            // stays zero). Never infer an enemy or ally of a different house.
        }
        if (matches) return false;
        if (!(mask&8) || !house) return true;
        YR_OwnerInfoV1 viewer{};
        return house(b.generation,b.slot,b.id,&viewer)!=YR_TECHNO_OK ||
            viewer.slot!=b.slot || viewer.id!=b.id || !(viewer.flags&YR_OWNER_PASSIVE);
    }
};
struct Animations {
    uint64_t draw{},extend{},sprite{},anchor{},keep{};
    bool keepHidden{};
    std::unordered_map<int,Anim> rows;
    bool enabled() const {return draw || extend || sprite || anchor || keep;}
    void reset() {rows.clear();keepHidden=false;}
    int decide(const YR_BEventV1& e,YR_BReplyV1& r,const YR_TechnoReaderV1* reader=nullptr,
        decltype(YR_TechnoReaderV1::read_house) house=nullptr) const noexcept {
        if (e.type_index<0) return YR_B_PASS;
        if (e.stage==YR_B_KEEP_ANIM) {
            if (!keepHidden || !e.data.scene.type_name) return YR_B_PASS;
            r.value=1;return YR_B_SET;
        }
        if (e.stage==YR_B_SPRITE && e.kind!=YR_B_ANIMATION) return YR_B_PASS;
        const auto it=rows.find(e.type_index);
        if (e.stage==YR_B_ANIM_DRAW && keepHidden && (e.kind&3)) {
            r.value=2;return YR_B_SET;
        }
        if (it==rows.end()) {
            if (e.stage==YR_B_ANIM_DRAW && (e.kind&4) && e.owner.generation && e.owner.slot>=0 && e.owner.id>0 &&
                e.owner.generation==e.data.anim_draw.viewer.generation) {
                r.owner=e.owner;r.value=1;return YR_B_SET;
            }
            return YR_B_PASS;
        }
        const auto& a=it->second;
        if (e.stage==YR_B_SPRITE) {
            const int frame=e.data.picture.frame;
            if ((!a.x && !*a.palette) || unsigned(frame)>65535 ||
                int64_t(e.position.x)+a.x>INT32_MAX || int64_t(e.position.x)+a.x<INT32_MIN) return YR_B_PASS;
            r.value=frame;r.dx=a.x;
            if (*a.palette) {r.count=YR_B_PALETTE_FILE;r.palette_file=a.palette;}
            return YR_B_SET;
        }
        if (e.stage==YR_B_ANIM_DRAW) {
            const auto& d=e.data.anim_draw;
            if (!d.name || _stricmp(d.name,a.name.c_str())) return YR_B_PASS;
            if (a.hidden(e,reader,house)) {r.value=2;return YR_B_SET;}
            if (d.tiled) {r.dx=a.interval;r.dy=a.center;}
            if (!d.translucent) {
                const bool cloak=d.cloaked && (a.cloaked || !a.concealed.empty());
                const auto& track=cloak ? a.concealed : a.normal;
                r.count=track.at(d.stage,d.frames,cloak ? a.cloaked : a.alpha);
                if (r.count==1 && d.level>0 && d.level<15) r.count=d.level>5 ? 3 : 2;
            }
            if ((e.kind&4) && e.owner.generation && e.owner.id>0 && e.owner.slot>=0 &&
                e.owner.generation==d.viewer.generation) {r.owner=e.owner;r.vz=a.lit ? 1. : 0.;}
            if (!r.dx && !r.dy && !r.count && !r.owner.generation) return YR_B_PASS;
            r.value=1;return YR_B_SET;
        }
        if (!e.data.scene.type_name || _stricmp(e.data.scene.type_name,a.name.c_str())) return YR_B_PASS;
        if (e.stage==YR_B_EXTEND_FRAME && a.extend) r.value=1;
        else if (e.stage==YR_B_ANCHOR && a.anchor) r.value=a.anchor;
        else return YR_B_PASS;
        return YR_B_SET;
    }
};
}
