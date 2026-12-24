// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_b3_plans.h"
#include "yrpp_ini.hpp"
#include "phase3_rule_text.h"
#include <cstdio>
#include <map>
#include <string>

#include "type_values.h"
namespace {
using namespace PhobosRules::Text;
using PhobosRules::Rules;
using YRpp::Ini::Result;

#include "auto_death.inc"

// Mix TechnoType/Body.cpp 1888-1961. The short pair and individual axes
// have different limits. The engine owns occupancy, terrain and collision.
bool Hull(const Rules& c,YR_HullPlanV1& p) {
    if (Rules{c.ini,"Phobos"}.flag("MultiCell.Disabled",0)) return true;
    p.length=p.width=1;
    auto pair=YRpp::Ini::Read<80>(c.ini,c.section,"Foundation",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view v) {
            int l{},w{};
            const auto sep=v.find_first_of("xX,");
            if (sep==v.npos || !ParseInt(v.substr(0,sep),l) || !ParseInt(v.substr(sep+1),w) ||
                l<1 || l>15 || w<1 || w>15) return false;
            p.length=l;
            p.width=w;
            return true;
        });
    if (pair==Result::Invalid) return false;
    p.length=c.number("Foundation.Length",p.length,INT32_MIN,INT32_MAX);
    p.width=c.number("Foundation.Width",p.width,INT32_MIN,INT32_MAX);
    if (p.length<1 || p.width<1 || p.length>64 || p.width>64) return false;
    if (p.length*p.width==1) return true;
    p.enabled=1;
    p.rotates=c.flag("Foundation.Rotates",1);
    p.assist=c.flag("Foundation.TurnAssist",1);
    p.crush=c.flag("Foundation.Crush",1);
    p.per_cell=c.flag("Foundation.PerCellDamage",0);
    p.hit_all=c.flag("Foundation.HitAllCells",0);
    p.climb=c.number("Foundation.MaxClimb",1,0,15);
    p.arc=c.number("Foundation.FireArc",0,0,360);
    p.forward=c.real("Foundation.PivotForward",0,-64,64);
    p.lateral=c.real("Foundation.PivotLateral",0,-64,64);
    char raster[32]{};
    c.text("Foundation.Raster",raster);
    p.lattice=!_stricmp(raster,"lattice");
    return true;
}

bool Drive(const Rules& c,YR_DrivePlanV1& p) {
    char id[96]{};
    if (c.text("Locomotor",id)==Result::Invalid) return false;
    if (_stricmp(id,"AdvancedDrive") && _stricmp(id,"{4A582751-9839-11D1-B709-00A024DDAFD1}"))
        return true;
    p.enabled=1;
    p.reverse=c.flag("AdvancedDrive.Reverse",1);
    p.face=c.flag("AdvancedDrive.Reverse.FaceTarget",1);
    p.range=int(c.real("AdvancedDrive.Reverse.FaceTargetRange",16,0,512)*256);
    p.minimum=int(c.real("AdvancedDrive.Reverse.MinimumDistance",2.5,0,512)*256);
    p.duration=c.number("AdvancedDrive.Reverse.RetreatDuration",150,0,1000000);
    p.ratio=c.real("AdvancedDrive.Reverse.Speed",0.85,0,4);
    p.hover=c.flag("AdvancedDrive.Hover",0);
    p.sink=c.flag("AdvancedDrive.Hover.Sink",1);
    p.spin=c.flag("AdvancedDrive.Hover.Spin",1);
    p.tilt=c.flag("AdvancedDrive.Hover.Tilt",1);
    p.height=c.number("AdvancedDrive.Hover.Height",-1,-1,2048);
    p.damp=c.real("AdvancedDrive.Hover.Dampen",-1,0,1);
    p.bob=c.real("AdvancedDrive.Hover.Bob",-1,0,120);
    return true;
}

bool Flight(const Rules& c,YR_FlightPlanV1& p) {
    const Rules global{c.ini,"General"};
    const auto key="ExtendedAircraftMissions";
    const auto damage="ExtendedAircraftMissions.UnlandDamage";
    p.extended=c.flag(key,global.flag(key,0));
    p.smooth=c.flag("ExtendedAircraftMissions.SmoothMoving",p.extended);
    p.descend=c.flag("ExtendedAircraftMissions.EarlyDescend",p.extended);
    p.rear=c.flag("ExtendedAircraftMissions.RearApproach",p.extended);
    p.scramble=c.flag("ExtendedAircraftMissions.FastScramble",p.extended);
    p.damage=c.number(damage,global.number(damage,-1,-1,INT32_MAX),-1,INT32_MAX);
    return true;
}

