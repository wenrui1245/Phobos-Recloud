// SPDX-License-Identifier: GPL-3.0-or-later
// The Parser<T>::TryParse specializations below come from Mix 314a8b2,
// src/Utilities/Parser.h, with bounded SDK strings and x64 output types.
/*
 *Copyright (c) 2008+, All Ares Contributors
 *All rights reserved.
 *
 *Redistribution and use in source and binary forms, with or without
 *modification, are permitted provided that the following conditions are met:
 *1. Redistributions of source code must retain the above copyright
 *   notice, this list of conditions and the following disclaimer.
 *2. Redistributions in binary form must reproduce the above copyright
 *   notice, this list of conditions and the following disclaimer in the
 *   documentation and/or other materials provided with the distribution.
 *3. All advertising materials mentioning features or use of this software
 *   must display the following acknowledgement:
 *   This product includes software developed by the Ares Contributors.
 *4. Neither the name of Ares nor the
 *   names of its contributors may be used to endorse or promote products
 *   derived from this software without specific prior written permission.
 *
 *THIS SOFTWARE IS PROVIDED BY ITS CONTRIBUTORS ''AS IS'' AND ANY
 *EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 *WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 *DISCLAIMED. IN NO EVENT SHALL THE ARES CONTRIBUTORS BE LIABLE FOR ANY
 *DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 *(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 *LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 *ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 *(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 *SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/
#pragma once
#include "phobos_rule_views.h"
#include "type_values.h"
#include <algorithm>
#include <cfloat>
#include <cerrno>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <xmmintrin.h>

namespace PhobosShield {
namespace Text = PhobosRules::Text;
inline bool ShieldBool(std::string_view value,int32_t& out) {
    if (value.empty()) return false;
    switch (std::toupper(static_cast<unsigned char>(value.front()))) {
    case '1': case 'T': case 'Y': out=1; return true;
    case '0': case 'F': case 'N': out=0; return true;
    default: return false;
    }
}
// The host supplies a bounded, NUL-terminated entry. Integer elements
// within a list end at a comma, also a terminator for %d and %x.
inline bool ShieldInt(std::string_view value,int32_t& out) {
    if (value.empty()) return false;
    const char* format=value.front()=='$' ? "$%d" :
        std::tolower(static_cast<unsigned char>(value.back()))=='h' ? "%xh" : "%d";
    int buffer=0;
    if (sscanf_s(value.data(),format,&buffer)!=1) return false;
    out=buffer;
    return true;
}

// Keep the host-provided layer order and truncation checks. Older wire
// prefixes retain PhobosRules' boolean and integer grammar.
struct Rules : PhobosRules::Rules {
    bool mix;
    Rules(const YR_SidebarConfigV2& cfg,const char* id,bool full=true)
        : PhobosRules::Rules{cfg,id},mix(full) {}
    int flag(const char* key,int fallback) const {
        if (!mix) return PhobosRules::Rules::flag(key,fallback);
        YRpp::Ini::Read(ini,section,key,YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v){return ShieldBool(v,fallback);});
        return fallback;
    }
    int number(const char* key,int fallback,int lo,int hi) const {
        if (!mix) return PhobosRules::Rules::number(key,fallback,lo,hi);
        YRpp::Ini::Read(ini,section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
            int n;
            if (!ShieldInt(v,n) || n<lo || n>hi) return false;
            fallback=n;
            return true;
        });
        return fallback;
    }
};
inline bool IsDefault(std::string_view s) {
    return Text::detail::EqualIgnoreCase(s,"<default>");
}
inline bool IsBlank(std::string_view s) {
    return Text::detail::EqualIgnoreCase(s,"none") || Text::detail::EqualIgnoreCase(s,"<none>");
}

// Nullable<T>::Read in Mix resets both the value and the 'set' bit. An
// explicit zero is a value. Invalid upper layers retain the previous layer.
template<class T,class Parse>
inline T Nullable(const Rules& r,const char* key,T fallback,Parse parse,int32_t* present=nullptr) {
    T value=fallback;
    int32_t set=0;
    YRpp::Ini::Read(r.ini,r.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view token) {
        if (IsDefault(token) || IsBlank(token)) {
            value=fallback;
            set=0;
            return true;
        }
        T staged{};
        if (!parse(token,staged)) return false;
        value=staged;
        set=1;
        return true;
    });
    if (present) *present=set;
    return value;
}

// Mix Parser<double> promotes a float, including a separate binary32
// multiply for percent tokens. Only the conversion uses the old extension's
// round-to-nearest. Never change the rounding of a host callback or a tick.
inline bool ShieldReal(std::string_view token,double& out) {
    if (token.empty()) return false;
    errno=0;
    char* end=nullptr;
    const double parsed=std::strtod(token.data(),&end);
    if (end==token.data() || errno==ERANGE || !std::isfinite(parsed) || std::abs(parsed)>FLT_MAX)
        return false;
    const bool percentage=token.find('%')!=token.npos;
    const unsigned saved=_mm_getcsr();
    if (saved&_MM_ROUND_MASK) _mm_setcsr(saved&~_MM_ROUND_MASK);
    const auto value=_mm_cvtsd_ss(_mm_setzero_ps(),_mm_set_sd(parsed));
    out=_mm_cvtss_f32(percentage ? _mm_mul_ss(value,_mm_set_ss(.01f)) : value);
    if (saved&_MM_ROUND_MASK) _mm_setcsr(saved);
    return true;
}
inline double Real(const Rules& r,const char* key,double fallback) {
    YRpp::Ini::Read<80>(r.ini,r.section,key,YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view v){return ShieldReal(v,fallback);});
    return fallback;
}
inline int Frames(double minutes) {
    // A tiny negative rate can truncate to zero *before* the warhead's
    // rate >= 0 inheritance test in SetSelfHealing and SetRespawn.
    if (minutes<=-1.) return -1;
    return minutes>=double(INT32_MAX)/900. ? INT32_MAX : (std::max)(-1,int(minutes*900.));
}
// ShieldClass::GetPercentageAmount. Only the short wire contract limits
// a fixed amount to Strength. The full amount is assigned as-is on respawn.
inline int Points(double amount,int maximum,bool full) {
    if (amount>=-1. && amount<=1.) return int(std::round(amount*maximum));
    const double value=std::trunc(amount);
    return full ? int(std::clamp(value,double(INT32_MIN),double(INT32_MAX))) :
        int(std::clamp(value,-double(maximum),double(maximum)));
}

// Keep a single reader for the signed, legacy and full wire views.
inline void ReadRecovery(const Rules& r,YR_ShieldRuleV1& rule,PH_ShieldClockV1& heal,PH_ShieldClockV1& respawn,bool full) {
    // Published shorter views predate the Mix service. Preserve their
    // binary64 rate and saturation contract for existing hosts.
    const auto parse=full ? ShieldReal : Text::ParseReal;
    const auto rate=[&](const char* key) {
        return (std::max)(0,Frames(full ? Real(r,key,0.) : r.real(key,0.,-DBL_MAX,DBL_MAX)));
    };
    // The type's amount is Valueable, not the warhead's Nullable. The rate
    // is assigned only when that INI layer has supplied a number.
    auto amount=[&](const char* key,PH_ShieldClockV1& clock) {
        clock.has_amount=YRpp::Ini::Read(r.ini,r.section,key,YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view value){return parse(value,clock.amount);})==YRpp::Ini::Result::Applied;
    };
    amount("SelfHealing",heal);
    heal.rate=rate("SelfHealing.Rate");
    heal.restart=r.flag("SelfHealing.RestartInCombat",1);
    heal.delay=r.number("SelfHealing.RestartInCombatDelay",0,0,INT32_MAX);
    amount("Respawn",respawn);
    respawn.rate=rate("Respawn.Rate");
    respawn.restart=r.flag("Respawn.RestartInCombat",1);
    respawn.delay=r.number("Respawn.RestartInCombatDelay",0,0,INT32_MAX);
    rule.heal=Points(heal.amount,rule.maximum,full);
    rule.respawn=(std::max)(0,Points(respawn.amount,rule.maximum,full));
    rule.interval=heal.rate;
    rule.delay=respawn.rate;
    rule.restart=heal.restart;
}

inline void ReadOverride(const Rules& r,bool heal,PH_ShieldClockV1& clock) {
    clock.duration=r.number(heal?"Shield.SelfHealing.Duration":"Shield.Respawn.Duration",0,0,INT32_MAX);
    clock.reset=r.flag(heal?"Shield.SelfHealing.RestartTimer":"Shield.Respawn.RestartTimer",0);
    clock.rate=clock.restart=clock.delay=-1;
    if (!clock.duration) return;
    clock.amount=Nullable(r,heal?"Shield.SelfHealing.Amount":"Shield.Respawn.Amount",0.,ShieldReal,&clock.has_amount);
    clock.rate=Frames(Real(r,heal?"Shield.SelfHealing.Rate":"Shield.Respawn.Rate",-1.));
    clock.restart=Nullable(r,heal?"Shield.SelfHealing.RestartInCombat":"Shield.Respawn.RestartInCombat",-1,ShieldBool);
    clock.delay=r.number(heal?"Shield.SelfHealing.RestartInCombatDelay":"Shield.Respawn.RestartInCombatDelay",-1,INT32_MIN,INT32_MAX);
    if (clock.delay<0) clock.delay=-1;
}
}
