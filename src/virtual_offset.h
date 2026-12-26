// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "straight_path.h"

namespace PhobosSimulation {
struct VirtualOffset {
    using Point=YR_BPointV1;
    Point create{},attach{};
    bool mirror{},global{};
    int orbit{};
    int facing{}; // 1 body, 2 turret
    static bool xy(Point p) { return p.x || p.y; }
    static bool parse(const PhobosRules::Rules& c,const char* key,Point& v) {
        using namespace PhobosRules;
        return YRpp::Ini::Read<128>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view text) {
                auto component=[&](int& n) {
                    auto comma=text.find(',');
                    if (!Text::ParseInt(text.substr(0,comma),n) || n< -32767 || n>32767) return false;
                    text=comma==text.npos ? std::string_view{} : text.substr(comma+1);
                    return true;
                };
                if (text.empty() || text.back()==',' || !component(v.x) || !component(v.y)) return false;
                return text.empty() || (component(v.z) && text.empty());
            })!=Result::Invalid;
    }
    bool read(const PhobosRules::Rules& c,bool trace) {
        using namespace PhobosRules;
        if (!parse(c,trace ? "Trajectory.Tracing.CreateCoord" : "Trajectory.Engrave.SourceCoord",create) ||
            !parse(c,trace ? "Trajectory.Tracing.AttachCoord" : "Trajectory.Engrave.TargetCoord",attach)) return false;
        mirror=c.flag("Trajectory.MirrorCoord",1)!=0;
        if (!trace) {
            create.z=attach.z=0; // Mix Engrave converts both vectors to Point2D.
        } else if (xy(attach)) {
            char mode[48]{};
            const auto result=c.text("Trajectory.Tracing.TraceMode",mode);
            if (result==Result::Invalid) return false;
            global=!_stricmp(mode,"Global");
            facing=!_stricmp(mode,"Body") ? 1 : !_stricmp(mode,"Turret") ? 2:0;
            orbit=!_stricmp(mode,"RotateCW") ? 1 : !_stricmp(mode,"RotateCCW") ? -1 : 0;
            if (orbit) return true;
            if (!global && !facing && (result==Result::Applied && _stricmp(mode,"Connection"))) return false;
        }
        return true;
    }
    static Point rotate(Point v,Point origin,Point target,bool odd) {
        if (!xy(v)) return v;
        const double angle=std::atan2(double(target.y)-origin.y,double(target.x)-origin.x);
        const double s=std::sin(angle),c=std::cos(angle);
        if (odd) v.y=-v.y;
        return {int(v.x*c+v.y*s),int(v.x*s-v.y*c),v.z};
    }
    static bool add(Point& p,Point delta) {
        const auto x=int64_t(p.x)+delta.x,y=int64_t(p.y)+delta.y,z=int64_t(p.z)+delta.z;
        if (x<0 || y<0 || x>INT_MAX-32767 || y>INT_MAX-32767 || z< -32767 || z>32767) return false;
        p={int(x),int(y),int(z)};return true;
    }
};
}
