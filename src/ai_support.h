// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include <algorithm>
#include <climits>

namespace PhobosAI {
// X157/X158. Positions are world leptons. The order retains its original
// protection point and start position even if a later incident moves.
struct Support {
    struct Point {int x,y;};
    int radius=20,naval=64,chase=12,seaChase=64,quiet=180,duration=600,responders=4;
    bool enabled{},deploy{};
    void bind(const PhobosRules::Rules& ai) {
        const auto read=[&](const char* key,int d,int lo,int hi) {
            return std::clamp(ai.number(key,d,INT_MIN,INT_MAX),lo,hi);
        };
        enabled=ai.flag("AI.System.Support",0)!=0;
        deploy=ai.flag("AI.System.CombatDeploy",0)!=0;
        radius=read("AI.System.Support.Radius",20,4,32);
        naval=read("AI.System.Support.NavalRadius",64,8,128);
        chase=read("AI.System.Support.ChaseRadius",12,2,32);
        seaChase=read("AI.System.Support.NavalChaseRadius",64,8,128);
        quiet=read("AI.System.Support.QuietFrames",180,30,900);
        duration=read("AI.System.Support.MaxDuration",600,60,1800);
        responders=read("AI.System.Support.Responders",4,1,8);
    }
    static double dist(Point a,Point b) noexcept {
        const double x=double(a.x)-b.x,y=double(a.y)-b.y;
        return x*x+y*y;
    }
    static double limit(int cells) noexcept {const double d=256.*cells;return d*d;}
    struct Incident {
        Point protect,attacker;
        int frame,lastDamage;
        bool active,hostile,visible,victimAlive,victimOurs,sea,discoveredSea,crossDomain;
    };
    bool threat(const Incident& i) const noexcept {
        return enabled && i.active && i.hostile && i.visible && i.lastDamage>=0 &&
            i.frame>=i.lastDamage && i.frame-i.lastDamage<=quiet &&
            (i.sea ? ((!i.victimAlive || i.victimOurs) && i.discoveredSea)
                   : (i.victimAlive && i.victimOurs && i.crossDomain)) &&
            dist(i.protect,i.attacker)<=limit(i.sea ? naval:radius);
    }
    bool offer(const Incident& i,int assigned,bool ready,bool inRange) const noexcept {
        return ready && assigned>=0 && assigned<responders && threat(i) &&
            (inRange || dist(i.protect,i.attacker)<=limit(i.sea ? seaChase:chase));
    }
    enum class Action { Continue, Release, Restore, Return, AirControl };
    struct Order {
        Point protect,home,unit,target;
        int now,started;
        bool active,sameTask,liveTarget,inRange,sea,air;
    };
    Action review(const Order& o,bool stillThreat) const noexcept {
        if (!enabled || !o.active || !o.sameTask || o.started<0 || o.now<o.started)
            return Action::Release;
        const auto radius2=limit(o.sea ? seaChase:chase);
        if (!o.liveTarget || (!o.inRange && dist(o.protect,o.target)>radius2) ||
            dist(o.protect,o.unit)>(std::max)(radius2,dist(o.protect,o.home))+limit(2))
            return o.air ? Action::AirControl:Action::Return;
        if (!stillThreat || o.now-o.started>=duration) return Action::Restore;
        return Action::Continue;
    }
    static bool returnDone(int frame,int since,Point unit,Point home,bool sent) noexcept {
        return since>=0 && frame>=since && (frame-since>=600 || (sent && dist(unit,home)<=limit(3)));
    }
    struct Deploy {
        bool active,optedIn,idle,deployFire,areaFire,weaponReady,complete,enemy,friendly;
        int radiation;
        double spread;
    };
    bool canDeploy(const Deploy& d) const noexcept {
        return deploy && d.active && d.optedIn && d.idle && d.deployFire && d.areaFire &&
            d.weaponReady && d.radiation>0 && d.spread>=0 && d.spread<=32 &&
            d.complete && d.enemy && !d.friendly;
    }
};
}
