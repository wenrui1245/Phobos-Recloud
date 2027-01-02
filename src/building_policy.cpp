// SPDX-License-Identifier: GPL-3.0-or-later
// Phobos policy for sites, power and production. The typed source is borrowed
// only during binding. Persist names, IDs and values, never the source.
#include "rule_views.h"
#include <algorithm>
#include <charconv>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {
using GuardDelay=YR_IntervalV1;
using BuildingOptions=YR_BuildingPlanV1;
using SiteRules=YR_FacilityPlanV1;
struct Layers {
    const YR_BindSourceV1* src;
    const char* section;
    uint32_t layer=YR_RULE_VALUE;
    int integer(const char* key,int fallback,uint32_t kind=YR_INTEGER) const {
        return src->number(src->context,layer,section,key,kind,fallback);
    }
    bool flag(const char* key,bool fallback) const {return integer(key,fallback,YR_BOOLEAN)!=0;}
    template<size_t N> bool read(const char* key,char (&buf)[N]) const {
        return src->text(src->context,layer,section,key,buf,uint32_t(N))!=0;
    }
};
template<class Map> const typename Map::mapped_type* Find(const Map& map,int key) {
    const auto it=map.find(key);
    return it==map.end()?nullptr:&it->second;
}
struct CashNotice {
    int x{},y{};
    unsigned audience=15;
    bool operator==(const CashNotice&) const = default;
};
struct DrainSettings {
    int period{},amount{},animation=-1;
    bool show{},target{},income=true,customPeriod{},customAmount{};
    bool operator==(const DrainSettings&) const = default;
    CashNotice notice;
};

struct Factory {
    std::unordered_set<int> hosts;
    std::vector<int> docks;
    int owners=1,gap=-1;
    bool autoUpgrade{},defaultPose=true,combat{};
};
struct State {
    std::unordered_map<int,Factory> factories;
    // Forms outside the native main count need a separate aggregate.
    std::unordered_set<int> separateForms;
    bool cardRulesFailed{};
    std::unordered_map<int,DrainSettings> disks;
    std::unordered_map<int,CashNotice> notices;
    DrainSettings drain;
    CashNotice income;
    GuardDelay guard{-1,-1};
    bool enhanceAI=true;
    int bunkerDelay=-1,healCaps[2]{INT_MAX,INT_MAX},scale{};
    bool hover=true,mobile{},surplus{},allowPassive=true,shareAllies{},shareControl{};
    struct Pip { int frames[2]{13,20}; int x{},y{}; };
    Pip pips[3]{{{13,20},25,-35},{{13,20},33,-32},{{13,20},15,10}};
    char capture[96]{},lost[96]{};

    bool extendedFactory{},autoBuild{},autoCivil{},autoCombat{};
    int gap=1;
    YR_BuildDefaultsV1 defaults{};
    PH_DisplayOptionsV1 display{};
} session;
void __cdecl Reset() { session={}; }
static bool ReadPair(const char* text,int& a,int& b,bool single=false,int* third=nullptr) {
    const char* end=text+std::strlen(text);
    auto skip=[&] { while (text!=end && (*text==' ' || *text=='\t')) ++text; };
    auto integer=[&](int& v) {
        skip();
        auto r=std::from_chars(text,end,v);
        text=r.ptr;
        skip();
        return r.ec==std::errc{};
    };
    if (!integer(a)) return false;
    if (single && text==end) { b=a; return true; }
    if (text==end || *text++!=',' || !integer(b)) return false;
    if (third && (text==end || *text++!=',' || !integer(*third))) return false;
    return text==end;
}
static GuardDelay ParseDelay(const char* text) {
    int a,b;
    if (ReadPair(text,a,b,true) && a>=0 && b>=a && b<INT_MAX) return {a,b};
    return {-1,-1};
}