bool Deck(const Rules& c,YR_DeckPlanV1& p) {
    if (!c.flag("AircraftCarrier",0)) return true;
    int count=c.number("NumberOfDocks",0,INT32_MIN,INT32_MAX);
    if (count<0 || count>64) return false;
    p.count=count;
    p.attached=c.flag("AircraftCarrier.Attached",1);
    p.strict=c.flag("AircraftCarrier.DockStricted",1);
    p.restore=c.flag("AircraftCarrier.AllowRestore",1);
    p.interval=c.number("AircraftCarrier.Restore",450,1,1000000);
    p.radius=c.number("AircraftCarrier.DockRadius",0,0,512)*256;
    char mode[32]{};
    c.text("AircraftCarrier.TakeOff",mode);
    p.runway=!_stricmp(mode,"runway");
    p.taxi=int(c.real("AircraftCarrier.RunwayTaxiSpeed",6,1,4096));
    p.wait=c.number("AircraftCarrier.RunwayTakeoffDelay",45,0,1000000);
    p.approach=c.number("AircraftCarrier.RunwayApproachDistance",4096,0,65536);
    p.descend=c.number("AircraftCarrier.RunwayDescentDistance",4096,1,65536);
    p.turn=c.number("AircraftCarrier.RunwayTurnRate",512,1,32768);
    p.accel=int(c.real("AircraftCarrier.TakeoffAcceleration",2,1,1024));
    p.initial=c.number("AircraftCarrier.TakeoffInitialSpeed",0,0,4096);
    p.brake=int(c.real("AircraftCarrier.LandingDeceleration",2,1,1024));
    return true;
}

std::string_view Next(std::string_view& list) {
    constexpr char sep[]=", \t\r\n";
    const auto start=list.find_first_not_of(sep);
    if (start==list.npos) return {};
    list.remove_prefix(start);
    const auto word=list.substr(0,list.find_first_of(sep));
    list.remove_prefix(word.size());
    return word;
}
bool Bay(const Rules& c,int index,YR_BayPlanV1& p) {
    if (unsigned(index)>=64 || index>=c.number("NumberOfDocks",0,0,64) || !c.flag("AircraftCarrier",0)) return false;
    char key[48];
    sprintf_s(key,"AircraftDockingDir%d",index);
    p.facing=c.number(key,c.number("AircraftDockingDir",0,0,255),0,255);
    char ids[4096]{},counts[512]{};
    if (c.text("AircraftCarrier.Payloads",ids)==Result::Invalid ||
        c.text("AircraftCarrier.PayloadsNum",counts)==Result::Invalid) return false;
    std::string_view names=ids,amounts=counts;
    // Only at bind time. Consume at most one positive run per earlier bay.
    // Never keep an INI pointer, allocate an expanded list or walk units.
    while (index>=0) {
        const auto name=Next(names);
        if (name.empty()) break;
        const auto count=Next(amounts);
        int n=1;
        if (!count.empty() && (!ParseInt(count,n) || n<=0)) return false;
        if (index<n) return ParseName(name,p.aircraft);
        index-=n;
    }
    return true;
}

