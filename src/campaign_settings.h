// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "yrpp_ini.hpp"
#include <cstring>

namespace PhobosSimulation {
// Mission INI is borrowed only in LOAD_SETTINGS. The ranking phase follows
// ScenarioClass::Read_INI and can override the map values once.
struct CampaignSettings {
    uint64_t load{},campaign{};
    struct Mission {
        char id[260]{};
        int time[3]{-1,-1,-1};
        char text[4][31]{};
        bool show{},ranked{};
    } mission;
    char background[64]{},palette[64]{};
    YR_BLayoutV1 layout{};
    int mapShow=-1;
    bool mapBound{};

    static bool get(const YR_BLoadV1& from,int scope,const char* key,char (&buf)[128]) noexcept {
        buf[0]=0;
        return from.read(scope,key,buf,sizeof(buf))==1 && strnlen(buf,sizeof(buf))<sizeof(buf)-1;
    }
    static int timeValue(std::string_view v) noexcept {
        // INIClass::ReadTime uses 60 units per second. Require an entire
        // h:m:s token here, never accept a truncated or negative prefix.
        v=YRpp::Ini::Trim(v);
        const auto part=[&](int limit) {
            int n=0,digits=0;
            while (!v.empty() && digits<2 && v.front()>='0' && v.front()<='9') {
                n=10*n+v.front()-'0';v.remove_prefix(1);++digits;
            }
            return digits && n<limit ? n : -1;
        };
        const int hours=part(100);
        if (hours<0 || v.empty() || v.front()!=':') return -1;
        v.remove_prefix(1);
        const int min=part(60);
        if (min<0 || v.empty() || v.front()!=':') return -1;
        v.remove_prefix(1);
        const int sec=part(60);
        return sec>=0 && v.empty() ? ((hours*60+min)*60+sec)*60:-1;
    }
    void stage(const YR_BLoadV1& in) noexcept {
        mission={};
        if (!in.mission || !*in.mission || strnlen(in.mission,260)>=260 || !in.read) return;
        strcpy_s(mission.id,in.mission);
        char buf[128]{};
        uint32_t show{};
        mission.show=get(in,0,"ShowBriefing",buf) && YRpp::Ini::Boolean(buf,show) && show;
        constexpr const char* times[]={"Ranking.ParTimeEasy","Ranking.ParTimeMedium","Ranking.ParTimeHard"};
        constexpr const char* keys[]={"Ranking.UnderParTitle","Ranking.UnderParMessage",
                                     "Ranking.OverParTitle","Ranking.OverParMessage"};
        for (int i=0;i<3;++i)
            if (get(in,0,times[i],buf)) mission.time[i]=timeValue(buf);
        for (int i=0;i<4;++i)
            if (get(in,0,keys[i],buf) && std::strlen(buf)<31) strcpy_s(mission.text[i],buf);
    }
    int loading(const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
        const auto& in=e.data.load;
        if (e.kind!=640 && e.kind!=800) return YR_B_PASS;
        if (e.kind==640) stage(in);
        if (!in.read || !in.mission || !*in.mission) return YR_B_PASS;
        const bool wide=e.kind==800;
        bool changed=false;
        const auto axis=[&](const char* key,int previous) {
            char buf[128]{};
            int value{};
            const auto number=[&](int scope) {
                return get(in,scope,scope ? key:key+7,buf) && YRpp::Ini::Integer(buf,value) &&
                       value>=-4096 && value<=4096;
            };
            if (!number(0) && !number(1)) return previous;
            changed=true;
            return value;
        };
        const int x=axis(wide ? "DefaultLS800BriefLocX":"DefaultLS640BriefLocX",in.x);
        const int y=axis(wide ? "DefaultLS800BriefLocY":"DefaultLS640BriefLocY",in.y);
        const auto asset=[&](const char* key,char (&dest)[64])->const char* {
            char buf[128]{};
            if ((!get(in,0,key+7,buf) && !get(in,1,key,buf)) || !*buf || std::strlen(buf)>=64 ||
                std::strstr(buf,"..") || std::strpbrk(buf,"/\\:")) return nullptr;
            strcpy_s(dest,buf);
            return dest;
        };
        layout={asset(wide ? "DefaultLS800BkgdName":"DefaultLS640BkgdName",background),
                wide ? asset("DefaultLS800BkgdPal",palette):nullptr};
        const bool art=layout.background || layout.palette;
        if ((!changed && !art) || x< -4096 || x>4096 || y< -4096 || y>4096) return YR_B_PASS;
        out.value=1;out.dx=x;out.dy=y;out.layout=art ? &layout:nullptr;
        return YR_B_STOP;
    }
    int apply(const YR_BEventV1& e,YR_BReplyV1& out,bool allow) noexcept {
        const auto& in=e.data.campaign;
        if (e.kind==2) {
            const bool show=mapShow>=0 ? mapShow!=0 :
                (in.mission && !_stricmp(in.mission,mission.id) && mission.show);
            mission={};
            if (!show || !allow || in.retry) return YR_B_PASS;
            out.value=1;return YR_B_SET;
        }
        if (e.kind!=1 || unsigned(e.instance)>6 || mission.ranked) return YR_B_PASS;
        if (!in.mission || !*mission.id || _stricmp(in.mission,mission.id)) {
            mission={};return YR_B_PASS;
        }
        const int i=e.instance;
        if (i==6) mission.ranked=true;
        if (i<3) {
            if (mission.time[i]<0) return YR_B_PASS;
            out.value=mission.time[i];
        } else {
            const char* key=mission.text[i-3];
            if (!*key || !in.set_key || in.set_key(key)!=1) return YR_B_PASS;
            out.value=0;
        }
        return YR_B_SET;
    }
};
}
