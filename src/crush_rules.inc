// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/Body and Unit/Hooks.Crushing. Only authored ranks are
// copied. A negative attack delegates live Crusher abilities to the host.
namespace Crushing {
void Ranks(const Rules& c,int32_t (&dst)[3],const char* rookie,const char* veteran,
    const char* elite,int base) {
    const int a=c.number(rookie,-1,-1,INT_MAX);
    const int b=c.number(veteran,-1,-1,INT_MAX);
    const int d=c.number(elite,-1,-1,INT_MAX);
    dst[0]=a<0 ? base : a;
    dst[1]=b<0 ? dst[0] : b;
    dst[2]=d<0 ? dst[1] : d;
}
void Bind(State& s,const Rules& c,const Rules& g,int kind) {
    const auto& api=*s.api;
    if(api.struct_size<offsetof(YR_ActionsV1,crush)+sizeof(api.crush) || !api.crush) return;
    auto& p=s.crushing;
    if(!p.ready) {
        p.crusher=g.number("CrusherLevel",5,0,INT_MAX);
        p.victim=g.number("CrushableLevel",1,0,INT_MAX);
        p.omni=g.number("OmniCrusherLevel",10,0,INT_MAX);
        p.resistant=g.number("OmniCrushResistantLevel",10,0,INT_MAX);
        p.building=g.number("BuildingCrushableLevel",p.resistant,0,INT_MAX);
        // The manual lists General. Mix also reads the WallModel section.
        p.wall=Rules{c.ini,"WallModel"}.number("WallCrushableLevel",
            g.number("WallCrushableLevel",9,0,INT_MAX),0,INT_MAX);
        p.cap=g.real("CrushSlowdownMultiplier",.2,0.,1.);
        p.skip=g.flag("SkipCrushSlowdown",0)!=0;
        p.ready=true;
    }
    YR_CrushLevelsV1 row{};
    row.crusher=p.crusher;row.omni=p.omni;row.wall=p.wall;
    const bool infantry=kind==YR_TECHNO_INFANTRY;
    const bool immune=c.flag("OmniCrushResistant",0) || c.flag("Uncrushable",0);
    const int normal=kind==YR_TECHNO_BUILDING ? p.building :
        immune || !c.flag("Crushable",infantry) ? p.resistant : p.victim;
    Ranks(c,row.attack,"CrushLevel.Rookie","CrushLevel.Veteran","CrushLevel.Elite",-1);
    Ranks(c,row.resistance,"CrushableLevel.Rookie","CrushableLevel.Veteran","CrushableLevel.Elite",normal);
    if(infantry) Ranks(c,row.deployed,"DeployedCrushableLevel.Rookie","DeployedCrushableLevel.Veteran",
        "DeployedCrushableLevel.Elite",immune || !c.flag("DeployedCrushable",1) ? p.resistant : p.victim);
    auto& motion=row.motion;
    motion.struct_size=sizeof(row);motion.flags=YR_CRUSH_LEVELS;
    if(kind!=YR_TECHNO_UNIT) motion.flags|=YR_CRUSH_NATIVE_MOTION;
    else {
        const int tilt=c.flag("TiltsWhenCrushes",1);
        if(c.flag("TiltsWhenCrushes.Vehicles",tilt)) motion.flags|=YR_CRUSH_VEHICLE;
        if(c.flag("TiltsWhenCrushes.Overlays",tilt)) motion.flags|=YR_CRUSH_OVERLAY;
        if(c.flag("SkipCrushSlowdown",p.skip)) motion.flags|=YR_CRUSH_SKIP;
        motion.cap=c.real("CrushSlowdownMultiplier",p.cap,0.,1.);
        const auto step=c.real("CrushForwardTiltPerFrame",DBL_MAX,-FLT_MAX,FLT_MAX);
        if(step!=DBL_MAX) {motion.flags|=YR_CRUSH_CUSTOM_STEP;motion.step=float(step);}
        motion.extra=float(c.real("CrushOverlayExtraForwardTilt",.02,-FLT_MAX,FLT_MAX));
    }
    if(api.crush(&motion)!=1 && kind==YR_TECHNO_UNIT) {
        // A legacy prefix can accept motion alone. No level flag or tail.
        motion.struct_size=sizeof(motion);motion.flags&=~uint32_t(YR_CRUSH_LEVELS);
        api.crush(&motion);
    }
}
}
