// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "type_values.h"
#include "yrpp_b_api.h"
#include <algorithm>
#include <climits>
#include <unordered_map>
#include <unordered_set>

namespace PhobosSimulation {
struct ProjectileRules {
    struct Spread {
        int low=-1,high=-1,rangeLow=-1,rangeHigh=-1;
        int lowNear=-1,lowFar=-1,highNear=-1,highFar=-1;
        int chance=100;
        bool interpolate{},flak{};
        bool read(const PhobosRules::Rules& c) {
            using namespace PhobosRules;
            flak=c.flag("FlakScatter",0)!=0;
            interpolate=c.flag("BallisticScatter.IncreaseByRange",0)!=0;
            bool configured=interpolate;
            auto field=[&](const char* key,int& result) {
                const auto status=YRpp::Ini::Read<80>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
                    [&](std::string_view v) {
                        double d{};
                        if (!Text::ParseReal(v,d) || !(d>=0. && d<8388607.)) return false;
                        result=int(d*256.);return true;
                    });
                configured|=status==Result::Applied;
                return status!=Result::Invalid;
            };
            const auto status=YRpp::Ini::Read<80>(c.ini,c.section,"BallisticScatter.Chance",YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view v) {
                    double d{};
                    if (!Text::ParseReal(v,d) || !(d>=0. && d<=1.)) return false;
                    chance=int(d*100.);return true;
                });
            configured|=status==Result::Applied;
            return status!=Result::Invalid && field("BallisticScatter.Min",low) && field("BallisticScatter.Max",high) &&
                (!interpolate || (field("BallisticScatter.MinRange",rangeLow) && field("BallisticScatter.MaxRange",rangeHigh) &&
                    field("BallisticScatter.Min.InMinRange",lowNear) && field("BallisticScatter.Min.InMaxRange",lowFar) &&
                    field("BallisticScatter.Max.InMinRange",highNear) && field("BallisticScatter.Max.InMaxRange",highFar))) &&
                (configured || flak);
        }
        bool decide(const YR_BEventV1& e,YR_BReplyV1& out) const {
            const auto& d=e.data.dispersion;
            if (d.weapon<0 || d.default_radius<0 || !(d.distance>=0.f && d.distance<float(INT_MAX))) return false;
            // Mix BulletClass_Unlimbo_FlakScatter and TechnoClass_FireAt
            // have different defaults. Only the invisible route doubles bounds.
            const bool doubled=flak && e.kind==1;
            int a=low<0 ? (doubled ? 0 : d.default_radius/2) : low;
            int b=high<0 ? d.default_radius : high;
            if (interpolate) {
                const int start=rangeLow<0 ? d.minimum : rangeLow,end=rangeHigh<0 ? d.range : rangeHigh;
                const double fraction=start==end ? .5 : std::clamp((double(int(d.distance))-start)/(double(end)-start),0.,1.);
                auto blend=[&](int v,int l,int h) {
                    if (l<0) l=v;
                    if (h<0) h=v;
                    return l+int(fraction*(h-l));
                };
                a=blend(a,lowNear,lowFar);b=blend(b,highNear,highFar);
            } else if (doubled) {
                if (d.range<=0 || a>32767 || b>32767) return false;
                a*=2;b*=2;
            }
            if (a<0 || b<a || b>65535) return false;
            out.value=doubled && !interpolate ? 2 : 1;
            out.dx=a;out.dy=b;out.count=chance;
            return true;
        }
    };
    struct Profile {
        int splitRadius=-1,cellRange=3,airCells=0;
        bool cylindrical{},repeat{},foundation{},ignoreHitBuildings{},obeyShrapnel=true;
        double acceptSelf=.5;
        int gravity=INT_MIN,altitude=-1;
        bool aimWater{},aimLand{},water{},land{},overrideLevel{},invisible{},weaponSplit{},weaponFragment{},remember{},correctPitch{},ground{},building{},anim{},firer{};
        int cluster=-1,depth{};
        double pitchGravity{};
    };
    uint64_t parentFx{},split{},fragment{},effects{},cluster{},beam{},shrapnel{},palette{},scheme{},gravity{},home{},altitude{},pitch{},dispersion{},instant{},ray{},obstacle{},aim{},terminal{},lost{};
    bool immediate{},needPitch{},needAim{},needRay{};
    std::unordered_map<int,int> lifetimes;
    std::unordered_map<int,Profile> profiles;
    std::unordered_map<int,Spread> spreads;
    std::unordered_set<int> lobbers,firingFx,silent,endOnLoss;
    void reset() {
        firingFx.clear();silent.clear();endOnLoss.clear();lifetimes.clear();profiles.clear();spreads.clear();lobbers.clear();immediate=needPitch=needAim=needRay=false;
    }
    void bind(const PhobosRules::Rules& c,const PhobosRules::Rules& general,int ordinal) {
        using namespace PhobosRules;
        Profile p;
        p.invisible=c.flag("Inviso",0)!=0;
        if (aim || ray || obstacle) {
            const int land=c.flag("SubjectToLand",-1);
            const int water=c.flag("SubjectToWater",-1);
            // Either explicit key (including no) replaces only Level's
            // on-ground fallback. A missing or malformed key is unset.
            p.overrideLevel=obstacle && (land>=0 || water>=0);
            p.aimLand=aim && land>0;
            p.aimWater=aim && water>0;
            p.land=land>0 && c.flag("SubjectToLand.Detonate",1);
            p.water=water>0 && c.flag("SubjectToWater.Detonate",1);
            needAim|=p.aimLand || p.aimWater;
            needRay|=ray && (p.land || p.water);
        }
        if (lost && !p.invisible && !c.flag("Synchronize",0)) {
            const double radius=c.real("RetargetRadius",0.,-32767.,32767.);
            // Only branches which must end immediately. A positive radius
            // with time remaining requires the host's ordered candidates.
            if (radius<0. || (radius>0. && !c.number("NoTargetLifeTime",-1,INT_MIN,INT_MAX)))
                endOnLoss.insert(ordinal);
        }
        const int lifetime=c.number("LifeDuration",0,1,INT_MAX);
        if (lifetime>0) lifetimes.emplace(ordinal,lifetime);
        if (cluster) {
            int lo=256,hi=512;
            auto read=[&](const char* key,int& n) {
                return YRpp::Ini::Read<80>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view token){
                    double d{};
                    if (!Text::ParseReal(token,d) || !(d>=0. && d<128.)) return false;
                    n=int(d*256.);return true;
                });
            };
            const auto a=read("ClusterScatter.Min",lo),b=read("ClusterScatter.Max",hi);
            if (lo<=hi && a!=Result::Invalid && b!=Result::Invalid && (a==Result::Applied || b==Result::Applied))
                p.cluster=(hi<<16)|lo;
        }
        if (beam) {
            char image[96]{};
            const auto result=c.text("Image",image);
            if (result!=Result::Invalid)
                YRpp::Ini::Read<48>(c.ini,result==Result::Applied ? image : c.section,"ZAdjust",YR_INI_ART,YR_INI_ART,
                    [&](std::string_view v) {
                        int z{};
                        if (!Text::ParseInt(v,z) || z < -4096 || z>4096) return false;
                        p.depth=z;return true;
                    });
        }
        p.anim=palette && c.flag("AnimPalette",0);
        p.firer=scheme && c.flag("FirersPalette",0);
        if (parentFx && c.flag("AirburstWeapon.UseFiringEffects",
            Rules{c.ini,"CombatDamage"}.flag("AirburstWeapon.UseFiringEffects",0))) firingFx.insert(ordinal);
        if (split) {
            const Rules combat{c.ini,"CombatDamage"};
            p.weaponSplit=c.flag("Splits.UseWeaponTargeting",combat.flag("Splits.UseWeaponTargeting",0))!=0;
            if (c.flag("Splits",0)) {
                p.splitRadius=int(c.real("Splits.TargetingDistance",5.,0.,2048.)*256.);
                p.cylindrical=c.flag("Splits.TargetingDistance.Cylindrical",
                    combat.flag("Splits.TargetingDistance.Cylindrical",0))!=0;
                p.repeat=c.flag("Splits.AllowRepeatTargets",combat.flag("Splits.AllowRepeatTargets",0))!=0;
                p.cellRange=c.number("Splits.TargetCellRange",3,-1,2048);
                p.acceptSelf=c.real("RetargetSelf.Probability",.5,0.,1.);
            } else if (c.flag("Airburst",0) && c.flag("Airburst.UseCluster",combat.flag("Airburst.UseCluster",0))) {
                p.airCells=c.flag("Airburst.RandomClusters",0) ? 2 : 1;
            }
        }
        p.foundation=c.flag("Arcing.ConsiderBuildingFoundation",Rules{c.ini,"CombatDamage"}.flag("Arcing.ConsiderBuildingFoundation",0))!=0;
        p.ignoreHitBuildings=c.flag("Shrapnel.IgnoreHitBuildings",Rules{c.ini,"CombatDamage"}.flag("Shrapnel.IgnoreHitBuildings",0))!=0;
        if (fragment) p.weaponFragment=c.flag("Shrapnel.UseWeaponTargeting",
            Rules{c.ini,"CombatDamage"}.flag("Shrapnel.UseWeaponTargeting",0))!=0;
        if (shrapnel) {
            const Rules combat{c.ini,"CombatDamage"};
            p.obeyShrapnel=c.flag("Shrapnel.ObeyWarheadTriggerConditions",
                combat.flag("Shrapnel.ObeyWarheadTriggerConditions",1))!=0;
            p.ground=c.flag("Shrapnel.AffectsGround",combat.flag("Shrapnel.AffectsGround",0))!=0;
            p.building=c.flag("Shrapnel.AffectsBuildings",combat.flag("Shrapnel.AffectsBuildings",0))!=0;
        }
        if (dispersion) {
            Spread spread;
            if (spread.read(c)) spreads.emplace(ordinal,spread);
        }
        if (c.number("ROT",0,0,INT_MAX)>0) {
            p.altitude=c.number("MissileSafetyAltitude",-1,0,32767);
            p.remember=c.flag("MissileKeepTargetCoord",general.flag("MissileKeepTargetCoord",0))!=0;
        }
        double g=Rules{c.ini,"AudioVisual"}.real("Gravity",3.,-8192.,8192.);
        const auto result=YRpp::Ini::Read<80>(c.ini,c.section,"Gravity",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v){return Text::ParseReal(v,g) && std::abs(g)<=8192.;});
        if (c.flag("Floater",0)) g*=.5;
        if (result==Result::Applied) p.gravity=int(g*1024.);
        if (pitch && result!=Result::Invalid && g>0. && c.flag("Arcing",0) &&
            !c.flag("Arcing.AllowElevationInaccuracy",Rules{c.ini,"CombatDamage"}.flag("Arcing.AllowElevationInaccuracy",1))) {
            p.correctPitch=needPitch=true;p.pitchGravity=g;
        }
        if (!p.obeyShrapnel || p.foundation || p.ignoreHitBuildings || p.overrideLevel || p.aimLand || p.aimWater || p.land || p.water || (obstacle && p.invisible) || p.weaponSplit || p.splitRadius>=0 || p.airCells || p.weaponFragment || p.cluster>=0 || p.depth || p.ground || p.building || p.anim || p.firer || p.remember || p.altitude>=0 || p.gravity!=INT_MIN || p.correctPitch) profiles.emplace(ordinal,p);
    }
};
}
