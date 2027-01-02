// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "yrpp_b_api.h"
#include "selection_art.h"
#include "techno_ref_api.h"
#include <unordered_map>
#include <climits>

namespace PhobosDisplay {
struct SelectBoxes {
    struct Style {
        YR_BLocalShapeV1 art{sizeof(YR_BLocalShapeV1)};
        std::array<int32_t,3> frame{},groundFrames{};
        YR_BLocalShapeV1 ground{sizeof(YR_BLocalShapeV1)};
        uint32_t lineColor[3]{0x00ff00,0x00ff00,0x00ff00};
        bool line{},dashed{},always=true,above=true;
        int mask=15;
        bool observer=true;
    };
    struct Bound {
        Style style;
        int hp{};
    };
    std::unordered_map<uint64_t,Bound> rows;
    Style infantry{},mobile{};
    bool ready{};

    template<class Parse>
    static Style parse(const PhobosRules::Rules& src,bool foot,Parse house) {
        Style b;
        b.above=src.flag("DrawAboveTechno",1)!=0;
        const auto asset=[&](const char* tag,const char* suffix,char (&out)[64]) {
            YRpp::Ini::Read<66>(src.ini,src.section,tag,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v){
                if ((v.size()==4 && !_strnicmp(v.data(),"none",4)) ||
                    (v.size()==6 && !_strnicmp(v.data(),"<none>",6))) {out[0]=0;return true;}
                if (v.size()<5 || v.size()>63 || v.find('.')!=v.size()-4 ||
                    v.find_first_of("/\\:*?\"<>|\r\n\t")!=v.npos ||
                    _strnicmp(v.data()+v.size()-4,suffix,4)) return false;
                return PhobosRules::Text::ParseName(v,out);
            });
        };
        asset("Shape",".shp",b.art.image);

        asset("GroundShape",".shp",b.ground.image);
        asset("GroundPalette",".pal",b.ground.palette);
        if (!*b.ground.palette) strcpy_s(b.ground.palette,"palette.pal");
        b.line=src.flag("GroundLine",0)!=0;
        b.dashed=src.flag("GroundLine.Dashed",0)!=0;
        b.always=src.flag("Ground.AlwaysDraw",1)!=0;
        const auto groundRead=[&](const char* name,auto parse) {
            return YRpp::Ini::Read<96>(src.ini,src.section,name,YR_INI_RULES,YR_INI_MAP,parse);
        };
        std::array<int32_t,2> groundOffset{};
        groundRead("GroundOffset",[&](auto text){return YRpp::Ini::Integers(text,groundOffset);});
        b.ground.x=groundOffset[0];b.ground.y=groundOffset[1];
        if (foot) b.groundFrames={1,1,1};
        groundRead("GroundFrames",[&](auto text){return YRpp::Ini::Integers(text,b.groundFrames);});
        const auto color=[&](const char* name,uint32_t& value) {
            groundRead(name,[&](auto text) {
                std::array<int32_t,3> rgb{};
                if (!YRpp::Ini::Integers(text,rgb) || unsigned(rgb[0])>255 || unsigned(rgb[1])>255 || unsigned(rgb[2])>255) return false;
                value=(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];return true;
            });
        };
        color("GroundLineColor",b.lineColor[0]);
        b.lineColor[1]=b.lineColor[2]=b.lineColor[0];
        color("GroundLineColor.ConditionYellow",b.lineColor[1]);
        b.lineColor[2]=b.lineColor[1];
        color("GroundLineColor.ConditionRed",b.lineColor[2]);
        asset("Palette",".pal",b.art.palette);
        if (!*b.art.palette) strcpy_s(b.art.palette,"palette.pal");
        b.art.x=foot ? 8:1;
        b.art.y=foot ? -3:-4;
        std::array<int32_t,2> offset{};
        YRpp::Ini::Read<96>(src.ini,src.section,"Offset",YR_INI_RULES,YR_INI_MAP,[&](auto text) {
            std::array<int32_t,2> xy{};
            if (!YRpp::Ini::Integers(text,xy) || xy[0]<-4096 || xy[0]>4096 || xy[1]<-4096 || xy[1]>4096)
                return false;
            offset=xy;return true;
        });
        b.art.x+=offset[0];b.art.y+=offset[1];
        if (foot) b.frame={1,1,1};
        YRpp::Ini::Read<96>(src.ini,src.section,"Frame",YR_INI_RULES,YR_INI_MAP,
            [&](auto text){return YRpp::Ini::Integers(text,b.frame);});
        YRpp::Ini::Read<96>(src.ini,src.section,"Frames",YR_INI_RULES,YR_INI_MAP,
            [&](auto text){return YRpp::Ini::Integers(text,b.frame);});
        b.observer=src.flag("VisibleToHouses.Observer",1)!=0;
        YRpp::Ini::Read<256>(src.ini,src.section,"VisibleToHouses",YR_INI_RULES,YR_INI_MAP,[&](auto text){
            const int mask=house(text);
            if (unsigned(mask)>15) return false;
            b.mask=mask;
            return true;
        });
        return b;
    }

