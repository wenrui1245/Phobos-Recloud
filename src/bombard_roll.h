// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <climits>

namespace PhobosSimulation {
// Request the exact sequence used by BombardTrajectory::OnUnlimbo and
// CalculateMiddleCoords. Equal integer bounds advance no scenario RNG.
struct BombardRoll {
    using Point=YR_BPointV1;
    double shift{};
    int minimum{},maximum{};
    bool linear{};
    bool needed() const {return shift!=0. || minimum || maximum || linear;}
    struct Ticket {
        Point muzzle{},target{},middle{};
        YR_BRangeV1 rows[3]{};
        unsigned count{};
        bool accepted{};
        int apex=INT_MIN; // cached before lead and scatter when supported
    };
    bool request(Ticket& t,Point from,Point to,double percent,bool gravity,YR_BReplyV1& out,int cached=-1) const {
        if (cached<0 && linear && shift>0. && percent<=shift && (from.x!=to.x || from.y!=to.y))
            return false; // chosen percent can suppress the sign draw
        t.muzzle=from;t.target=to;
        if (cached>int(200.*shift)) return false;
        t.rows[0]=cached<0 ? YR_BRangeV1{0,int(200.*shift),0}:YR_BRangeV1{cached,cached,0};
        t.count=1;
        if (!gravity) {
            t.rows[t.count++]={minimum,maximum,0};
            if (!linear) t.rows[t.count++]={0,0,1};
            else {
                const double fraction=cached>=0 ? percent-shift+cached/100. : percent;
                const double axis=std::hypot(double(to.x)-from.x,double(to.y)-from.y);
                if ((cached<0 && shift>0. && axis>0.) || axis*std::abs(fraction)>1.e-10)
                    t.rows[t.count++]={0,1,0};
            }
        }
        out.value=YR_B_REQUEST_RANGES;out.count=t.count;out.ranges=t.rows;
        return true;
    }
    bool choose(Ticket& t,const double* values,double percent,double height,bool gravity) const {
        const auto integer=[](double v,YR_BRangeV1 r) {
            return v>=r.low && v<=r.high && v==std::trunc(v);
        };
        if (!values || !integer(values[0],t.rows[0])) return false;
        const double w=(percent-shift)+values[0]/100.;
        const auto from=t.muzzle,to=t.target;
        const double z=t.apex!=INT_MIN ? double(t.apex):height+std::lerp(double(from.z),double(to.z),std::clamp(w,0.,1.));
        if (z< -32767. || z>32767.) return false;
        t.middle={to.x,to.y,int(z)};
        if (gravity) return t.middle.z>to.z;
        if (!integer(values[1],t.rows[1])) return false;
        const double x=(to.x-from.x)*w,y=(to.y-from.y)*w,length=values[1];
        double sx=0.,sy=0.;
        if (!linear) {
            if (!(values[2]>=0. && values[2]<=1.)) return false;
            const double a=values[2]*(2.*std::numbers::pi);
            sx=length*std::cos(a);sy=length*std::sin(a);
        } else if (t.count==3) {
            if (!integer(values[2],t.rows[2])) return false;
            const double norm=std::sqrt(x*x+y*y);
            if (!(norm>0.)) return false;
            sx=y/norm*length;sy=x/norm*length;
            if (values[2]) sx=-sx;else sy=-sy;
        }
        const double mx=from.x+std::trunc(x+sx),my=from.y+std::trunc(y+sy);
        if (mx<0. || my<0. || mx>INT_MAX-32767 || my>INT_MAX-32767) return false;
        t.middle.x=int(mx);t.middle.y=int(my);
        return true;
    }
};
}
