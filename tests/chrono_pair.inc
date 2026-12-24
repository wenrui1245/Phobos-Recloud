// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_b2_plans.h"
#include <cstdio>
inline void CheckChronoPair(decltype(YR_TeamPlansV1::chrono) fn,void (*check)(bool,const char*)) {
    struct Keys {const char *s="",*w="",*mapS="",*mapW="";} k;
    YR_SidebarConfigV2 cfg{nullptr,&k,[](void* ctx,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t cap)->int32_t {
        if (strcmp(section,"General")) return 0;
        auto& kv=*static_cast<Keys*>(ctx);
        const bool s=!strcmp(key,"AIChronoSphereSW");
        return snprintf(buf,cap,"%s",layer==YR_INI_MAP ? (s?kv.mapS:kv.mapW) : (s?kv.s:kv.w));
    }};
    const YR_ChronoTypeV1 types=[](int32_t i,const char** name,int32_t* next)->int32_t {
        constexpr const char* names[]={"S1","W1","S2","W2","S3","other"};
        if (i<0 || i>=5) return 0;
        *name=names[i];*next=i==0 ? 1 : i==2 ? 4 : -1;
        return i%2+1;
    };
    check(fn!=nullptr,"chrono policy present");
    int32_t a=-7,b=-9;
    const auto pair=[&](int first,int second){return fn(&cfg,6,types,&a,&b)==1 && a==first && b==second;};
    check(pair(4,3),"last chrono types, no implicit successor");
    k.s=" s1 ";
    check(pair(0,1),"explicit chrono successor");
    k.w="W2";
    check(pair(0,3),"explicit warp before successor");
    k.mapS="S2";k.mapW="w1";
    check(pair(2,1),"map pair overrides rules");
    k.mapW="S1";
    check(pair(2,3),"wrong target kind and invalid successor");
    k.mapS="W1";
    check(pair(4,3),"invalid source and target fallback");
    check(!fn(&cfg,2,[](int32_t,const char** n,int32_t*)->int32_t{*n="warp";return 2;},&a,&b)
        && !fn(&cfg,6,nullptr,&a,&b) && !fn(&cfg,6,types,&a,&a) && !fn(nullptr,6,types,&a,&b)
        && a==4 && b==3,"atomic decline missing chrono pair");
}
