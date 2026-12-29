// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include <cmath>
#include <climits>

namespace PhobosSimulation {
// Mix BombardTrajectory::BulletVelocityChange. With a fixed apex and
// integer rise speed, the final rising segment is known at launch. Recover
// its actual endpoint (including per-axis truncation) without replaying ticks.
struct BombardTurn {
    using Point=YR_BPointV1;
    Point end{};
    double x{},y{},z{},tail{};
    int full{};
    bool calculate(Point start,Point middle,int speed) {
        return calculate(start,middle,speed,[](double&,double&,double&){});
    }
    template<class Rotate>
    bool calculate(Point start,Point middle,int speed,Rotate rotate) {
        const double a=double(middle.x)-start.x,b=double(middle.y)-start.y,c=double(middle.z)-start.z;
        const double d=std::sqrt(a*a+b*b+c*c);
        if (d<1. || d>=INT_MAX-1. || c<=0. || speed<2) return false;
        x=a*(speed/d);y=b*(speed/d);z=c*(speed/d);
        // Mix rotates velocity after normalization. The distance budget
        // is still measured against the unrotated waypoint.
        rotate(x,y,z);
        if (!(z>0.) || !std::isfinite(x) || !std::isfinite(y)) return false;
        const int budget=int(d)+1;
        full=budget/speed;
        tail=double(budget%speed)/speed;
        auto axis=[&](int source,double v,int& result) {
            const auto value=source+int64_t(int(v))*full+int(v*tail);
            if (value<INT_MIN || value>INT_MAX) return false;
            result=int(value);return true;
        };
        return axis(start.x,x,end.x) && axis(start.y,y,end.y) && axis(start.z,z,end.z);
    }
    bool rising(Point here,Point start,YR_BReplyV1& out) const {
        const int a=int(x),b=int(y),c=int(z);
        if (!a && !b && !c) return false;
        const int64_t n=a ? (here.x-start.x)/a : b ? (here.y-start.y)/b : (here.z-start.z)/c;
        if (n<0 || n>full || here.x!=start.x+n*a || here.y!=start.y+n*b || here.z!=start.z+n*c)
            return false;
        const double ratio=n==full ? tail : 1.;
        out.vx=x*ratio;out.vy=y*ratio;out.vz=z*ratio;
        out.dx=here.x+int(out.vx);out.dy=here.y+int(out.vy);out.count=uint32_t(here.z+int(out.vz));
        return true;
    }
};
}