// AttachmentTypeClass and TechnoTypeExt. The API supplies one borrowed
// type at a time. Resolve the declared order exactly, including duplicates.
bool EmptyPart(std::string_view name) noexcept {
    using PhobosRules::Text::detail::EqualIgnoreCase;
    return EqualIgnoreCase(name,"none") || EqualIgnoreCase(name,"<none>");
}
bool Parts(const Rules& c,YR_PartsPlanV1& p) {
    const Rules defaults{c.ini,"General"};
    constexpr auto high="AttachmentTopLayerMinHeight";
    constexpr auto low="AttachmentUndergroundLayerMaxHeight";
    p.top=c.number(high,defaults.number(high,500,1,32767),1,32767);
    p.below=c.number(low,defaults.number(low,-256,-32768,0),-32768,0);
    char ids[4096]{};
    if (c.text("AttachmentTypes",ids)==Result::Invalid) return false;
    std::string_view names=ids;
    for (;;) {
        const auto name=Next(names);
        if (name.empty()) break;
        if (EmptyPart(name)) continue;
        if (++p.count>64) return false;
    }
    return true;
}
bool Part(const Rules& parent,int index,YR_PartPlanV1& p) {
    if (unsigned(index)>=64) return false;
    char ids[4096]{};
    if (parent.text("AttachmentTypes",ids)!=Result::Applied) return false;
    std::string_view names=ids;
    // Each PART request may arrive independently. Skip the same empty
    // entries as PARTS without retaining the caller's view between calls.
    char section[128]{};
    for (;;) {
        const auto name=Next(names);
        if (name.empty()) return false;
        if (EmptyPart(name)) continue;
        if (index) {--index;continue;}
        if (!ParseName(name,section)) return false;
        break;
    }
    const Rules c{parent.ini,section};
    if (c.text("TechnoType",p.type)!=Result::Applied || EmptyPart(p.type) ||
        !_stricmp(p.type,parent.section)) return false;
    std::array<int32_t,3> xyz{};
    const auto flh=YRpp::Ini::Read<128>(c.ini,section,"FLH",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view token){return YRpp::Ini::Integers(token,xyz);});
    if (flh==Result::Invalid || xyz[0]<-32767 || xyz[0]>32767 || xyz[1]<-32767 ||
        xyz[1]>32767 || xyz[2]<-32767 || xyz[2]>32767) return false;
    p.forward=xyz[0]; p.left=xyz[1]; p.height=xyz[2];
    p.rotation=c.number("RotationAdjust",0,-65535,65535);
    p.delay=c.number("RespawnDelay",-1,-1,10000000);
    p.initial=c.flag("RespawnAtCreation",1);
    p.turret=c.flag("IsOnTurret",0);
    p.owner=c.flag("InheritOwner",1);
    p.target=c.flag("InheritTarget",0);
    p.force=c.flag("InheritTarget.Force",0);
    p.experience=c.flag("InheritExperience",0);
    p.effects=c.flag("InheritStateEffects",1);
    p.destroy=c.flag("InheritDestruction",1);
    p.layer=c.flag("InheritHeightStatus",1);
    p.occupies=c.flag("OccupiesCell",1);
    p.targetable=c.flag("Targetable",0);
    p.transparent=c.flag("TransparentToMouse",0);
    p.low=c.flag("LowSelectionPriority",1);
    p.commands=c.flag("InheritCommands",1);
    p.stop=c.flag("InheritCommands.StopCommand",1);
    p.deploy=c.flag("InheritCommands.DeployCommand",1);
    char sort[32]{};
    if (c.text("YSortPosition",sort)==Result::Invalid) return false;
    p.sort=!_stricmp(sort,"OverParent") ? 1 : !_stricmp(sort,"UnderParent") ? -1 : 0;
    return c.text("DestructionWeapon.Child",p.on_child)!=Result::Invalid &&
        c.text("DestructionWeapon.Parent",p.on_parent)!=Result::Invalid &&
        c.text("ParentDestructionMission",p.destroy_mission)!=Result::Invalid &&
        c.text("ParentDetachmentMission",p.detach_mission)!=Result::Invalid;
}