static bool ReadLayerText(const Layers& src,const char* key,char (&buf)[256]) { return src.read(key,buf); }
static void NoticeRules(CashNotice& out,const Layers& layer,const char* audience,const char* offset) {
    char buf[256]{};
    if (ReadLayerText(layer,audience,buf)) {
        char* ctx=nullptr;
        out.audience=0;
        for (auto* token=strtok_s(buf,", \t",&ctx);token;token=strtok_s(nullptr,", \t",&ctx)) {
            if (!_stricmp(token,"all")) out.audience=15;
            else if (!_stricmp(token,"self") || !_stricmp(token,"owner")) out.audience|=1;
            else if (!_stricmp(token,"ally") || !_stricmp(token,"allies")) out.audience|=2;
            else if (!_stricmp(token,"team")) out.audience|=3;
            else if (!_stricmp(token,"enemy") || !_stricmp(token,"enemies")) out.audience|=4;
            else if (!_stricmp(token,"neutral")) out.audience|=8;
        }
    }
    int x,y;
    if (ReadLayerText(layer,offset,buf) && ReadPair(buf,x,y) && x>=-8192 && x<=8192 && y>=-8192 && y<=8192) {
        out.x=x; out.y=y;
    }
}
static void DisplayRules(DrainSettings& d,const Layers& layer) {
    d.show=layer.flag("DrainMoneyDisplay",d.show);
    d.target=layer.flag("DrainMoneyDisplay.OnTarget",d.target);
    d.income=layer.flag("DrainMoneyDisplay.OnTarget.UseDisplayIncome",d.income);
    NoticeRules(d.notice,layer,"DrainMoneyDisplay.Houses","DrainMoneyDisplay.Offset");
}
static void DrainDefaults(const Layers& av) {
    DisplayRules(session.drain,av);
    NoticeRules(session.income,av,"DisplayIncome.Houses","DisplayIncome.Offset");
}
static void BindDrain(int type,bool building,const Layers& local) {
    if (building) {
        auto n=session.income;
        NoticeRules(n,local,"DisplayIncome.Houses","DisplayIncome.Offset");
        if (n!=session.income) session.notices[type]=n;
        else session.notices.erase(type);
    }
    auto d=session.drain;
    DisplayRules(d,local);
    char buf[256]{};
    if (ReadLayerText(local,"DrainMoneyFrameDelay",buf)) {
        d.customPeriod=true;
        d.period=local.integer("DrainMoneyFrameDelay",0);
    }
    if (ReadLayerText(local,"DrainMoneyAmount",buf)) {
        d.customAmount=true;
        d.amount=local.integer("DrainMoneyAmount",0);
    }
    if (ReadLayerText(local,"DrainAnimationType",buf)) {
        if (!_stricmp(buf,"none") || !_stricmp(buf,"<none>")) d.animation=-2;
        else if (*buf) d.animation=local.src->resolve(YR_ANIM_ID,buf);
    }
    if (d!=session.drain) session.disks[type]=d;
    else session.disks.erase(type);
}
static void SiteDefaults(const Layers& g,const Layers& av) {
    const auto read=[](const Layers& source,const char* key,char (&buf)[96]) {
        buf[0]=0;
        source.read(key,buf);
    };
    char buf[96]{};
    read(g,"BuildingGuardRetryDelay",buf);
    session.guard=ParseDelay(buf);
    session.bunkerDelay=g.integer("BunkerStateUpdateDelay",-1);
    session.hover=g.flag("HoverDrownable",true);
    session.mobile=g.flag("UnitPowerDrain",false);
    session.healCaps[0]=std::max(1,g.integer("UnitsGainSelfHealCap",INT_MAX));
    session.healCaps[1]=std::max(1,g.integer("InfantryGainSelfHealCap",INT_MAX));
    session.allowPassive=g.flag("GainSelfHealAllowMultiplayPassive",true);
    session.shareAllies=g.flag("GainSelfHealFromAllies",false);
    session.shareControl=g.flag("GainSelfHealFromPlayerControl",false);
    auto pip=[&](int index,const char* key,const char* offset) {
        auto& out=session.pips[index];
        int a,b;
        read(av,key,buf);
        if (ReadPair(buf,a,b) && a>=0 && b>=0) { out.frames[0]=a; out.frames[1]=b; }
        read(av,offset,buf);
        if (ReadPair(buf,a,b) && a>=-8192 && a<=8192 && b>=-8192 && b<=8192) { out.x=a;out.y=b; }
    };
    pip(0,"Pips.SelfHeal.Infantry","Pips.SelfHeal.Infantry.Offset");
    pip(1,"Pips.SelfHeal.Units","Pips.SelfHeal.Units.Offset");
    pip(2,"Pips.SelfHeal.Buildings","Pips.SelfHeal.Buildings.Offset");
    const Layers ai{g.src,"AI"};
    session.enhanceAI=ai.flag("AI.Power.AffectedByEnhancers",true);
    session.surplus=ai.flag("EnablePowerSurplus",false);
    session.scale=ai.integer("PowerSurplus.ScaleToDrainAmount",0);
    read(av,"EVA.WeCaptureABuilding",session.capture);
    read(av,"EVA.OurBuildingIsCaptured",session.lost);
}
static int OpacityStep(int value,int fallback) {
    return value>=0 && value<=75 && value%25==0 ? value : fallback;
}
static bool Triple(const Layers& src,const char* key,int& x,int& y,int& z) {
    int a,b,c;
    char buf[256]{};
    if (!ReadLayerText(src,key,buf) || !ReadPair(buf,a,b,false,&c) ||
        a<SHRT_MIN || b<SHRT_MIN || c<SHRT_MIN || a>SHRT_MAX || b>SHRT_MAX || c>SHRT_MAX) return false;
    x=a; y=b; z=c;
    return true;
}
static void ReadGrid(const Layers& av) {
    auto& grid=session.defaults.grid;
    const auto& opt=session.display;
    grid.corners=Layers{av.src,"Phobos",YR_PLAYER_VALUE}.flag("DrawAdjacentBoundary",false);
    grid.preview=opt.placement_preview && Layers{av.src,"Phobos",YR_PLAYER_VALUE}.flag("ShowPlacementPreview",true);
    session.defaults.preview.preview=grid.preview;
    if (opt.present&8) session.defaults.preview.alpha=OpacityStep(opt.placement_preview_translucency,75);
    grid.alpha=OpacityStep(av.integer("PlacementGrid.Translucency",0),0);
    if (grid.preview) grid.alpha=OpacityStep(av.integer("PlacementGrid.TranslucencyWithPreview",grid.alpha),grid.alpha);
    grid.fill=opt.build_range_fill!=0;
    if (grid.fill) {
        grid.disableRed=opt.build_range_disable_red!=0;
        grid.disableYellow=opt.build_range_disable_yellow!=0;
        grid.opacity=(std::clamp)(av.integer("BuildRange.FillOpacity",5),0,100);
        grid.refresh=(std::clamp)(av.integer("BuildRange.RefreshFrames",15),1,60);
        grid.fill=grid.opacity>0;
        const auto color=[&](const char* key,int index) {
            int a,b,c;
            if (Triple(av,key,a,b,c) && unsigned(a)<=255 && unsigned(b)<=255 && unsigned(c)<=255) {
                grid.colors[index][0]=a;
                grid.colors[index][1]=b;
                grid.colors[index][2]=c;
            }
        };
        color("BuildRange.Color.Legal",0);
        color("BuildRange.Color.Blocked",1);
        color("BuildRange.Color.Occupied",2);
    }
    grid.expand=av.flag("PlacementGrid.Expand",false);
    if (grid.expand) {
        Triple(av,"PlacementGrid.LandFrames",grid.land[0],grid.land[1],grid.land[2]);
        Triple(av,"PlacementGrid.WaterFrames",grid.water[0],grid.water[1],grid.water[2]);
    }
}

