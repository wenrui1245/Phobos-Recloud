// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "p11_digits.h"
#include "p11_metric.h"
#include "type_values.h"
#include "techno_ref_api.h"
#include <vector>
#include <unordered_map>

namespace PhobosDisplay {
struct Digital {
    struct Style {
        int metric=PH_VALUE_HP,index{},mask=1,show=3,divisor=1;
        int align=2,horiz=2,vert{};
        std::array<int32_t,2> delta{},shield{};
        uint32_t green=0xff00ff00,yellow=0xffffff00,red=0xffff0000;
        bool observer=true,hide{},timer{},percent{},background{};
    };
    using List=std::vector<Style>;
    using Rules=PhobosRules::Rules;
    using Result=YRpp::Ini::Result;
    struct Bound {List styles;bool useDefault{},permanent{};};
    List defaults[4];
    bool ready[4]{};
    std::unordered_map<uint64_t,Bound> rows;

    static bool eq(std::string_view v,const char* lit) noexcept {
        return v.size()==std::strlen(lit) && !_strnicmp(v.data(),lit,v.size());
    }
    template<class Parse>
    static bool style(const Rules& cfg,bool inf,Parse house,Style& b) {
        char key[64]{};
        if (cfg.text("Shape",key)!=Result::Missing || !cfg.flag("VisibleInSpecialState",1)) return false;
        const auto type=cfg.text("InfoType",key);
        if (type==Result::Invalid) return false;
        if (type==Result::Applied)
            b.metric=eq(key,"Shield") ? int(YR_B_MARKER_SHIELD) : ValueKind(key,PH_VALUE_NONE);
        if (!b.metric) return false;
        b.index=cfg.number("InfoIndex",0,0,INT32_MAX);
        b.hide=cfg.flag("HideMaxValue",inf)!=0;
        b.timer=cfg.flag("ValueAsTimer",0)!=0;
        b.percent=cfg.flag("Percentage",0)!=0;
        b.divisor=cfg.number("ValueScaleDivisor",b.timer?15:1,1,INT32_MAX);
        b.background=cfg.flag("Text.Background",0)!=0;
        b.observer=cfg.flag("VisibleToHouses.Observer",1)!=0;
        const auto read=[&](const char* tag,auto parse) {
            return YRpp::Ini::Read<256>(cfg.ini,cfg.section,tag,YR_INI_RULES,YR_INI_MAP,parse);
        };
        if (read("VisibleToHouses",[&](auto text) {
            const int mask=house(text);
            if (unsigned(mask)>15) return false;
            b.mask=mask;
            return true;
        })==Result::Invalid) return false;
        if (read("ShowType",[&](auto text) {
            int show=0;
            // Only the configured comma-separated predicates, once at bind.
            for (;;) {
                const auto comma=text.find(',');
                auto t=YRpp::Ini::Trim(text.substr(0,comma));
                if (eq(t,"selected")) show|=1;
                else if (eq(t,"cursorhover")) show|=2;
                else if (eq(t,"idle")) show|=4;
                else if (eq(t,"all")) show|=7;
                else return false;
                if (comma==text.npos) break;
                text.remove_prefix(comma+1);
            }
            b.show=show;
            return true;
        })==Result::Invalid) return false;
        const auto anchor=[&](const char* name,int& value,bool y=false) {
            read(name,[&](auto text) {
                if (eq(text,y?"top":"left")) value=0;
                else if (eq(text,"center") || eq(text,"centre")) value=1;
                else if (eq(text,y?"bottom":"right")) value=2;
                else return false;
                return true;
            });
        };
        anchor("Align",b.align);
        anchor("Anchor.Horizontal",b.horiz);
        anchor("Anchor.Vertical",b.vert,true);
        read("Offset",[&](auto v){return YRpp::Ini::Integers(v,b.delta);});
        if (b.metric==YR_B_MARKER_SHIELD) b.shield[1]=-10;
        read("Offset.ShieldDelta",[&](auto v){return YRpp::Ini::Integers(v,b.shield);});
        const auto color=[&](const char* name,uint32_t& dst) {
            read(name,[&](auto text) {
                std::array<int32_t,3> rgb{};
                if (!YRpp::Ini::Integers(text,rgb) || unsigned(rgb[0])>255 ||
                    unsigned(rgb[1])>255 || unsigned(rgb[2])>255) return false;
                dst=0xff000000u|(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];
                return true;
            });
        };
        color("Text.Color",b.green);
        color("Text.Color.ConditionYellow",b.yellow);
        color("Text.Color.ConditionRed",b.red);
        return true;
    }
    template<class Parse>
    static Result list(const Rules& cfg,const char* key,bool inf,Parse house,List& out) {
        // No DigitalDisplayTypes registry scan. Resolve only the explicit
        // names at bind time and share the class default list across types.
        return YRpp::Ini::Read<2048>(cfg.ini,cfg.section,key,YR_INI_RULES,YR_INI_MAP,[&](auto text) {
            List result;
            if (!eq(text,"none") && !eq(text,"<none>")) {
                int count=0;
                for (;;) {
                    const auto comma=text.find(',');
                    char section[128]{};
                    if (++count>32 || !PhobosRules::Text::ParseName(text.substr(0,comma),section)) return false;
                    Style b;
                    if (style({cfg.ini,section},inf,house,b)) result.push_back(b);
                    if (comma==text.npos) break;
                    text.remove_prefix(comma+1);
                }
            }
            out=std::move(result);
            return true;
        });
    }
    template<class Parse>
    void bind(const Rules& cfg,int kind,int index,Parse house) noexcept {
        if (unsigned(kind)>=YR_TECHNO_BUILDING || index<0) return; // no building anchor on .31
        const auto key=uint64_t(index)*4+kind;
        rows.erase(key);
        if (!cfg.ini.read || !cfg.section || !*cfg.section) return;
        try {
            if (cfg.flag("DigitalDisplay.Disable",0) || cfg.flag("HealthBar.Hide",0)) return;
            const bool inf=kind==YR_TECHNO_INFANTRY;
            Bound b;
            auto result=list(cfg,"DigitalDisplayTypes",inf,house,b.styles);
            if (result==Result::Missing) {
                if (!ready[kind]) {
                    const char* name=inf ? "Infantry.DefaultDigitalDisplayTypes" :
                        kind==YR_TECHNO_UNIT ? "Vehicles.DefaultDigitalDisplayTypes":"Aircraft.DefaultDigitalDisplayTypes";
                    list({cfg.ini,"AudioVisual"},name,inf,house,defaults[kind]);
                    ready[kind]=true;
                }
                if (defaults[kind].empty()) return;
                b.useDefault=true;
            } else if (result!=Result::Applied || b.styles.empty()) return;
            b.permanent=cfg.flag("HealthBar.Permanent",0)!=0;
            rows.emplace(key,std::move(b));
        } catch (...) {}
    }
    void draw(const YR_BEventV1& e,const YR_TechnoReaderV1* reader,double yellow,double red) const noexcept {
        if (rows.empty() || e.struct_size<sizeof(e) || e.stage!=YR_B_MARKER || e.kind!=YR_B_MARKER_AFTER ||
            e.tick<0 || e.actor.id<=0 || !e.actor.registration || !e.actor.generation ||
            unsigned(e.actor.kind)>=YR_TECHNO_BUILDING || !reader ||
            reader->struct_size<offsetof(YR_TechnoReaderV1,read_effect_summary) || !reader->read) return;
        const auto& m=e.data.marker;
        if (!(m.flags&YR_B_MARKER_NATIVE) || !(m.flags&YR_B_MARKER_DETAILS) ||
            !m.measure || !m.render || !m.render->blend || m.strength<=0 || m.maximum<=0) return;
        const bool observer=(m.flags&YR_B_MARKER_OBSERVER)!=0;
        const int relation=(m.flags&YR_B_MARKER_OWN) ? 1 : (m.flags&YR_B_MARKER_ALLY) ? 2 : 0;
        if (!observer && !relation) return; // ReadMetric is friendly-only
        YR_TechnoSnapshotV1 obj{};
        if (reader->read(&e.actor,YR_TECHNO_ANY_TYPE,&obj)!=YR_TECHNO_OK ||
            obj.type_index<0 || obj.strength<=0 || (obj.flags&YR_TECHNO_IN_LIMBO)) return;
        const auto row=rows.find(uint64_t(obj.type_index)*4+e.actor.kind);
        if (row==rows.end()) return;
        int show=m.flags&(YR_B_MARKER_SELECTED|YR_B_MARKER_HOVER);
        if (!show && !row->second.permanent) return;
        if (!show) show=4;
        const auto& styles=row->second.useDefault ? defaults[e.actor.kind]:row->second.styles;
        const bool inf=e.actor.kind==YR_TECHNO_INFANTRY;
        const int len=inf ? 8:17;
        // Only this actor's configured labels can request a metric. No
        // cross-event references. The host still controls each read.
        for (const Style& b : styles) {
            if (!(show&b.show) || (observer ? !b.observer : !(b.mask&relation))) continue;
            int value=0,max=0;
            if (m.measure(b.metric,b.index,&value,&max)!=1) continue;
            Digits label;
            if (!label.format(value,max,b.divisor,b.timer,b.percent,b.hide)) continue;
            const bool shield=b.metric==YR_B_MARKER_SHIELD;
            const int64_t x=int64_t(e.position.x)+1+inf+len*(b.horiz-1)+b.delta[0]+(shield?b.shield[0]:0);
            const int64_t y=int64_t(e.position.y)-28+inf+len*3*b.vert/2+m.offset+b.delta[1]+
                (shield?b.shield[1]:0)-(b.vert==0 ? (shield?16:12) : 0);
            const uint32_t color=value>max*yellow ? b.green : value>max*red ? b.yellow:b.red;
            label.paint(*m.render,x,y,b.align,color,b.background);
        }
    }
};
}