template<class T,class F>
int Reply(void* output,uint32_t bytes,F fill) {
    if (bytes<sizeof(T)) return 0;
    uint32_t extent{};
    std::memcpy(&extent,output,sizeof(extent));
    if (extent<sizeof(T)) return 0;
    T value{sizeof(T)};
    if (!fill(value)) return 0;
    std::memcpy(output,&value,sizeof(T));
    return 1;
}
int32_t __cdecl Bind(const YR_UnitBindV1* in,void* out,uint32_t bytes) noexcept {
    if (in && in->struct_size>=sizeof(*in) && in->operation==YR_PLAN_DEATH &&
        !in->config && !in->type && !in->index && !out && !bytes) {
        AutoDeath::types.clear();
        return 1;
    }
    if (!in || in->struct_size<sizeof(*in) || !in->config || !in->config->read ||
        !in->type || !*in->type || !out) return 0;
    const Rules c{*in->config,in->type};
    switch (in->operation) {
    case YR_PLAN_DEATH:
        if (in->index) return 0;
        try { return Reply<YR_DeathPlanV1>(out,bytes,[&](auto& p){return AutoDeath::configure(c,p);}); }
        catch (...) { return 0; }
    case YR_PLAN_HULL: return Reply<YR_HullPlanV1>(out,bytes,[&](auto& p){return Hull(c,p);});
    case YR_PLAN_DRIVE: return Reply<YR_DrivePlanV1>(out,bytes,[&](auto& p){return Drive(c,p);});
    case YR_PLAN_FLIGHT: return Reply<YR_FlightPlanV1>(out,bytes,[&](auto& p){return Flight(c,p);});
    case YR_PLAN_DECK: return Reply<YR_DeckPlanV1>(out,bytes,[&](auto& p){return Deck(c,p);});
    case YR_PLAN_BAY: return Reply<YR_BayPlanV1>(out,bytes,[&](auto& p){return Bay(c,in->index,p);});
    case YR_PLAN_PARTS: return Reply<YR_PartsPlanV1>(out,bytes,[&](auto& p){return Parts(c,p);});
    case YR_PLAN_PART: return Reply<YR_PartPlanV1>(out,bytes,[&](auto& p){return Part(c,in->index,p);});
    case YR_PLAN_RETURN:
        if (unsigned(in->index)>15) return 0;
        return Reply<YR_ReturnPlanV1>(out,bytes,[&](auto& p){
            // The host calls once per current INI layer, passing the
            // previously applied flags. Never poll another layer here.
            auto flag=[&](const char* key,unsigned bit,uint32_t& value) {
                value=(unsigned(in->index)>>bit)&1u;
                return YRpp::Ini::Read<80>(c.ini,c.section,key,YR_INI_RULES,YR_INI_RULES,
                    [&](std::string_view v){return YRpp::Ini::Boolean(v,value);})!=Result::Invalid;
            };
            return flag("UnlimboDetonate",0,p.enabled) &&
                flag("UnlimboDetonate.ForceLocation",1,p.exact) &&
                flag("UnlimboDetonate.KeepTarget",2,p.keep_target) &&
                flag("UnlimboDetonate.KeepSelected",3,p.keep_selected);
        });
    case YR_PLAN_MULTI_WEAPON:
        if (unsigned(in->index)>1) return 0;
        return Reply<YR_UnitSwitchV1>(out,bytes,[&](auto& p){
            p.enabled=in->index;
            return YRpp::Ini::Read<80>(c.ini,c.section,"MultiWeapon",YR_INI_RULES,YR_INI_RULES,
                [&](std::string_view v){return YRpp::Ini::Boolean(v,p.enabled);})!=Result::Invalid;
        });
    case YR_PLAN_IMAGE_SWAP:
        if (unsigned(in->index)>1 || _stricmp(in->type,"General")) return 0;
        return Reply<YR_UnitSwitchV1>(out,bytes,[&](auto& p){
            p.enabled=in->index;
            return YRpp::Ini::Read<80>(c.ini,c.section,"ArtImageSwap",YR_INI_RULES,YR_INI_RULES,
                [&](std::string_view v){return YRpp::Ini::Boolean(v,p.enabled);})!=Result::Invalid;
        });
    case YR_PLAN_IMAGE_NAME:
        return Reply<YR_ImagePlanV1>(out,bytes,[&](auto& p){
            if (c.text("Image",p.name,YR_INI_ART,YR_INI_ART)==Result::Invalid ||
                std::strlen(p.name)>24 || std::strpbrk(p.name,"./\\:*?\"<>|\r\n\t")) return false;
            if (!_stricmp(p.name,c.section)) p.name[0]=0;
            return true;
        });
    default: return 0;
    }
}
int32_t __cdecl Decide(const YR_UnitFactsV1* in,YR_UnitChoiceV1* out) noexcept {
    if (!in || in->struct_size<sizeof(*in) || !out || out->struct_size<sizeof(*out)) return 0;
    if (in->operation==YR_DECIDE_DEATH || in->operation==YR_DECIDE_OWNER)
        return AutoDeath::decide(*in,*out);
    if (in->operation==YR_DECIDE_AIM) {
        const auto& f=in->data.choice;
        if (unsigned(f.a)>32768 || f.b<1 || f.b>360) return 0;
        out->value=720*f.a<=65536*f.b;
        return 1;
    }
    if (in->operation!=YR_DECIDE_REVERSE) return 0;
    const auto& f=in->data.choice;
    if (unsigned(f.a)>32768 || unsigned(f.b|f.c)>1 || !(f.b || f.c)) return 0;
    // Mix AdvancedDriveLocomotionClass.cpp 1546-1561: forward wins ties.
    out->value=f.a>32768-f.a;
    return 1;
}
}
void PhobosClearDeathRules() noexcept { AutoDeath::types.clear(); }
const YR_UnitOverrideV1* PhobosUnitOverride() noexcept {
    static constexpr YR_UnitOverrideV1 api{sizeof(api),1,Bind,Decide};
    return &api;
}