int32_t __cdecl Begin(const YR_BindSourceV1* src,const YR_SidebarConfigV2* cfg,YR_BuildDefaultsV1* out) {
    Reset();
    if (!src || !src->number || !src->real || !src->text || !src->resolve || !cfg || !cfg->read || !out) return 0;
    const Layers g{src,"General"},av{src,"AudioVisual"},user{src,"Phobos",YR_PLAYER_VALUE};
    auto& d=session.defaults;
    SiteDefaults(g,av);
    DrainDefaults(av);
    d.mobile=session.mobile;
    d.guard=session.guard;
    d.bunkerDelay=session.bunkerDelay;
    d.hover=session.hover;
    d.building={-1,-1,23,-1,-1,-1,1,0,0,0,1,1};
    auto& b=d.building;
    b.face=g.integer("BuildingStartFacing",-1);
    if (unsigned(b.face)>255) b.face=-1;
    b.random=g.flag("BuildingStartFacing.Random",false);
    b.hideAlpha=av.flag("NoAlphaImageOnBuildup",false);
    PH_BuildingOptionsV1 x{};
    if (PhobosRules::factory_rules(cfg,"General",&x.base,sizeof(x))==1) {
        d.directRally=(x.fields&(1u<<13)) && x.rally;
        d.cleanAir=(x.fields&(1u<<15)) ? std::max(0,x.air_barrier) : 0;
    }
    session.autoBuild=g.flag("AutoBuilding",false);
    session.gap=g.integer("AutoBuilding.Gap",1);
    session.autoCivil=user.flag("AutomaticPlacingBuilding",true);
    session.autoCombat=user.flag("AutomaticPlacingCombatBuilding",true);
    session.extendedFactory=g.flag("ExtendedWeaponsFactory",false);
    d.defaultPose=av.flag("AircraftDockingDir.DefaultToPoseDir",true);
    d.productionPose=av.integer("PoseDir.Production",INT_MIN);
    d.fieldPose=av.integer("PoseDir.Field",INT_MIN);
    d.placing=g.flag("ExtendedBuildingPlacing",false);
    d.direction=user.integer("DefaultPlacingDirection",0)&31;
    d.preview={0,-15,1,-1,75,0,1};
    d.grid={0,0,0,0,0,0,5,15,{{0,255,0},{255,255,0},{255,0,0}},0,{1,0,0},{1,0,0}};
    PhobosRules::display_options(cfg,"AudioVisual",&session.display,sizeof(session.display));
    ReadGrid(av);
    auto& grid=d.grid;
    grid.styles[0]=-1;
    grid.styles[1]=0;
    grid.styles[2]=grid.disableRed ? 0 : grid.disableYellow ? 2 : 1;
    grid.styles[3]=grid.disableRed ? 0 : 2;
    *out=d;
    return 1;
}

int32_t __cdecl Facility(const YR_BindSourceV1* src,const char* name,int32_t key,int32_t building,
    const PH_FacilityOptionsV1* supplied,SiteRules* out) {
    if (!src || !name || !supplied || !out) return 0;
    const Layers local{src,name};
    try { BindDrain(key,building!=0,local); } catch (...) { return 0; }
    auto x=*supplied;
    if (building || !session.mobile) x.fields&=~(1u<<16);
    const auto weapon=[&](const char* k){return local.integer(k,-1,YR_SUPER_ID);};
    const int victim=building ? weapon("SpyEffect.VictimSuperWeapon") : -1;
    const int spy=building ? weapon("SpyEffect.InfiltratorSuperWeapon") : -1;
    auto& s=*out;
    s={};
    s.guard=session.guard;
    s.bunkerDelay=session.bunkerDelay;
    s.extraDamage=s.extraROF=1.;
    s.up=s.down=s.sell=-2;
    s.online=2; s.charge=1;
    s.satellite=s.gain=-1;
    s.drown=session.hover;
    s.aiEnhancers=session.enhanceAI;
    const double range=building ? src->real(src->context,name,"PowerPlantEnhancer.Range",0.) : 0.;
    s.range=range>0. ? int(std::min(range,8388607.)) : -1;
    s.fields=x.fields;
    s.victimWeapon=victim;
    s.infiltratorWeapon=spy;
    const auto has=[&](unsigned bit){return (s.fields&(1u<<bit))!=0;};
    if (has(0)) { const auto d=ParseDelay(x.guard); if (d.low>=0) s.guard=d; }
    if (has(1) && x.bunker_delay>=0) s.bunkerDelay=x.bunker_delay;
    if (has(2)) s.bunkerAny=x.bunker_any!=0;
    if (has(3)) s.occupyDamage=x.occupy_damage;
    if (has(4)) s.occupyROF=x.occupy_rof;
    if (has(5)) s.bunkerDamage=x.bunker_damage;
    if (has(6)) s.bunkerROF=x.bunker_rof;
    if (has(7)) s.extraDamage=x.extra_damage;
    if (has(8)) s.extraROF=x.extra_rof;
    if (has(9)) s.up=src->resolve(YR_SOUND_ID,x.walls_up);
    if (has(10)) s.down=src->resolve(YR_SOUND_ID,x.walls_down);
    if (has(11)) s.sell=src->resolve(YR_SOUND_ID,x.sell);
    if (has(12)) s.online=x.online;
    if (has(13)) s.charge=x.charge;
    if (has(14)) s.satellite=x.satellite!=0;
    if (has(15)) s.drown=x.drown!=0;
    if (has(16)) s.power=x.power;
    if (has(17)) { s.customAI=true; s.aiPower=x.ai_power; }
    if (has(18)) s.aiEnhancers=x.ai_enhancers!=0;
    if (has(19)) s.jam=(std::max)(0,x.radar_jam);
    if (has(20)) {
        if (!_stricmp(x.gain,"noheal")) s.gain=0;
        if (!_stricmp(x.gain,"infantry")) s.gain=1;
        if (!_stricmp(x.gain,"units")) s.gain=2;
    }

    return x.fields || victim>=0 || spy>=0 || s.range>=0;
}

