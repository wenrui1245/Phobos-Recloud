// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_b3_plans.h"
static void CheckUnitOverride(const YR_UnitOverrideV1* api) {
    Verify(api && api->struct_size>=sizeof(*api) && api->semantics==1 && api->bind && api->decide,"override ABI");
    YR_SidebarConfigV2 ini{"",nullptr,[](void*,uint32_t layer,const char* section,const char* key,char* buf,uint32_t cap)->int32_t {
        const char* value="";
        if (layer==YR_INI_RULES) {
            if (!strcmp(key,"AttachmentTypes")) value="TURRET,ARM,TURRET";
            if (!strcmp(key,"TechnoType")) value=!strcmp(section,"ARM") ? "GUN" : "AA";
            if (!strcmp(key,"FLH")) value="12,-6,34";
            if (!strcmp(key,"InheritCommands.StopCommand")) value="no";
            if (!strcmp(key,"YSortPosition")) value="OverParent";
            if (!strcmp(key,"AttachmentTopLayerMinHeight") && !strcmp(section,"General")) value="400";
            if (!strcmp(key,"Foundation")) value="5x3";
            if (!strcmp(key,"Foundation.Raster")) value="lattice";
            if (!strcmp(key,"Locomotor")) value="AdvancedDrive";
            if (!strcmp(key,"AdvancedDrive.Reverse.MinimumDistance")) value="3.25";
            if (!strcmp(key,"ExtendedAircraftMissions") && !strcmp(section,"General")) value="yes";
            if (!strcmp(key,"AircraftCarrier")) value="yes";
            if (!strcmp(key,"NumberOfDocks")) value="4";
            if (!strcmp(key,"AircraftCarrier.Payloads")) value="JET, BOMBER";
            if (!strcmp(key,"AircraftCarrier.PayloadsNum")) value="2,1";
            if (!strcmp(key,"AircraftCarrier.TakeOff")) value="Runway";
            if (!strcmp(key,"AircraftDockingDir2")) value="120";
            if (!strcmp(key,"MultiWeapon") && !strcmp(section,"T")) value="yes";
            if (!strcmp(key,"ArtImageSwap")) value="yes";
        } else if (layer==YR_INI_MAP) {
            if (!strcmp(key,"Foundation.Width")) value=!strcmp(section,"BAD") ? "65" : "32";
            if (!strcmp(key,"ExtendedAircraftMissions.FastScramble")) value="no";
        } else if (layer==YR_INI_ART && !strcmp(key,"Image")) {
            if (!strcmp(section,"BAD")) value="../bad";
            else if (!strcmp(section,"GLOB")) value="H?V";
            else if (!strcmp(section,"TOOLONG")) value="1234567890123456789012345";
            else if (!strcmp(section,"MAX")) value="123456789012345678901234";
            else if (strcmp(section,"MISSING")) value="ALT";
        }
        return std::snprintf(buf,cap,"%s",value);
    },nullptr};
    YR_UnitBindV1 in{sizeof(in),YR_PLAN_HULL,&ini,"T",0};
    auto bind=[&](uint32_t op,auto& out,int index=0) {
        in.operation=op;
        in.index=index;
        return api->bind(&in,&out,sizeof(out));
    };
    {
        static int calls=0;
        YR_SidebarConfigV2 layer{"",nullptr,[](void*,uint32_t kind,const char* section,const char* key,
            char* dst,uint32_t cap)->int32_t {
            ++calls;
            Verify(kind==YR_INI_RULES,"launcher policy reads current layer only");
            const char* text="";
            if (!strcmp(section,"Launch")) {
                if (!strcmp(key,"UnlimboDetonate") || !strcmp(key,"UnlimboDetonate.ForceLocation")) text="yes";
                if (!strcmp(key,"UnlimboDetonate.KeepSelected")) text="no";
            } else if (!strcmp(section,"Override")) {
                if (!strcmp(key,"UnlimboDetonate.KeepTarget")) text="no";
            } else if (!strcmp(section,"Bad")) {
                if (!strcmp(key,"UnlimboDetonate")) text="no";
                if (!strcmp(key,"UnlimboDetonate.KeepSelected")) text="invalid";
            }
            return std::snprintf(dst,cap,"%s",text);
        },nullptr};
        YR_ReturnPlanV1 p{sizeof(p)};
        in.config=&layer;in.type="Missing";calls=0;
        Verify(bind(YR_PLAN_RETURN,p,12) && !p.enabled && !p.exact && p.keep_target && p.keep_selected &&
            calls==4,"default launcher policy preserves native target and selection");
        in.type="Launch";
        Verify(bind(YR_PLAN_RETURN,p,12) && p.enabled && p.exact && p.keep_target && !p.keep_selected,
            "launcher exact return without selection");
        in.type="Override";
        Verify(bind(YR_PLAN_RETURN,p,7) && p.enabled && p.exact && !p.keep_target && !p.keep_selected,
            "partial map layer inherits accumulated launcher flags");
        in.type="Bad";
        Verify(!bind(YR_PLAN_RETURN,p,0) && p.enabled && p.exact && !p.keep_target && !p.keep_selected,
            "invalid final key leaves complete output unchanged");
        in.type="Missing";calls=0;
        Verify(!bind(YR_PLAN_RETURN,p,-1) && !bind(YR_PLAN_RETURN,p,16) &&
            !api->bind(&in,&p,sizeof(p)-1),"invalid launcher prior flags");
        p.struct_size=sizeof(p)-1;
        Verify(!bind(YR_PLAN_RETURN,p,0) && !calls && p.enabled,"short launcher output declines before read");
        p.struct_size=sizeof(p);
        Verify(!api->bind(&in,&p,sizeof(p)-1) && !calls && p.enabled,"short launcher capacity");
        in.type="T";in.config=&ini;
    }
    YR_HullPlanV1 hull{sizeof(hull)};
    Verify(bind(YR_PLAN_HULL,hull) && hull.enabled && hull.length==5 && hull.width==32 && hull.lattice &&
        hull.rotates && hull.climb==1,"hull axis and map");
    in.type="BAD";
    Verify(!bind(YR_PLAN_HULL,hull) && hull.width==32,"reject oversize without writing");
    in.type="T";
    Verify(!api->bind(&in,&hull,sizeof(hull)-1),"unit buffer bounds");
    hull.struct_size--;
    Verify(!bind(YR_PLAN_HULL,hull) && !bind(YR_PLAN_SLING,hull),"short and unsupported");
    YR_PartsPlanV1 parts{sizeof(parts)};
    YR_PartPlanV1 part{sizeof(part)};
    Verify(bind(YR_PLAN_PARTS,parts) && parts.count==3 && parts.top==400 &&
        parts.below==-256,"parts defaults and repeated slots");
    Verify(bind(YR_PLAN_PART,part,1) && !strcmp(part.type,"GUN") && part.forward==12 &&
        part.left==-6 && part.height==34 && part.sort==1 && !part.stop && part.deploy &&
        part.initial && !part.targetable && part.owner && part.delay==-1,"attachment flags");
    Verify(bind(YR_PLAN_PART,part,2) && !strcmp(part.type,"AA") && !bind(YR_PLAN_PART,part,3),
        "part order and bounds");
    in.type="GUN";
    Verify(!bind(YR_PLAN_PART,part,1) && !strcmp(part.type,"AA"),"self-part declines atomically");
    in.type="T";
    YR_DrivePlanV1 drive{sizeof(drive)};
    Verify(bind(YR_PLAN_DRIVE,drive) && drive.enabled && drive.minimum==832 && drive.range==4096 &&
        drive.reverse && drive.damp==-1 && drive.duration==150,"drive units");
    {
        auto aliases=ini;
        aliases.read=[](void*,uint32_t layer,const char* section,const char* key,char* buf,uint32_t cap)->int32_t {
            if (strcmp(key,"Locomotor")) return 0;
            const auto* id=layer==YR_INI_RULES ? "Drive" : layer==YR_INI_MAP ? section : "";
            return std::snprintf(buf,cap,"%s",id);
        };
        in.config=&aliases;
        YR_DrivePlanV1 other{sizeof(other)};
        in.type="{4A582751-9839-11d1-B709-00A024DDAFD1}";
        Verify(bind(YR_PLAN_DRIVE,other) && other.enabled && other.duration==150,"M009 advanced CLSID");
        in.type="aDvAnCeDdRiVe";
        Verify(bind(YR_PLAN_DRIVE,other) && other.enabled,"M009 map alias overrides plain Drive");
        in.type="Attachment";
        Verify(bind(YR_PLAN_DRIVE,other) && !other.enabled,"M009 attachment never activates reverse");
        in.type="AdvancedDriveExtra";
        Verify(bind(YR_PLAN_DRIVE,other) && !other.enabled,"M009 exact alias only");
        in.config=&ini;
        in.type="T";
    }
    {
        YR_DriveDynamicsV1 d{sizeof(d)};
        Verify(bind(YR_PLAN_DRIVE_DYNAMICS,d) && !d.enabled,"drive speed remains opt-in");
        auto params=ini;
        params.read=[](void*,uint32_t layer,const char*,const char* key,char* buf,uint32_t cap)->int32_t {
            const bool map=layer==YR_INI_MAP;
            const char* v="";
            if (!strcmp(key,"Locomotor")) v=map ? "" : "AdvancedDrive";
            if (!strcmp(key,"AdvancedDrive.DynamicSpeed")) v=map ? "yes" : "no";
            if (!strcmp(key,"AdvancedDrive.Acceleration")) v=map ? "0,1,1,1" : "14%, .08,4%,0.02";
            if (!strcmp(key,"AdvancedDrive.Acceleration.Stages")) v=map ? "40%,20%,90%" : ".25,.5,.75";
            if (!strcmp(key,"AdvancedDrive.Braking")) v=map ? "17%" : "0.2";
            if (!strcmp(key,"AdvancedDrive.Braking.Emergency")) v=map ? "NaN" : ".37";
            if (!strcmp(key,"AdvancedDrive.TurnSpeed")) v=map ? ".1,.2" : "80%,50%,.25,0";
            if (!strcmp(key,"AdvancedDrive.Uphill")) v=map ? "81%" : "";
            if (!strcmp(key,"AdvancedDrive.Downhill")) v=map ? "401%" : "110%";
            return std::snprintf(buf,cap,"%s",v);
        };
        in.config=&params;
        Verify(bind(YR_PLAN_DRIVE_DYNAMICS,d) && d.enabled && d.acceleration[0]==1400 &&
            d.acceleration[1]==800 && d.acceleration[2]==400 && d.acceleration[3]==200 &&
            d.stages[0]==2500 && d.stages[1]==5000 && d.stages[2]==7500 &&
            d.turn[0]==8000 && d.turn[1]==5000 && d.turn[2]==2500 && d.turn[3]==0 &&
            d.braking==1700 && d.emergency==3700 && d.uphill==8100 && d.downhill==11000,
            "drive stages are atomic and map overrides use basis points");
        Verify(!api->bind(&in,&d,sizeof(d)-1) && d.braking==1700 && !bind(YR_PLAN_DRIVE_DYNAMICS,d,1),
            "drive dynamics rejects truncated or indexed views");
        in.config=&ini;
    }
    {
        auto settings=ini;
        settings.read=[](void*,uint32_t layer,const char* id,const char* key,char* buf,uint32_t cap)->int32_t {
            if (layer!=YR_INI_RULES) return 0;
            const char* v="";
            if (!strcmp(key,"Foundation")) v=!strcmp(id,"BIG") ? "15,15" : "1x1";
            if (!strcmp(id,"BIG") && (!strcmp(key,"Foundation.Width") || !strcmp(key,"Foundation.Length"))) v="64";
            if (!strcmp(key,"Foundation.MaxClimb")) v="0";
            if (!strcmp(key,"Foundation.FireArc")) v="360";
            if (!strcmp(key,"Locomotor")) v="AdvancedDrive";
            if (!strcmp(key,"AdvancedDrive.Reverse.Speed")) v="65%";
            if (!strcmp(key,"AdvancedDrive.Reverse.RetreatDuration")) v="0";
            if (!strcmp(key,"AdvancedDrive.Hover")) v="yes";
            if (!strcmp(key,"AdvancedDrive.Hover.Sink")) v="no";
            return std::snprintf(buf,cap,"%s",v);
        };
        in.config=&settings;
        in.type="BIG";
        YR_HullPlanV1 shape{sizeof(shape)};
        Verify(bind(YR_PLAN_HULL,shape) && shape.enabled && shape.width==64 && shape.length==64 &&
            !shape.climb && shape.arc==360 && !shape.lattice,"X006 max hull, flat and full arc");
        in.type="T";
        Verify(bind(YR_PLAN_HULL,shape) && !shape.enabled,"X006 1x1 retains native occupancy");
        YR_DrivePlanV1 mode{sizeof(mode)};
        Verify(bind(YR_PLAN_DRIVE,mode) && mode.enabled && mode.reverse && !mode.duration &&
            mode.ratio==.65 && mode.hover && !mode.sink && mode.spin,"N034 hover and reverse independent");
        in.config=&ini;
    }
    YR_FlightPlanV1 flight{sizeof(flight)};
    Verify(bind(YR_PLAN_FLIGHT,flight) && flight.extended && flight.smooth && flight.descend &&
        flight.rear && !flight.scramble && flight.damage==-1,"flight inheritance");
    YR_DeckPlanV1 deck{sizeof(deck)};
    Verify(bind(YR_PLAN_DECK,deck) && deck.count==4 && deck.attached && deck.runway &&
        deck.strict && deck.interval==450,"deck defaults");
    YR_BayPlanV1 bay{sizeof(bay)};
    Verify(bind(YR_PLAN_BAY,bay,1) && !strcmp(bay.aircraft,"JET") &&
        bind(YR_PLAN_BAY,bay,2) && !strcmp(bay.aircraft,"BOMBER") && bay.facing==120 &&
        bind(YR_PLAN_BAY,bay,3) && !*bay.aircraft && !bind(YR_PLAN_BAY,bay,4),"payload runs");
#include "b2_parts.inc"
    in.type="General";
    YR_UnitSwitchV1 sw{sizeof(sw)};
    Verify(bind(YR_PLAN_IMAGE_SWAP,sw) && sw.enabled,"rules-only image switch");
    YR_ImagePlanV1 name{sizeof(name)};
    in.type="T";
    Verify(bind(YR_PLAN_MULTI_WEAPON,sw) && sw.enabled && !bind(YR_PLAN_MULTI_WEAPON,sw,2),"N100 early read");
    Verify(bind(YR_PLAN_IMAGE_NAME,name) && !strcmp(name.name,"ALT"),"image stem");
    in.type="BAD";
    Verify(bind(YR_PLAN_MULTI_WEAPON,sw,1) && sw.enabled,"N100 previous layer");
    Verify(!bind(YR_PLAN_IMAGE_NAME,name) && !strcmp(name.name,"ALT"),"image traversal rejected");
    in.type="GLOB";
    Verify(!bind(YR_PLAN_IMAGE_NAME,name) && !strcmp(name.name,"ALT"),"F010 wildcard leaves output untouched");
    in.type="MAX";
    Verify(bind(YR_PLAN_IMAGE_NAME,name) && strlen(name.name)==24,"F010 legal image limit");
    in.type="TOOLONG";
    Verify(!bind(YR_PLAN_IMAGE_NAME,name) && strlen(name.name)==24,"F010 no truncated alias");
    in.type="MISSING";
    Verify(bind(YR_PLAN_IMAGE_NAME,name) && !name.name[0],"F010 missing alias clears previous value");
    in.type="alt";
    Verify(bind(YR_PLAN_IMAGE_NAME,name) && !name.name[0],"F010 self alias ignored case insensitively");
    in.type="BAD";
    YR_UnitFactsV1 f{sizeof(f),YR_DECIDE_REVERSE,"T"};
    YR_UnitChoiceV1 out{sizeof(out),-1};
    f.data.choice={16384,1,0};
    Verify(api->decide(&f,&out) && !out.value,"quarter turn tie forward");
    f.data.choice.a++;
    Verify(api->decide(&f,&out) && out.value,"reverse past quarter turn");
    f.operation=YR_DECIDE_AIM;
    f.data.choice={8192,90};
    Verify(api->decide(&f,&out) && out.value,"arc inclusive edge");
    f.data.choice.a++;
    Verify(api->decide(&f,&out) && !out.value,"arc outside");
    f.data.choice={32768,360};
    Verify(api->decide(&f,&out) && out.value,"X006 full circle inclusive");
    f.data.choice={32769,360};
    Verify(!api->decide(&f,&out) && out.value,"X006 reject invalid heading without mutation");
    f.operation=YR_DECIDE_REVERSE;
    f.data.choice={32000,0,0};
    Verify(!api->decide(&f,&out) && out.value,"N034 no available reverse permission");
    out.value=0;
    f.operation=YR_DECIDE_OWNER;
    Verify(!api->decide(&f,&out) && !out.value,"leave original owner decision");
#include "b2_death.inc"
}
