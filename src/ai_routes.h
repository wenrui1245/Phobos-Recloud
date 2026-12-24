// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "chrono_pair.h"
#include <climits>

namespace PhobosRoutes {
constexpr int total=100000000;
// One configuration token at a time. Decimal integer arithmetic avoids
// rounding near the cumulative endpoint and needs no allocation.
inline int32_t __cdecl Weight(const char* country,const char* route,const char* text,int32_t* out) noexcept {
    if (!country || !*country || !route || !*route || !text || !out) return 0;
    auto token=YRpp::Ini::Trim(text);
    if (token.ends_with('%')) token=YRpp::Ini::Trim(token.substr(0,token.size()-1));
    int value=0,unit=1000000;
    bool fractional=false,digit=false;
    for (const char ch:token) {
        if (ch=='.' && !fractional) {fractional=true;continue;}
        if (ch<'0' || ch>'9') return 0;
        digit=true;
        if (!fractional) value=value*10+(ch-'0')*1000000;
        else {
            unit/=10;
            if (!unit && ch!='0') return 0;
            value+=(ch-'0')*unit;
        }
        if (value>total) return 0;
    }
    if (!digit) return 0;
    *out=value;
    return 1;
}
inline int32_t __cdecl Route(const char* country,const int32_t* ends,uint32_t n,int32_t roll,int32_t* out) noexcept {
    // Host Choices::Add enforces sorted cumulative ends. Use its roll once.
    if (!country || !*country || !ends || !out || !n || n>INT_MAX ||
        unsigned(roll)>=total || ends[n-1]!=total) return 0;
    uint32_t left=0,right=n;
    while (left<right) {
        const auto mid=left+(right-left)/2;
        if (ends[mid]<=roll) left=mid+1;
        else right=mid;
    }
    if (left==n || ends[left]>total || (left && (ends[left-1]<0 || ends[left-1]>roll))) return 0;
    *out=int32_t(left);
    return 1;
}
inline int32_t __cdecl Root(int32_t owner,int32_t building,int32_t position,int32_t* out) noexcept {
    if (!out || owner<0 || building<0 || position<0) return 0;
    // The host checks the active owner's yards and their placement forms.
    // Prefer the earliest BuildConst entry, regardless of heap order.
    *out=position;
    return 1;
}
}