int32_t __cdecl Building(const YR_BindSourceV1* src,const char* name,const char* image,
    const PH_BuildingOptionsV1* options,BuildingOptions* out,YR_PreviewV1* preview) {
    if (!src || !src->number || !name || !options || !out || !preview ||
        ((options->fields&(1u<<14)) && !src->resolve)) return 0;
    const auto& x=*options;
    const Layers local{src,name};
    const auto has=[&](unsigned i){return (x.fields&(1u<<i))!=0;};
    auto b=session.defaults.building;
    b.depth=Layers{src,image && *image ? image : name,YR_ART_VALUE}.flag("ZShapePointMove.OnBuildup",false);
    if (has(0)) b.vehicle=x.vehicle!=0;
    if (has(1) && unsigned(x.face)<=255) b.face=x.face;
    if (has(2)) b.random=x.random!=0;
    if (has(3) && x.sell>=0) b.sell=x.sell;
    if (has(4)) b.hideAlpha=x.hide_alpha!=0;
    if (has(5) && x.fire_delay>=0) b.delay=x.fire_delay;
    if (has(6)) b.idle=(std::clamp)(x.idle,1,2047);
    if (has(7)) b.lowIdle=(std::clamp)(x.off_idle,0,2047);
    if (has(8)) b.fire=(std::clamp)(x.fire,0,2047);
    if (has(9)) b.lowFire=(std::clamp)(x.off_fire,0,2047);
    if (has(10)) b.idleRate=(std::max)(1,x.idle_rate);
    if (has(11)) b.fireRate=(std::max)(1,x.fire_rate);
    b.turret=b.idle!=1 || b.lowIdle || b.fire || b.lowFire;
    b.obstacle=has(12) && x.obstacle;
    if (has(14)) b.speed=src->resolve(YR_SPEED_ID,x.rally_speed);

    b.zone=local.integer("RallyMovementZone",-1,YR_ZONE);
    *out=b;
    int result=x.fields || b.zone>=0 || b.depth;
    if (!session.defaults.grid.preview) return result;
    auto art=session.defaults.preview;
    art.preview=local.flag("PlacementPreview",true);
    art.remap=local.flag("PlacementPreview.Remap",true);
    art.frame=local.integer("PlacementPreview.ShapeFrame",-1);
    art.alpha=OpacityStep(local.integer("PlacementPreview.Translucency",art.alpha),art.alpha);
    const bool offset=Triple(local,"PlacementPreview.Offset",art.x,art.y,art.z);
    ReadLayerText(local,"PlacementPreview.Shape",art.shape);
    if (!art.remap) ReadLayerText(local,"PlacementPreview.Palette",art.palette);

    *preview=art;
    if (offset || !art.preview || !art.remap || art.frame!=-1 || *art.shape || art.alpha!=session.defaults.preview.alpha) result|=2;
    return result;
}