    template<class Parse>
    void bind(const PhobosRules::Rules& c,int kind,int index,Parse house) noexcept {
        if (unsigned(kind)>YR_TECHNO_BUILDING || index<0) return;
        const auto key=uint64_t(index)*4+kind;
        rows.erase(key);
        if (!c.ini.read || !c.section || !*c.section) return;
        try {
            const bool foot=kind==YR_TECHNO_INFANTRY;
            if (!ready) {
                const PhobosRules::Rules av{c.ini,"AudioVisual"};
                const auto base=[&](const char* key,bool inf) {
                    char section[128]{};
                    if (av.text(key,section)!=YRpp::Ini::Result::Applied || !_stricmp(section,"none") ||
                        !_stricmp(section,"<none>")) return Style{};
                    return parse({c.ini,section},inf,house);
                };
                infantry=base("DefaultInfantrySelectBox",true);
                mobile=base("DefaultUnitSelectBox",false);
                ready=true;
            }
            char section[128]{};
            const auto res=c.text("SelectBox",section);
            Style b;
            if (res==YRpp::Ini::Result::Applied) {
                if (!_stricmp(section,"none") || !_stricmp(section,"<none>")) return;
                b=parse({c.ini,section},foot,house);
            } else {
                if (res!=YRpp::Ini::Result::Missing || kind==YR_TECHNO_BUILDING) return;
                b=foot ? infantry:mobile;
            }
            if ((!*b.art.image && !*b.ground.image && !b.line) || c.flag("HideSelectBox",0) || c.flag("HealthBar.Hide",0)) return;
            b.art.y+=c.number("PixelSelectionBracketDelta",0,-4096,4096);
            rows.emplace(key,Bound{b,c.number("Strength",0,1,INT_MAX)});
        } catch (...) {} // no stale type on failed rebind
    }
    void draw(const YR_BEventV1& e,const YR_TechnoReaderV1* reader,double yellow,double red,bool layered=false) const noexcept {
        if (rows.empty() || e.struct_size<sizeof(e) || e.stage!=YR_B_VISIBLE_ART ||
            !(e.kind&YR_B_MARKER_SELECTED) || e.tick<0 || e.actor.id<=0 || !e.actor.generation || !e.actor.registration ||
            unsigned(e.actor.kind)>YR_TECHNO_BUILDING || !reader ||
            reader->struct_size<offsetof(YR_TechnoReaderV1,read_effect_summary) || !reader->read) return;
        const auto* target=e.data.visible_art;
        if (!target || target->struct_size<sizeof(*target) || !target->stamp ||
            ((target->flags&YR_B_ART_BOUNDS) && target->left>=target->right)) return;
        YR_TechnoSnapshotV1 live{};
        if (reader->read(&e.actor,YR_TECHNO_ANY_TYPE,&live)!=YR_TECHNO_OK ||
            live.type_index<0 || live.strength<=0 || (live.flags&YR_TECHNO_IN_LIMBO)) return;
        const auto found=rows.find(uint64_t(live.type_index)*4+e.actor.kind);
        if (found==rows.end()) return;
        const auto& b=found->second.style;
        const bool before=(e.kind&YR_B_SELECTION_BEFORE)!=0;
        if (before!=(layered && !b.above)) return;
        const int relation=(e.kind&YR_B_MARKER_OWN) ? 1 : (e.kind&YR_B_MARKER_ALLY) ? 2 : 4;
        if (e.kind&YR_B_MARKER_OBSERVER ? !b.observer : !(b.mask&relation)) return;
        const auto hp=found->second.hp;
        if (!hp && (b.frame[0]!=b.frame[1] || b.frame[1]!=b.frame[2])) return;
        const int index=live.strength>hp*yellow ? 0 : live.strength>hp*red ? 1 : 2;
        if (e.actor.kind!=YR_TECHNO_BUILDING && target->struct_size>=sizeof(YR_BSelectionArtV1)) {
            const auto& ground=*reinterpret_cast<const YR_BSelectionArtV1*>(target);
            if (ground.ground_valid==1 && (b.always || ground.airborne==1)) {
                const auto gx=int64_t(ground.ground_x)+b.ground.x,gy=int64_t(ground.ground_y)+b.ground.y;
                if (*b.ground.image && gx>=INT_MIN && gx<=INT_MAX && gy>=INT_MIN && gy<=INT_MAX && b.groundFrames[index]>=0) {
                    auto shape=b.ground;shape.x=int(gx);shape.y=int(gy);shape.frame=b.groundFrames[index];
                    target->stamp(&shape);
                }
                if (b.line && ground.line) ground.line(e.position.x,e.position.y,ground.ground_x,ground.ground_y,b.lineColor[index],b.dashed);
            }
        }
        if (!*b.art.image) return;
        const auto x=int64_t(e.position.x)+b.art.x,y=int64_t(e.position.y)+b.art.y;
        if (x<INT_MIN || x>INT_MAX || y<INT_MIN || y>INT_MAX || b.frame[index]<0) return;
        auto row=b.art;
        row.frame=b.frame[index];row.x=int(x);row.y=int(y);
        target->stamp(&row);
    }
};
}
