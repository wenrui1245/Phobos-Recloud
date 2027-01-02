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
        int align=2,horiz=2,vert{},anchor{};
        char image[64]{},palette[64]{"palette.pal"};
        std::array<int32_t,2> spacing{};
        bool customSpacing{},ratioFrame{};
        std::array<int32_t,2> delta{},shield{};
        uint32_t green=0xff00ff00,yellow=0xffffff00,red=0xffff0000;
        bool observer=true,hide{},timer{},percent{},background{};
    };
    using List=std::vector<Style>;
    using Rules=PhobosRules::Rules;
    using Result=YRpp::Ini::Result;
    struct Bound {List styles;bool useDefault{},permanent{},fakeHealth=true;};
    List defaults[4];
    bool ready[4]{};
    std::unordered_map<uint64_t,Bound> rows;

    static bool eq(std::string_view v,const char* lit) noexcept {
        return v.size()==std::strlen(lit) && !_strnicmp(v.data(),lit,v.size());
    }
    template<class Parse>
    static bool style(const Rules& cfg,bool inf,Parse house,Style& b) {
        char key[64]{};
        if (!cfg.flag("VisibleInSpecialState",1)) return false;
        if (cfg.text("Shape",b.image)==Result::Applied) {
            (void)cfg.text("Palette",b.palette);
            b.ratioFrame=cfg.flag("Shape.PercentageFrame",0)!=0;
        }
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
        b.customSpacing=read("Shape.Spacing",[&](auto text) {
            return YRpp::Ini::Integers(text,b.spacing);
        })==Result::Applied;
        read("Anchor.Building",[&](auto v) {
            static constexpr const char* names[]={"top","lefttop","leftbottom","bottom","rightbottom","righttop"};
            for (int i=0;i<6;++i) if (eq(v,names[i])) {b.anchor=i;return true;}
            return false;
        });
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
        if (unsigned(kind)>YR_TECHNO_BUILDING || index<0) return;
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
                        kind==YR_TECHNO_UNIT ? "Vehicles.DefaultDigitalDisplayTypes" :
                        kind==YR_TECHNO_BUILDING ? "Buildings.DefaultDigitalDisplayTypes":"Aircraft.DefaultDigitalDisplayTypes";
                    list({cfg.ini,"AudioVisual"},name,inf,house,defaults[kind]);
                    ready[kind]=true;
                }
                if (defaults[kind].empty()) return;
                b.useDefault=true;
            } else if (result!=Result::Applied || b.styles.empty()) return;
            b.permanent=cfg.flag("HealthBar.Permanent",0)!=0;
            b.fakeHealth=cfg.flag("DigitalDisplay.Health.FakeAtDisguise",
                Rules{cfg.ini,"AudioVisual"}.flag("DigitalDisplay.Health.FakeAtDisguise",1))!=0;
            rows.emplace(key,std::move(b));
        } catch (...) {}
    }
    static bool sprites(const Style& b,const Digits& label,const YR_BMarkerV1& m,
                        bool building,int64_t x,int64_t y,int band,int value,int maximum) noexcept {
        if (!*b.image || !(m.flags&YR_B_MARKER_SPRITES) || !m.sprites ||
            x< -4096 || x>INT32_MAX-32768 || y< -4096 || y>INT32_MAX-32768) return false;
        YR_BMarkerRunV1 run{};
        run.struct_size=sizeof(run);
        std::memcpy(run.image,b.image,sizeof(run.image));
        std::memcpy(run.palette,b.palette,sizeof(run.palette));
        run.x=int(x);run.y=int(y);run.align=b.align;run.above=b.vert==0;
        run.ratio=-1;
        if (b.ratioFrame) {
            run.count=1;
            run.ratio=value>=maximum ? 10000:int((int64_t(value)*10000+maximum/2)/maximum);
        } else {
            static_assert(int(Digits::Capacity)<=int(YR_B_MARKER_GLYPHS));
            run.count=label.length;
            run.step_x=b.customSpacing ? b.spacing[0]:4;
            // Mix's printer subtracts spacing.Y, whereas the host adds a
            // signed screen delta. Right alignment reverses X only.
            const int spacingY=b.customSpacing ? b.spacing[1]:(building ? -2:0);
            if (run.step_x< -512 || run.step_x>512 || spacingY< -512 || spacingY>512) return false;
            run.step_y=-spacingY;
            if (b.align==1) {
                run.x-=label.length*run.step_x/2;
                run.y+=label.length*spacingY/2;
            } else if (b.align==2) {
                run.x-=run.step_x;
                run.step_x=-run.step_x;
            }
            // Mix uses frames 0..29 for three digit bands and pairs of
            // slash/percent signs at 30..35. Timers use the percent slot.
            for (int i=0;i<label.length;++i) {
                const char c=label.text[b.align==2 ? label.length-1-i:i];
                run.frames[i]=(c>='0' && c<='9') ? 10*band+c-'0':30+2*band+(c!='/');
            }
        }
        return m.sprites(&run)==1;
    }
    void draw(const YR_BEventV1& e,const YR_TechnoReaderV1* reader,double yellow,double red) const noexcept {
        if (rows.empty() || e.struct_size<sizeof(e) || e.stage!=YR_B_MARKER || e.kind!=YR_B_MARKER_AFTER ||
            e.tick<0 || e.actor.id<=0 || !e.actor.registration || !e.actor.generation ||
            unsigned(e.actor.kind)>YR_TECHNO_BUILDING || !reader ||
            reader->struct_size<offsetof(YR_TechnoReaderV1,read_effect_summary) || !reader->read) return;
        const auto& m=e.data.marker;
        if (!(m.flags&YR_B_MARKER_NATIVE) || !(m.flags&YR_B_MARKER_DETAILS) ||
            !m.measure || !m.render || !m.render->blend || m.strength<=0 || m.maximum<=0) return;
        const bool observer=(m.flags&YR_B_MARKER_OBSERVER)!=0;
        const int relation=(m.flags&YR_B_MARKER_OWN) ? 1 : (m.flags&YR_B_MARKER_ALLY) ? 2 : 4;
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
        const bool building=e.actor.kind==YR_TECHNO_BUILDING;
        if (building && !(m.flags&YR_B_MARKER_BOUNDS)) return;
        const int len=inf ? 8:17;
        // Only this actor's configured labels can request a metric. No
        // cross-event references. The host still controls each read.
        int shieldNow=0,shieldMax=0,shieldDelta=0;
        bool measuredShield=false,hasShield=false,measuredDelta=false;
        for (const Style& b : styles) {
            if (!(show&b.show) || (observer ? !b.observer : !(b.mask&relation))) continue;
            // Shield offsets apply to every label. Query once, and only when
            // an authorized label actually needs this actor's measurements.
            if (!measuredShield) {
                measuredShield=true;
                hasShield=m.measure(YR_B_MARKER_SHIELD,0,&shieldNow,&shieldMax)==1;
            }
            int value=0,max=0;
            const bool shield=b.metric==YR_B_MARKER_SHIELD;
            if (shield) {
                if (!hasShield) continue;
                value=shieldNow;max=shieldMax;
            } else if (b.metric==PH_VALUE_HP) {
                value=m.strength;max=m.maximum;
                if (row->second.fakeHealth) {
                    int apparent=0,limit=0;
                    if (m.measure(PH_VALUE_HP,1,&apparent,&limit)==1) {value=apparent;max=limit;}
                }
            } else if (m.measure(b.metric,b.index,&value,&max)!=1) continue;
            Digits label;
            if (!label.format(value,max,b.divisor,b.timer,b.percent,b.hide)) continue;
            // Mix adds the active type's BracketDelta to shield labels only.
            // One optional read per actor pass, after the display gates.
            if (shield && !measuredDelta) {
                measuredDelta=true;
                int delta=0,limit=0;
                if (m.measure(YR_B_MARKER_SHIELD,1,&delta,&limit)==1 && limit==1) shieldDelta=delta;
            }
            const auto* bracket=building && (m.flags&YR_B_MARKER_SPRITES) && m.brackets ? m.brackets+b.anchor:nullptr;
            const int64_t x=(bracket ? int64_t(bracket->x)-((b.anchor==1 || b.anchor==2)?8:0) :
                building ? int64_t(m.left)+(int64_t(m.right)-m.left)*b.horiz/2 :
                int64_t(e.position.x)+1+inf+len*(b.horiz-1))+b.delta[0]+(hasShield?b.shield[0]:0);
            const int64_t y=(bracket ? int64_t(bracket->y)-(b.anchor==0?4:0) :
                building ? int64_t(m.top)+(int64_t(m.bottom)-m.top)*b.vert/2 :
                int64_t(e.position.y)-28+inf+len*3*b.vert/2)+m.offset+b.delta[1]+
                (hasShield?b.shield[1]:0)-(b.vert==0 && hasShield ? 4:0)+(shield?shieldDelta:0);
            const int band=value>max*yellow ? 0:value>max*red ? 1:2;
            if (sprites(b,label,m,building,x,y,band,value,max)) continue;
            label.paint(*m.render,x,y-(b.vert==0 ? 12:0),b.align,band==0?b.green:band==1?b.yellow:b.red,b.background);
        }
    }
};
}