int32_t __cdecl FactoryRules(const YR_BindSourceV1* src,const YR_FactoryFactsV1* info,YR_FactoryPlanV1* out) try {
    if (!src || !info || !info->name || !out) return 0;
    const auto& type=*info;
    const Layers local{src,type.name};
    session.factories.erase(type.id);
    // Keep display metadata out of the production map. Allocation failure
    // here must not abort or change factory binding.
    try {
        if (local.flag("PlaceBuilding.Extra",false) && !local.flag("PlaceBuilding.CountAsMain",true))
            session.separateForms.insert(type.id);
        else if (!session.separateForms.empty()) session.separateForms.erase(type.id);
    } catch (...) {session.cardRulesFailed=true;}
    Factory site;
    out->direction=-1;
    out->bib=out->rows=2;
    out->defaultPose=site.defaultPose=true;
    auto list=[&](const char* key,auto visit) {
        char text[4096]{};
        if (!local.read(key,text)) return false;
        // Only tokens explicitly listed on this upgrade, once per rules load.
        char* next=nullptr;
        for (char* id=strtok_s(text,", \t",&next);id;id=strtok_s(nullptr,", \t",&next)) visit(id);
        return true;
    };
    const bool extended=list("PowersUp.Buildings",[&](const char* id) {
        const int index=src->resolve(YR_BUILDING_ID,id);
        if (index>=0) site.hosts.insert(index);
    });
    int mask=0;
    const bool owners=list("PowersUp.Owner",[&](const char* id) {
        if (!_stricmp(id,"self") || !_stricmp(id,"owner")) mask|=1;
        else if (!_stricmp(id,"ally") || !_stricmp(id,"allies")) mask|=2;
        else if (!_stricmp(id,"enemy") || !_stricmp(id,"enemies")) mask|=4;
        else if (!_stricmp(id,"neutral")) mask|=8;
        else if (!_stricmp(id,"team")) mask|=3;
        else if (!_stricmp(id,"all")) mask|=15;
    });
    if (owners) site.owners=mask;
    const bool upgrade=type.upgrade || !site.hosts.empty();
    if (local.flag("AutoBuilding",session.autoBuild) &&
        !type.linear) {
        site.gap=(std::max)(0,local.integer("AutoBuilding.Gap",session.gap));
        char category[32]{};
        site.combat=local.read("BuildCat",category) && !_stricmp(category,"Combat");
    }
    site.autoUpgrade=upgrade && local.flag("AutoUpgrade",false);
    if ((extended || owners || site.autoUpgrade || site.gap>=0) && upgrade)
        out->upgrade=1;
    if (session.extendedFactory) {
        const auto direction=[&](const char* key) {
            const int value=local.integer(key,2);
            return value>=0 && value<=6 && !(value&1) ? value : 2;
        };
        out->bib=direction("Bib.Dir");
        out->rows=direction("NumberImpassableRows.Dir");
    }
    if (session.extendedFactory && type.warFactory && !type.naval) {
        const int dir=local.integer("WeaponsFactory.Dir",2);
        if (dir>=0 && dir<=6 && !(dir&1)) out->direction=dir;
    }
    if (type.docks>0) {
        site.defaultPose=local.flag("AircraftDockingDir.DefaultToPoseDir",session.defaults.defaultPose);
        const char* art=type.art;
        if (art && *art) site.defaultPose=Layers{src,art,YR_ART_VALUE}.flag("AircraftDockingDir.DefaultToPoseDir",site.defaultPose);
        // #0 has an unnumbered fallback. Cache only actual configured slots.
        for (int i=0;i<type.docks;++i) {
            char key[48];
            sprintf_s(key,"AircraftDockingDir%d",i);
            const int dir=local.integer(key,i==0 ? local.integer("AircraftDockingDir",-1) : -1);
            if (unsigned(dir)>255) continue;
            site.docks.resize(i+1,-1);
            site.docks[i]=dir;
        }
    }
    if (const auto* art=type.art; art && *art &&
        type.canAnimate) {
        auto& anim=out->roof;
        Layers layer{src,art,YR_ART_VALUE};
        if (layer.read("RoofProductionAnim",anim.Anim) && *anim.Anim &&
            _stricmp(anim.Anim,"none") && _stricmp(anim.Anim,"<none>")) {
            out->hasRoof=true;
            if (!layer.read("RoofProductionAnimDamaged",anim.AnimDamaged)) strcpy_s(anim.AnimDamaged,anim.Anim);
            if (!layer.read("RoofProductionAnimGarrisoned",anim.AnimGarrisoned)) anim.AnimGarrisoned[0]=0;
            anim.x=layer.integer("RoofProductionAnimX",anim.x);
            anim.y=layer.integer("RoofProductionAnimY",anim.y);
            anim.YSort=layer.integer("RoofProductionAnimYSort",anim.YSort);
            anim.ZAdjust=layer.integer("RoofProductionAnimZAdjust",anim.ZAdjust);
            anim.Powered=Layers{src,art,YR_ART_VALUE}.flag("RoofProductionAnimPowered",anim.Powered);
            anim.PoweredLight=Layers{src,art,YR_ART_VALUE}.flag("RoofProductionAnimPoweredLight",anim.PoweredLight);
            anim.PoweredEffect=Layers{src,art,YR_ART_VALUE}.flag("RoofProductionAnimPoweredEffect",anim.PoweredEffect);
            anim.PoweredSpecial=Layers{src,art,YR_ART_VALUE}.flag("RoofProductionAnimPoweredSpecial",anim.PoweredSpecial);
        }
    }

    out->defaultPose=site.defaultPose;
    // Preserve a dock override in either direction, including an art-only
    // opt-in when the global default follows the building's facing.
    if (extended || owners || site.autoUpgrade || site.gap>=0 || !site.docks.empty() ||
        (type.docks>0 && site.defaultPose!=(session.defaults.defaultPose!=0)))
        session.factories.insert_or_assign(type.id,std::move(site));
    return out->hasRoof || out->direction>=0 || out->bib!=2 || out->rows!=2 || out->upgrade;
} catch (...) {return 0;}

