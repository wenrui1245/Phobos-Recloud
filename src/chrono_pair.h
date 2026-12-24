// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_plans.h"
#include "yrpp_ini.hpp"

namespace PhobosSimulation {
// Binding only. The host exposes indexed lookup but no name/last-kind index.
// One reverse pass finds both defaults and explicit IDs, with one direct
// successor check at most. No retained config, allocations or tick work.
inline int32_t __cdecl ResolveChronoPair(const YR_SidebarConfigV2* cfg,int32_t count,
    YR_ChronoTypeV1 lookup,int32_t* sphere,int32_t* warp) noexcept {
    if (!cfg || !cfg->read || count<2 || !lookup || !sphere || !warp || sphere==warp) return 0;
    const auto read=[&](const char* key,char (&buf)[128]) {
        const auto layer=[&](uint32_t source) {
            return cfg->read(cfg->context,source,"General",key,buf,sizeof(buf));
        };
        int n=layer(YR_INI_MAP);
        if (!n) n=layer(YR_INI_RULES);
        if (n<0 || n>=127 || buf[n] || std::memchr(buf,0,n)) return false;
        const auto id=YRpp::Ini::Trim({buf,size_t(n)});
        if (!id.empty()) std::memmove(buf,id.data(),id.size());
        buf[id.size()]=0;
        return true;
    };
    char src[128]{},dst[128]{};
    if (!read("AIChronoSphereSW",src) || !read("AIChronoWarpSW",dst)) return 0;
    int32_t lastSource=-1,lastTarget=-1,source=-1,target=-1,post=-1;
    for (int32_t i=count-1;i>=0;--i) {
        const char* id=nullptr;
        int32_t next=-1;
        const int kind=lookup(i,&id,&next);
        if (!kind) continue;
        if (!id || !*id || (kind!=1 && kind!=2)) return 0;
        if (kind==1) {
            if (lastSource<0) lastSource=i;
            if (*src && !_stricmp(id,src)) {source=i;post=next;}
        } else {
            if (lastTarget<0) lastTarget=i;
            if (*dst && !_stricmp(id,dst)) target=i;
        }
        if (lastSource>=0 && lastTarget>=0 && (!*src || source>=0) && (!*dst || target>=0)) break;
    }
    if (lastSource<0 || lastTarget<0) return 0;
    if (target<0 && source>=0 && post>=0 && post<count && post!=source) {
        const char* name=nullptr;
        int32_t unused=-1;
        if (lookup(post,&name,&unused)==2 && name && *name) target=post;
    }
    *sphere=source>=0 ? source : lastSource;
    *warp=target>=0 ? target : lastTarget;
    return 1;
}
}
