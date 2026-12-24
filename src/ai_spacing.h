// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include <algorithm>
#include <climits>

namespace PhobosAI {
struct Spacing {
    struct Footprint {int x,y,w,h;};
    enum class Site { Native, Reject, Emergency };
    // A007. One same-identity neighbour supplied by a spatial query.
    // A probe never spends a wave exemption. Only actual placement can.
    static Site compare(Footprint a,Footprint b,double cells,bool underAttack,bool spent) noexcept {
        if (!(cells>0.) || !std::isfinite(cells) || a.w<=0 || a.h<=0 || b.w<=0 || b.h<=0)
            return Site::Native;
        const double dx=(std::max)({0.,double(b.x)-a.x-a.w,double(a.x)-b.x-b.w});
        const double dy=(std::max)({0.,double(b.y)-a.y-a.h,double(a.y)-b.y-b.h});
        if (dx*dx+dy*dy>=cells*cells) return Site::Native;
        return underAttack && !spent ? Site::Emergency:Site::Reject;
    }
    bool reactive{};
    int quiet=300,reserve=2000,predict=120;
    double lookAhead=20.;
    void bind(const PhobosRules::Rules& ai) {
        reactive=ai.flag("AI.ReactiveDefense",0)!=0;
        quiet=(std::max)(1,ai.number("AI.ReactiveDefense.QuietDelay",300,INT_MIN,INT_MAX));
        reserve=(std::max)(0,ai.number("AI.ReactiveDefense.ReserveMoney",2000,INT_MIN,INT_MAX));
        predict=std::clamp(ai.number("AI.ReactiveDefense.PredictFrames",120,INT_MIN,INT_MAX),0,600);
        lookAhead=std::clamp(ai.real("AI.ReactiveDefense.LookAhead",20.,-1.e308,1.e308),1.,64.);
    }
    bool funds(int balance,int cost,bool power,bool underAttack) const noexcept {
        return reactive && power && cost>=0 && balance>=cost && (underAttack || balance-cost>=reserve);
    }
    bool release(int frame,int lastThreat,bool pending) const noexcept {
        return !pending && lastThreat>=0 && frame>=lastThreat && frame-lastThreat>=quiet;
    }
};
}