int32_t __cdecl Product(const YR_BindSourceV1* src,const char* name,int32_t air,int32_t fallback) {
    const Layers local{src,name};
    if (air) return local.integer("LandingDir",INT_MIN);
    return local.integer("ExitThroughRoof",0,YR_PRESENT) ? local.flag("ExitThroughRoof",fallback!=0) : -1;
}
int32_t __cdecl Country(const YR_BindSourceV1* src,const char* name) {
    return Layers{src,name}.flag("Academy.AllowCountryFilter",false);
}
void __cdecl Training(int32_t id,void* ctx,void (__cdecl *list)(void*,const char*,int32_t)) {
    if (!list || unsigned(id)>=16) return;
    char key[64];
    std::snprintf(key,sizeof(key),"Academy.Country.Types.%d",id); list(ctx,key,0);
    std::snprintf(key,sizeof(key),"Academy.Country.Ignore.%d",id); list(ctx,key,1);
}
int32_t __cdecl Terrain(const YR_BindSourceV1* src,const char* name,int32_t tree) {
    const Layers g{src,"General"},local{src,name};
    const bool move=local.flag("IsPassable",g.flag(tree ? "Tibtree.IsPassable" : "Terrain.IsPassable",false));
    const bool cover=local.flag("CanBeBuiltOn",g.flag(tree ? "Tibtree.CanBeBuiltOn" : "Terrain.CanBeBuiltOn",false));
    return int(move) | (int(cover)<<1);
}
int32_t __cdecl Campaign(const YR_BindSourceV1* src) {return Layers{src,"Basic"}.flag("MCVRedeploys",false);}
int32_t __cdecl Upgrade(int32_t part,int32_t target,int32_t same,int32_t ally,int32_t neutral,int32_t native,int32_t decision) {
    if (decision<0) return 0;
    const auto* site=Find(session.factories,part);
    if (!same) {
        if (!site || (!(neutral && (site->owners&8)) && !(site->owners & (ally ? 2 : 4)))) return 0;
    } else if (site && !(site->owners&1)) return 0;
    return (decision>0 && same) || native || (site && site->hosts.contains(target));
}
int32_t __cdecl Automatic(int32_t action,int32_t combat,int32_t id,int32_t upgrade) {
    auto& on=combat ? session.autoCombat : session.autoCivil;
    if (action==0) return on;
    if (action==1) return on=!on;
    const auto* s=Find(session.factories,id);
    if (action==2) return on && s ? s->gap : -1;
    return s && (s->autoUpgrade || (s->gap>=0 && on)) && upgrade;
}
int32_t __cdecl Landing(const YR_LandingV1* v) {
    if (!v) return 0;
    if (v->carrier>=0) return v->carrier;
    const auto* site=Find(session.factories,v->dock);
    if (v->dock>=0) {
        if (site && unsigned(v->slot)<site->docks.size() && site->docks[v->slot]>=0) return site->docks[v->slot];
        if (!v->production && !(site ? site->defaultPose : session.defaults.defaultPose)) return v->heading;
    }
    if (v->landing!=INT_MIN) return v->landing<0 && !v->airport ? v->current : v->landing&255;
    if (v->production) return session.defaults.productionPose==INT_MIN ? v->pose&255 : session.defaults.productionPose&255;
    if (v->dock>=0) return v->pose;
    // Mix AircraftExt::GetLandingDir uses the global eight-way pose
    // for an unlinked aircraft, even if native cargo heading differs.
    return session.defaults.fieldPose==INT_MIN ? int((uint32_t(v->pose)*32u)&255u) :
        session.defaults.fieldPose&255;
}
int32_t __cdecl Deploy(int32_t enabled,int32_t producer,int32_t gap,int32_t war,int32_t passengers) {
    return enabled && !producer && !gap && !war && !passengers;
}
inline unsigned FormIndex(unsigned direction, unsigned count) noexcept {
    return count ? (((direction+16u/count)&31u)*count)/32u : 0;
}
int TurretStage(const BuildingOptions& b,int facing,bool low,int frame,int& idle,int& fire,int count) {
    if (!b.turret || unsigned(facing)>=32 || frame<0 || count<=0) return facing;
    int offset=0,span=b.idle;
    if (idle<0 || idle>frame) idle=frame;
    if (fire>frame) fire=-1;
    if (fire>=0) {
        const int length=low ? b.lowFire : b.fire;
        const int tick=(frame-fire)/b.fireRate;
        if (tick<length) {
            const int index=32*(b.idle+b.lowIdle+(low?b.fire:0))+facing*length+tick;
            return index<count ? index : facing;
        }
        fire=-1;
        idle=frame;
    }
    if (low && b.lowIdle) { offset=32*b.idle;span=b.lowIdle; }
    const int index=offset+facing*span+(frame-idle)/b.idleRate%span;
    return index<count ? index : facing;
}
// A zero-initialized opaque object slot holds two encoded frame stamps.
// A negative facing is a successful shot event and never advances idle time.
int32_t __cdecl Validate(uint64_t value) {
    return uint32_t(value)<=0x80000000u && (value>>32)<=0x80000000u;
}
int32_t __cdecl Animation(const BuildingOptions* b,int32_t facing,int32_t low,int32_t frame,uint64_t* state,int32_t count) {
    if (!b || !state || !Validate(*state) || frame<0 || !b->turret ||
        unsigned(b->idle-1u)>=2047 || unsigned(b->lowIdle)>2047 ||
        unsigned(b->fire)>2047 || unsigned(b->lowFire)>2047 ||
        b->idleRate<=0 || b->fireRate<=0) return facing;
    int idle=int(int64_t(uint32_t(*state))-1),shot=int(int64_t(*state>>32)-1);
    int result=facing;
    if (facing<0) {
        // Mix Building/Hooks.cpp only starts a new firing sequence when
        // the previous one is done. Derive this from the saved timestamp,
        // even if no shape was drawn between two shots.
        const int length=low ? b->lowFire : b->fire;
        if (length && (shot<0 || shot>frame || (frame-shot)/b->fireRate>=length))
            shot=frame;
    }
    else result=TurretStage(*b,facing,low!=0,frame,idle,shot,count);
    *state=uint64_t(1LL+idle)|(uint64_t(1LL+shot)<<32);
    return result;
}
int32_t __cdecl Capture(const PH_FacilityRulesV1* self,const PH_FacilityRulesV1* site,int32_t neutral) {
    if (neutral && self && (self->present&256u) && self->engineer_ignore_neutral) return 0;
    const auto* v=site && (site->present&128u) ? site : self;
    return v && (v->present&128u) ? std::max(0,v->engineer_capture_delay) : 0;
}
int32_t __cdecl Charge(const SiteRules* site,int64_t level,int32_t grid,int32_t firing) {
    const int keep=site ? site->online : 2,charge=site ? site->charge : 1;
    if (!firing) return keep>=0 && level>=keep;
    return charge>=0 && ((keep>=0 && level>=int64_t(keep)+charge) || (grid && level>=charge));
}
int32_t __cdecl Level(const YR_BindSourceV1* src,const char* name) {
    return Layers{src,name}.integer("ElectricAssaultLevel",1);
}
int32_t __cdecl Service(const PH_FacilityRulesV1* r,int32_t native) {
    return r && (r->present&8u) ? int(std::clamp(r->units_repair_rate*900.,-1.,2147483647.)) : native;
}
void __cdecl Repair(const PH_FacilityRulesV1* rules,int32_t price,int32_t health,int32_t infantry,double rate,int32_t* step,int32_t* cost) {
    if (!rules || !(rules->present&0x70u) || !step || !cost) return;
    const auto& r=*rules;
    if (r.present&16u) *step=std::max(1,r.units_repair_step);
    const double percent=(r.present&32u) ? r.units_repair_percent : rate;
    const bool pay=(r.present&64u) ? r.units_use_repair_cost!=0 : !infantry;
    *cost=pay ? int(std::clamp(double(price)*(*step)/std::max(1,health)*percent,1.,2147483647.)) : 0;
}
double __cdecl Factor(const SiteRules* b,const SiteRules* u,int32_t bunker,int32_t rof,double fallback) {
    if (!bunker) return b && (b->fields&(rof?16u:8u)) ? (rof ? b->occupyROF : b->occupyDamage) : fallback;
    const double factor=b && (b->fields&(rof?64u:32u)) ? (rof ? b->bunkerROF : b->bunkerDamage) : fallback;
    return u ? factor*(rof ? u->extraROF : u->extraDamage) : factor;
}

