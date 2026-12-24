// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "controls_api.h"
#include "yrpp_b_api.h"
#include "yrpp_ini.hpp"
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace PhobosDisplay {
struct SubtitleOptions {
    bool center{},hover{};
    int opacity=40,labels=6,records=12;
    uint32_t key{};
    bool operator==(const SubtitleOptions&) const=default;
    void bind(const YR_SidebarConfigV2& cfg,uint32_t hotkey) noexcept {
        using namespace YRpp::Ini;
        center=FirstBool(cfg,YR_INI_PLAYER,"Phobos","MessageDisplayInCenter",false);
        hover=FirstBool(cfg,YR_INI_PLAYER,"Phobos","MessageApplyHoverState",false);
        key=center && RulesFlag(cfg,"GlobalControls","ToggleMessageListKeyEnabled",true) ? hotkey : 0;
        auto get=[&](const char* tag,int def,int lo,int hi) {
            int n=def;
            Read<48>(cfg,"Phobos",tag,YR_INI_PLAYER,YR_INI_PLAYER,[&](auto text){return Integer(text,n);});
            return std::clamp(n,lo,hi);
        };
        opacity=get("MessageDisplayInCenter.BoardOpacity",40,0,100);
        labels=get("MessageDisplayInCenter.LabelsCount",6,1,32);
        records=get("MessageDisplayInCenter.RecordsCount",12,4,32);
    }
};

// A client of the host control tree. No input queue, message pump, or
// pointers to host text. History is local to the current offline session.
struct Subtitles {
    static constexpr uint32_t Prefix=offsetof(YR_ControlsV1,set_view)+sizeof(YR_ControlsV1::set_view);
    static constexpr int Row=22,History=2048;
    struct Line { std::wstring text;int64_t until{}; };
    const YR_ControlsV1* ui{};
    YR_Control panel{};
    SubtitleOptions options{};
    std::vector<Line> lines;
    int oldest{},skip{},width{},height{},last=-1,x{},y{},w{},h{};
    int64_t clock{},next=INT64_MAX;
    uint64_t generation{};
    bool expanded{},hovered{},invalid{};

    void close(YR_Control id) const noexcept {
        if (ui && id) try {ui->close(ui->context,id);} catch (...) {}
    }
    void reset() noexcept {
        close(panel);
        panel=0;lines.clear();oldest=skip=width=height=0;
        last=-1;clock=0;next=INT64_MAX;generation=0;
        invalid=expanded=hovered=false;
    }
    void attach(const YR_ControlsV1* api) noexcept {
        reset();
        ui=api && api->struct_size>=Prefix && api->create && api->open &&
            api->close && api->set_parent && api->set_view ? api : nullptr;
    }
    void shade(YR_ControlViewV1& view) const noexcept {
        view.mask=YR_UI_COLORS;
        view.opacity=expanded || hovered ? std::min(100,options.opacity+25) : options.opacity;
        view.text_rgb=0xffffff;
    }
    int limit() const noexcept {
        return std::min(expanded ? options.records : options.labels,(height-height/8)/Row-1);
    }
    bool inside(const YR_BEventV1& e) const noexcept {
        return panel && e.position.x>=x && e.position.x<x+w && e.position.y>=y && e.position.y<y+h;
    }
    bool rebuild() noexcept {
        const int size=int(lines.size()),max=limit();
        if (!ui || width<240 || (max<4 && expanded) || max<1) return false;
        const int available=std::min(max,size-skip);
        const int left=width/6,span=width-2*left;
        int count=0;
        const Line* active[32]{};
        int64_t due=INT64_MAX;
        // Only on a change. Inspect the visible window (at most 32),
        // never the full history. Independent durations can expire out of order.
        for (int i=0;i<available;++i) {
            const auto& record=lines[(oldest+size-1-skip-i)%History];
            if (!expanded && record.until<=clock) continue;
            if (!expanded) due=std::min(due,record.until);
            active[count++]=&record;
        }
        if (!count) {
            close(panel);panel=0;hovered=false;next=INT64_MAX;return !expanded;
        }
        const int rows=count*Row,top=height-height/8-rows;
        YR_Control pending{},child{};
        const auto reject=[&]{close(child);close(pending);return false;};
        try {
            const YR_ControlDescV1 root{sizeof(root),YR_UI_PANEL,left,top,span,rows,nullptr};
            auto* context=ui->context;
            pending=ui->create(context,&root);
            if (!pending) return false;
            YR_ControlViewV1 view{sizeof(view)};
            shade(view);
            if (!ui->set_view(context,pending,&view)) return reject();
            // One host label per visible row. Build detached so a rejected
            // child cannot suppress the original native text or the old panel.
            for (int i=0;i<count;++i) {
                const auto& line=active[count-1-i]->text;
                const YR_ControlDescV1 label{sizeof(label),YR_UI_LABEL,2,i*Row,span-4,Row,line.c_str()};
                child=ui->create(context,&label);
                if (!child || !ui->set_parent(context,child,pending)) return reject();
                child=0;
            }
            if (!ui->open(context,pending,expanded ? YR_UI_AREA : YR_UI_PASS)) return reject();
        } catch (...) {return reject();}
        close(panel);
        panel=pending;x=left;y=top;w=span;h=rows;next=due;
        return true;
    }
    void frame(const YR_BEventV1& e,const SubtitleOptions& cfg,uint64_t session) noexcept {
        if (!ui || e.struct_size<sizeof(e) || e.stage!=YR_B_RENDER) return;
        if (invalid || generation!=session || options!=cfg || e.tick<last) reset();
        options=cfg;
        if (!cfg.center || !session || e.kind!=0 || e.tick<0 || e.data.render.width<240 ||
            e.data.render.height<160 || e.data.render.width>16384 || e.data.render.height>16384) {
            if (generation) reset();
            return;
        }
        generation=session;
        if (last>=0 && !expanded && !hovered) clock+=e.tick-last;
        last=e.tick;
        const bool resized=width!=e.data.render.width || height!=e.data.render.height;
        width=e.data.render.width;height=e.data.render.height;
        if (panel && (resized || clock>=next) && !rebuild()) reset();
    }
    bool ready(const SubtitleOptions& cfg,uint64_t session) const noexcept {
        return ui && !invalid && session && session==generation && cfg.center && options==cfg;
    }
    bool text(const YR_BEventV1& e) noexcept try {
        const auto& v=e.data.ui_text;
        if (!v.text || v.ticks<=0 || v.locked || e.current!=0 || e.tick<last) return false;
        // The control service cannot measure wrapped UTF-16. Keep multi-line
        // and wide text on the original native path, without truncation.
        std::wstring copy;
        int wide=0;
        for (unsigned i=0;i<=112;++i) {
            const auto c=v.text[i];
            if (!c) break;
            if (i==112 || c<32 || (c>=0xd800 && c<=0xdfff)) return false;
            wide+=c>=128 ? 18:10;
            if (wide>width-2*(width/6)-12) return false;
            copy.push_back(wchar_t(c));
        }
        if (copy.empty()) return false;
        const int64_t delay=expanded || hovered ? 0 : e.tick-last;
        Line incoming{std::move(copy),clock+delay+v.ticks};
        const bool full=lines.size()==History;
        if (!full) lines.push_back(std::move(incoming));
        else {std::swap(lines[oldest],incoming);oldest=(oldest+1)%History;}
        const auto previous=skip;
        skip=0;
        if (rebuild()) return true;
        skip=previous;
        if (!full) lines.pop_back();
        else {oldest=(oldest+History-1)%History;std::swap(lines[oldest],incoming);}
        return false;
    } catch (...) {return false;}
    bool toggle(const SubtitleOptions& cfg,uint64_t session) noexcept {
        if (!ready(cfg,session) || lines.empty()) return false;
        const auto before=skip;
        skip=0;expanded=!expanded;
        if (rebuild()) return true;
        expanded=!expanded;skip=before;
        return false;
    }
    bool route(const YR_BEventV1& e,const SubtitleOptions& cfg,uint64_t session) noexcept {
        if (e.struct_size<sizeof(e) || e.stage!=YR_B_UI_OPTION || !ready(cfg,session)) return false;
        if (e.kind==YR_B_UI_TEXT) return text(e);
        if (e.kind==YR_B_UI_HOVER && panel && options.hover) {
            const bool hit=inside(e);
            if (hit!=hovered) {
                hovered=hit;
                YR_ControlViewV1 view{sizeof(view)};
                shade(view);
                try { if (!ui->set_view(ui->context,panel,&view)) reset(); } catch (...) {reset();}
            }
        } else if (e.kind==YR_B_UI_WHEEL && e.current==0 && expanded && inside(e) &&
            (e.instance==1 || e.instance==-1)) {
            const auto before=skip;
            skip=std::clamp(skip+e.instance,0,std::max(0,int(lines.size())-limit()));
            if (skip==before || rebuild()) return true;
            skip=before;
        }
        return false;
    }
};
}
