// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include <map>
#include <algorithm>
#include <cstdio>
namespace PhobosVisual {
// ART has no key enumeration. Probe contiguous keyframe pairs at bind,
// capped at 256. Separate ordered indices avoid re-sorting or allocating
// when actual resource length becomes available at draw time.
struct AlphaTrack {
    std::map<double,int> relative,absolute;
    bool linear{};
    bool empty() const {return relative.empty() && absolute.empty();}
    void bind(const PhobosRules::Rules& r,const char* base) {
        using namespace PhobosRules;
        char key[96]{};
        const auto read=[&](auto parse) {
            return YRpp::Ini::Read<80>(r.ini,r.section,key,YR_INI_ART,YR_INI_ART,parse);
        };
        for (int i=0;i<=256;++i) {
            sprintf_s(key,"%s.Keyframe%d.Value",base,i);
            int v{};
            const auto ok=read([&](auto text){return Text::ParseInt(text,v) && unsigned(v)<=75 && !(v%25);});
            if (ok==Result::Missing) break;
            if (ok!=Result::Applied || i==256) {*this={};return;}
            sprintf_s(key,"%s.Keyframe%d.Absolute",base,i);
            int frame{};
            const auto abs=read([&](auto text){return Text::ParseInt(text,frame) && frame>=0;});
            if (abs==Result::Applied) {
                if (!absolute.emplace(frame,v).second) {*this={};return;}
            } else {
                double pct{};
                sprintf_s(key,"%s.Keyframe%d.Percentage",base,i);
                if (abs!=Result::Missing || read([&](auto text){return Text::ParseReal(text,pct) && pct>=0.;})!=Result::Applied ||
                    !relative.emplace(pct,v).second) {*this={};return;}
            }
        }
        if (!empty()) {
            char mode[24]{};
            sprintf_s(key,"%s.Interpolation",base);
            linear=r.text(key,mode,YR_INI_ART,YR_INI_ART)==Result::Applied && !_stricmp(mode,"linear");
        }
    }
    int at(int frame,int length,int fallback) const {
        if (empty() || length<=0 || unsigned(frame)>=unsigned(length)) return fallback;
        const double t=double(frame)/length;
        double lo=-1.,hi=-1.,leftFrame=-1.,rightFrame=-1.;
        int a{},b{};
        const auto merge=[&](const auto& rows,double scale) {
            auto it=rows.upper_bound(scale==1. ? t : double(frame));
            if (it!=rows.end()) {
                const double pos=it->first/scale;
                if (pos==hi) return false;
                if (hi<0. || pos<hi) {
                    hi=pos;b=it->second;
                    if (scale>1.) rightFrame=it->first;
                }
            }
            if (it!=rows.begin()) {
                --it;
                const double pos=it->first/scale;
                if (pos==lo) return false;
                if (pos>lo) {
                    lo=pos;a=it->second;
                    if (scale>1.) leftFrame=it->first;
                }
            }
            return true;
        };
        if (!merge(relative,1.) || !merge(absolute,double(length))) return fallback;
        if (lo<0.) return 1;
        if (linear && hi>lo && t>lo) {
            // Absolute keys are merged last. Their integral frame numbers and
            // 0..75 weights fit exactly in double even for INT_MAX frames.
            // Normalizing first can put an exact 25% cut one band too low.
            if (leftFrame>=0. && rightFrame>=0.) {
                const double weighted=(rightFrame-frame)*a+(frame-leftFrame)*b;
                return 1+int(weighted/((rightFrame-leftFrame)*25.));
            }
            a=int(a+(b-a)*((t-lo)/(hi-lo)));
        }
        return 1+std::clamp(a/25,0,3);
    }
};
}