void __cdecl Healing(int32_t infantry,int32_t passive,int32_t controlled,int32_t sources,YR_HealPlanV1* out) {
    const int cap=session.healCaps[infantry!=0];
    out->limit=!session.allowPassive && passive ? 0 : cap;
    out->controlled=sources<out->limit && session.shareControl && controlled;
    out->allies=sources<out->limit && session.shareAllies;
}
void __cdecl Pip(int32_t index,int32_t kind,int32_t* frame,int32_t* x,int32_t* y) {
    if (unsigned(index)>2 || kind<1 || kind>2) return;
    const auto& p=session.pips[index];
    *frame=p.frames[kind-1]; *x=p.x; *y=p.y;
}
int Surplus(int native,int base,int drain) {
    if (!session.surplus) return native;
    return session.scale>0 ? int((std::clamp)(double(base)*drain/session.scale,double(INT_MIN),double(INT_MAX))) : base;
}

int32_t __cdecl Sound(const SiteRules* s,int32_t native,int32_t action) {
    if (!s) return native;
    const int sound=action>0 ? s->up : action<0 ? s->down : s->sell;
    return sound==-2 ? native : sound;
}

const char* __cdecl Voice(int32_t owner) {
    const auto* id=owner ? session.capture : session.lost;
    return *id ? id : "EVA_BuildingCaptured";
}
int32_t __cdecl Transfer(int32_t actor,int32_t target,int32_t frame,int32_t delay,int32_t amount,YR_TransferV1* out) {
    const auto* d=Find(session.disks,actor);
    if (!d) d=&session.drain;
    const int interval=d->customPeriod ? d->period : delay;
    if (interval<=0 || frame%interval) return 0;
    const auto* dest=d->income ? Find(session.notices,target) : nullptr;
    const auto& n=d->income ? (dest ? *dest : session.income) : d->notice;
    *out={d->customAmount ? d->amount : amount,d->show,d->target,d->income,
        {d->notice.x,d->notice.y,d->notice.audience},{n.x,n.y,n.audience}};
    return out->request!=0;
}
int32_t __cdecl Effect(int32_t source) {
    const auto* d=Find(session.disks,source);
    return d ? d->animation : -1;
}
void __cdecl Component(const SiteRules* rules,int64_t value,int32_t power,int32_t drain,double scale,int64_t extra,YR_PowerPartV1* out) {
    const auto scaled=[&](int64_t v){return int64_t(std::clamp(std::round(double(v)*scale),-1.e18,1.e18));};
    const bool custom=rules && rules->customAI && rules->aiPower!=power-drain;
    const auto base=custom ? value-power+std::max(0,rules->aiPower) : value;
    const bool enhance=rules ? rules->aiEnhancers!=0 : session.enhanceAI;
    out->supply=scaled(value);
    out->budget=enhance ? (custom ? scaled(base) : out->supply) : base;
    out->loadDelta=custom ? std::max(0LL,-1LL*rules->aiPower)-drain : 0;
    out->extra=extra;
    out->budgetExtra=enhance ? extra : 0;
}
inline int ScaledPower(long long rated, double health, double loss, double added) noexcept {
    if (added==0.) rated=std::clamp(rated,0LL,2147483647LL);
    if (double(rated)+added<=0.) return 0;
    const double scale = loss==1. ? health : 1.-loss+loss*health;
    // Damage applies to rated output only. A negative enhancer and a
    // negative damage multiplier can still produce a positive supply.
    const double scaled = std::trunc(double(rated)*scale);
    const double result = (scale<0. && scaled<0. ? 0. : scaled) + added;
    if (!(result>0.)) return 0;
    return result>=INT_MAX ? INT_MAX : static_cast<int>(result);
}


void __cdecl Mobile(const SiteRules* s,double scale,int64_t extra,YR_PowerPartV1* out) {
    const auto apply=[&](int value) {
        return int64_t(std::clamp(std::round(double(std::max(0,value))*scale)+extra,0.,2147483647.));
    };
    const int power=s ? s->power : 0;
    const int budget=s && s->customAI ? s->aiPower : power;
    out->supply=apply(power);
    out->budget=(s ? s->aiEnhancers : session.enhanceAI) ? apply(budget) : std::max(0,budget);
    out->extra=std::max(0LL,-1LL*power);
    out->loadDelta=std::max(0LL,-1LL*budget)-out->extra;
}

int32_t __cdecl Discount(const YR_SidebarConfigV2* cfg,const char* name,void* ctx,void (__cdecl *visit)(void*,const char*,int32_t)) {
    if (!cfg || !cfg->read || !name || !visit) return -1;
    char text[4096]{};
    auto read=[&](const char* key) {
        text[0]=0;
        bool ok=cfg->read(cfg->context,YR_INI_MAP,name,key,text,sizeof text) ||
            cfg->read(cfg->context,YR_INI_RULES,name,key,text,sizeof text);
        return ok && text[0] && memchr(text,0,sizeof text);
    };
    int cap=-1;
    auto list=[&](const char* key,int deny) {
        if (!read(key)) return;
        // A rules-load pass over just the named exceptions.
        char* next=nullptr;
        for (auto* id=strtok_s(text,", \t",&next);id;id=strtok_s(nullptr,", \t",&next)) {
            visit(ctx,id,deny);
        }
    };
    list("FactoryPlant.AllowTypes",0);
    list("FactoryPlant.DisallowTypes",1);
    if (read("FactoryPlant.MaxCount")) {
        int limit{};
        const auto end=text+strlen(text);
        const auto parsed=std::from_chars(text,end,limit);
        if (parsed.ec==std::errc{} && parsed.ptr==end && limit>=0) cap=limit;
    }
    return cap;
}
int32_t __cdecl Copies(int32_t count,int32_t limit) {return limit>=0 ? std::min(count,limit) : count;}
int32_t __cdecl Accepts(int32_t limited,int32_t included,int32_t excluded) {return (!limited || included) && !excluded;}
int32_t __cdecl Academy(int32_t limited,int32_t included,int32_t excluded) {return Accepts(limited,included,excluded);}
int32_t __cdecl Facing(const BuildingOptions* b,int32_t previous,int32_t (__cdecl *draw)()) {
    if (!b || previous>=0) return previous;
    return b->random && draw ? draw() : b->face;
}
uint32_t __cdecl UpgradeArt(const YR_BindSourceV1* src,const char* image,int32_t slot,uint32_t defaults) {
    if (!src || !src->number || !image || !*image || unsigned(slot)>=3) return defaults;
    const Layers art{src,image,YR_ART_VALUE};
    const auto powered=[&](const char* suffix,uint32_t bit) {
        char name[48];
        std::snprintf(name,sizeof(name),"PowerUp%dPowered%s",slot+1,suffix);
        return art.flag(name,(defaults&bit)!=0) ? bit : 0u;
    };
    return powered("",1) | powered("Light",2) | powered("Effect",4) | powered("Special",8);
}
void __cdecl CaptureArt(const YR_SidebarConfigV2* cfg,const char* name,char* shape,char* palette,uint32_t size) {
    if (!cfg || !cfg->read || !name || !shape || !palette || !size) return;
    const auto read=[&](const char* key,char* out) {
        *out=0;
        if (!cfg->read(cfg->context,YR_INI_MAP,name,key,out,size) &&
            !cfg->read(cfg->context,YR_INI_RULES,name,key,out,size)) { *out=0; return; }
        out[size-1]=0;
        if (!_stricmp(out,"none")) *out=0;
    };
    read("Engineer.CaptureProgress.SHP",shape);
    read("Engineer.CaptureProgress.Palette",palette);
}
}
namespace PhobosDisplay {
bool AllowBuildingLayer(int layer,int id) noexcept {
    if (layer==4) return !session.cardRulesFailed && !session.separateForms.contains(id);
    const auto* site=Find(session.factories,id);
    return layer==3 && site && site->gap>=0 && (site->combat ? session.autoCombat : session.autoCivil);
}
}
const YR_BuildingPolicyV1* BuildingPolicyAPI() {
    static const YR_BuildingPolicyV1 api{sizeof(api),Reset,Begin,Facility,Building,FactoryRules,Product,Country,Training,Terrain,Campaign,
        Upgrade,Automatic,Landing,FormIndex,Deploy,Animation,Validate,Capture,Charge,Level,Service,Repair,Factor,Healing,Pip,Surplus,
        Sound,Voice,Transfer,Effect,Component,ScaledPower,Mobile,Discount,Copies,Accepts,Academy,Facing,CaptureArt,UpgradeArt,
        [](int32_t factory,int32_t cloning)->int32_t { return !factory || cloning; },
        [](int32_t battlefield)->int32_t { return battlefield!=0; }};
    return &api;
}
