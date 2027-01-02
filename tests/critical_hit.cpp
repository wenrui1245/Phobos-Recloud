// SPDX-License-Identifier: GPL-3.0-or-later
// Real DLL consumer test. Links only the public SDK; no production .inc is
// compiled into the test and the legacy p07 suite is not a dependency.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "extension.h"
#include "yrpp_a_api.h"
#include "yrpp_a_actions_api.h"
#include "yrpp_a_sync_api.h"
#include "yrpp_a_refs_api.h"
#include "techno_ref_api.h"
#include "yrpp_b_api.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
namespace {
static_assert(sizeof(YR_BEventV1)==192 && offsetof(YR_BEventV1,data)==112);
using LegacyTriggerPlan=decltype(YR_BEventV1{}.data.trigger_plan);
static_assert(offsetof(YR_BCriticalPlanV1,firepower)==sizeof(LegacyTriggerPlan));
static_assert(offsetof(YR_BCriticalPlanV1,samples)==offsetof(LegacyTriggerPlan,samples));
static_assert(offsetof(YR_BCriticalPlanV1,incoming)==offsetof(LegacyTriggerPlan,incoming));
static_assert(sizeof(YR_BCritOperationsV1)==sizeof(YR_BOrderedLayersV1)+3*sizeof(void*));
unsigned checks;
void Check(bool ok,const char* text) {++checks;if (!ok) {std::fprintf(stderr,"FAIL critical: %s\n",text);std::exit(1);}}
struct Input {
    std::map<std::pair<std::string,std::string>,std::string> rows;
    void set(const char* key,const char* value,const char* section="Crit") {rows[{section,key}]=value;}
    static int32_t __cdecl Read(void* ctx,uint32_t layer,const char* section,const char* key,char* out,uint32_t cap) {
        if (layer!=YR_INI_RULES) return 0;
        const auto& rows=static_cast<Input*>(ctx)->rows;const auto it=rows.find({section,key});
        return std::snprintf(out,cap,"%s",it==rows.end() ? "" : it->second.c_str());
    }
};
struct Entry {const void* data;uint32_t bytes;};
std::map<std::string,Entry> tables;
const void* __cdecl Find(void*,const char* id,uint32_t version,uint32_t bytes) {
    const auto it=tables.find(id);return version==1 && it!=tables.end() && bytes<=it->second.bytes ? it->second.data : nullptr;
}
int32_t __cdecl Publish(void*,const char*,uint32_t,const void*,uint32_t) {return 0;}
YR_SimModuleV1 module{};
YR_BCallbackV1 trigger{};void* triggerUser{};
YR_ModulesV1 modules{sizeof(modules)};
YR_ModuleSyncV1 sync{sizeof(sync)};
YR_ActionsV1 actions{sizeof(actions)};
YR_BEventsV1 events{sizeof(events)};
YR_BCritOperationsV1 critical{};
auto& ops=critical.base.base;
YR_TechnoReaderV1 reader{sizeof(reader)};
int health=100,victimRank=0,firerRank=0;bool allied=false,neutral=false,live=true;
double aeMultiplier=1.,aeExtra=0.,lastBase=-1.,contextChance=0.;int chanceCalls=0;bool contextKnown=false,aeAccept=true;
struct Blast {double values[2]{};unsigned used{};double chance{};bool hasChance{};};
Blast* currentBlast{};bool dummyAvailable=true;
const std::array<const char*,4> warheads{"Crit","Other","NoCrit","Return"};
void Setup() {
    modules.subscribe=[](const YR_SimModuleV1* value)->int32_t {module=*value;return 1;};
    sync.enable=[](const YR_SyncOptionsV1*)->int32_t {return 1;};
    actions.parameters=[](uint64_t,uint32_t,YR_ParameterQueryV1)->int32_t {return 1;};
    actions.movement=[](uint32_t,int32_t)->int32_t {return 1;};
    actions.fast_board=[](int32_t)->int32_t {return 1;};
    actions.survivors=[](uint32_t)->int32_t {return 1;};
    actions.jet_tilt=[](const YR_JetTiltV1*)->int32_t {return 1;};
    actions.catalog=[](int kind,int slot,char* out,uint32_t cap)->int32_t {
        if (kind!=YR_TYPE_WARHEAD) return slot==-1 ? 0 : -1;
        if (slot==-1) return int(warheads.size());
        if (unsigned(slot)>=warheads.size()) return -1;
        return std::snprintf(out,cap,"%s",warheads[slot])>0 ? 1 : -1;
    };
    events.subscribe=[](uint32_t stage,int32_t,uint64_t,YR_BCallbackV1 cb,void* user)->uint64_t {
        if (stage==YR_B_TRIGGER_PLAN) {trigger=cb;triggerUser=user;}
        return uint64_t(stage)+100;
    };
    events.unsubscribe=[](uint64_t)->int32_t {return 1;};
    ops.struct_size=sizeof(critical);
    ops.asset=[](uint64_t generation,int kind,const char* name,int id)->int32_t {
        if (generation!=19) return -1;
        if (kind==YR_TYPE_BULLET) return dummyAvailable && name && !std::strcmp(name,"<none>") ? 0 : -1;
        if (kind==YR_TYPE_ANIM) return name && name[0]>='A' && name[0]<='C' && !name[1] ? name[0]-'A' : -1;
        if (kind!=YR_TYPE_WARHEAD) return -1;
        if (!name) return id>=100 && id<104 ? id-100 : -1;
        for (unsigned i=0;i<warheads.size();++i) if (!_stricmp(name,warheads[i])) return int(i);
        return -1;
    };
    ops.actor=[](const YR_TechnoRefV1* ref,int,YR_BActorV1* out)->int32_t {
        const unsigned cap=out->struct_size;
        if (cap<sizeof(YR_BLauncherV1) || !live) return 0;
        const bool target=ref->id!=8;
        YR_BActorStateV1 a{};
        a.launcher.base.struct_size=cap>=sizeof(a) ? sizeof(a) : sizeof(a.launcher);
        a.launcher.base.owner=target ? YR_BHouseV1{3,4,19}:YR_BHouseV1{1,2,19};
        a.launcher.base.strength=target ? health : 100;a.maximum=100;a.active=1;
        a.rank=target ? victimRank : firerRank;a.launcher.firepower=3.;a.launcher.veteran=2.;
        std::memcpy(out,&a,cap>=sizeof(a) ? sizeof(a) : sizeof(a.launcher));return 1;
    };
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1* out)->int32_t {
        const unsigned cap=out->struct_size;*out={};out->struct_size=cap;out->owner={3,4,19};out->allied=allied;
        if (cap>=sizeof(YR_BTargetDetailsV1)) reinterpret_cast<YR_BTargetDetailsV1*>(out)->verses_nonzero=1;
        return 1;
    };
    critical.crit_chance=[](const YR_TechnoRefV1*,int,double base,double* result)->int32_t {
        ++chanceCalls;lastBase=base;if(!aeAccept)return 0;*result=base*aeMultiplier+aeExtra;return 1;
    };
    critical.critical_context=[](int field,double* result)->int32_t {
        if (field==1) {*result=6.;return 1;}
        if(contextKnown){*result=contextChance;return 1;}
        if(currentBlast && currentBlast->hasChance){*result=currentBlast->chance;return 1;}
        return 0;
    };
    critical.set_critical_rule=[](uint64_t subscription,int32_t index,uint32_t modes)->int32_t {
        Check(subscription && index>=-1 && modes<=7,"indexed native critical rule declaration");return 1;
    };
    reader.read=[](const YR_TechnoRefV1* ref,int,YR_TechnoSnapshotV1* out)->int32_t {
        out->type_index=ref->id==8 ? 0 : 1;out->strength=ref->id==8 ? 100 : health;return YR_TECHNO_OK;
    };
    reader.read_owner=[](const YR_TechnoRefV1*,YR_OwnerInfoV1* out)->int32_t {
        out->flags=neutral ? YR_OWNER_NEUTRAL_ID : 0;return YR_TECHNO_OK;
    };
    tables[YR_MODULES_SERVICE]={&modules,sizeof(modules)};tables[YR_MODULE_SYNC_SERVICE]={&sync,sizeof(sync)};
    tables[YR_ACTIONS_SERVICE]={&actions,sizeof(actions)};tables[YR_B_EVENTS_SERVICE]={&events,sizeof(events)};
    tables[YR_B_OPERATIONS_SERVICE]={&ops,sizeof(critical)};tables[YR_TECHNO_READER_SERVICE]={&reader,sizeof(reader)};
}
struct Reply {int code=YR_B_PASS;std::vector<YR_BPayloadV1> rows;unsigned samples{},shared{};};
Reply Invoke(YR_BEventV1 e,Blast& blast,std::initializer_list<double> offered={.25,.8}) {
    auto* previousBlast=currentBlast;currentBlast=&blast;
    YR_BReplyV1 out{sizeof(out)};Reply result;auto code=trigger(triggerUser,&e,&out);
    if (code==YR_B_STOP && out.value==YR_B_REQUEST_ROLLS) {
        Check(out.count<=2 && out.dx>=0 && out.dx<=3 && !out.actions,"bounded probability request");
        double draws[2]{};auto next=offered.begin();result.shared=unsigned(out.dx);
        for (unsigned i=0;i<out.count;++i) {
            if (!(unsigned(out.dx)&(1u<<i)) || !(blast.used&(1u<<i))) {
                Check(next!=offered.end(),"sampler has expected draw");draws[i]=*next++;++result.samples;
                if (unsigned(out.dx)&(1u<<i)) {blast.values[i]=draws[i];blast.used|=1u<<i;}
            } else draws[i]=blast.values[i];
        }
        e.current=YR_B_ROLLS_READY;e.data.trigger_plan.samples=draws;e.data.trigger_plan.count=out.count;
        out={sizeof(out)};code=trigger(triggerUser,&e,&out);
    }
    result.code=code;
    if ((code==YR_B_SET || code==YR_B_STOP) && out.count && out.actions) result.rows.assign(out.actions,out.actions+out.count);
    if (!result.rows.empty() && result.rows.back().action==YR_B_CRIT_CONTEXT) {
        blast.chance=result.rows.back().vx;blast.hasChance=true;
    }
    currentBlast=previousBlast;return result;
}
YR_BEventV1 Hit(unsigned flags=YR_B_CRIT_PROTOCOL) {
    YR_BEventV1 e{sizeof(e)};e.stage=YR_B_TRIGGER_PLAN;e.kind=YR_B_BEFORE_HIT;e.owner={1,2,19};
    e.actor={19,44,8,YR_TECHNO_UNIT};e.target={19,45,9,YR_TECHNO_UNIT};e.position={512,768,0};
    e.data.trigger_plan.warhead=100;e.data.trigger_plan.weapon=-1;e.data.trigger_plan.damage=50;
    e.data.trigger_plan.victim_owner={3,4,19};e.data.trigger_plan.flags=flags;return e;
}
const YR_BPayloadV1* Damage(const Reply& r) {
    for (const auto& row:r.rows) if ((row.action&~YR_B_CRITICAL)==YR_B_DIRECT ||
        (row.action&~YR_B_CRITICAL)==YR_B_SPLASH || (row.action&~YR_B_CRITICAL)==YR_B_FULL_WARHEAD) return &row;
    return nullptr;
}
unsigned Art(const Reply& r,unsigned action) {return unsigned(std::count_if(r.rows.begin(),r.rows.end(),[&](auto& a){return a.action==action;}));}
}
int wmain(int argc,wchar_t** argv) {
    Check(argc==2,"usage: yr_phobos_crit <Phobos-x64.dll>");Setup();
    const auto dll=LoadLibraryW(argv[1]);Check(dll!=nullptr,"load real DLL");
    const auto query=reinterpret_cast<YR_ExtensionQuery>(GetProcAddress(dll,YR_EXTENSION_QUERY_EXPORT));
    const auto services=reinterpret_cast<YR_ExtensionServicesQuery>(GetProcAddress(dll,YR_SERVICES_QUERY_EXPORT));
    Check(query && services,"real exports");const auto* api=query(2);const auto* hooks=services(1);
    Check(api && hooks && hooks->connect && hooks->disconnect,"services ABI");
    YR_ExtensionHostV1 host{sizeof(host),2};void* state{};Check(!api->start(&host,&state),"start");
    YR_ServicesV1 registry{sizeof(registry),1,nullptr,Publish,Find};
    Check(!hooks->publish(state,&registry),"publish");Check(!hooks->connect(state,&registry),"connect real simulation");
    Check(module.configure && trigger && triggerUser,"actual configure and HitOrderDecision callbacks");
    Input input;
    auto configure=[&] {
        health=100;victimRank=firerRank=0;allied=neutral=false;live=true;aeMultiplier=1.;aeExtra=0.;contextKnown=false;aeAccept=true;dummyAvailable=true;
        module.configure(module.user,nullptr,0,-1,nullptr);
        YR_SidebarConfigV2 cfg{};cfg.context=&input;cfg.read=Input::Read;
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,0,"Firer");
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,1,"Victim");
    };
    auto defaults=[&] {input.rows.clear();input.set("Crit.Chance",".25");input.set("Crit.ExtraDamage","19");};
    defaults();configure();auto e=Hit();Blast b;
    auto r=Invoke(e,b);Check(Damage(r) && Damage(r)->damage==19 && (Damage(r)->action&YR_B_CRITICAL),"actual critical damage at inclusive chance boundary");
    Check(r.samples==1 && r.shared==1,"default shared probability");
    auto second=Invoke(e,b,{.99});Check(Damage(second) && !second.samples,"same blast reuses probability for another victim");
    Blast miss;r=Invoke(e,miss,{.251});Check(!Damage(r),"probability miss");
    e.data.trigger_plan.flags|=YR_B_CRIT_IN_APPLY;Blast recursive;r=Invoke(e,recursive);Check(!Damage(r) && !r.samples,"same-warhead recursive suppression precedes per-target sample");
    e=Hit();victimRank=1;
    defaults();input.set("ImmuneToCrit","yes","Victim");configure();Blast immune;r=Invoke(e,immune);Check(!Damage(r) && r.samples==1,"type immunity tested after chance draw");
    defaults();input.set("VeteranAbilities","CRITIMMUNE","Victim");configure();victimRank=2;Blast elite;r=Invoke(e,elite);Check(!Damage(r),"veteran immunity remains at elite");
    defaults();input.set("VeteranAbilities","CRITCHANCE","Firer");input.set("VeteranCritChance","2","Firer");configure();firerRank=1;aeMultiplier=2.;aeExtra=.1;Blast veteran;r=Invoke(e,veteran,{.99});
    Check(Damage(r) && lastBase==.5,"veteran chance precedes AE multiply plus additive chance without clamp");
    aeMultiplier=0.;aeExtra=0.;Blast zero;r=Invoke(e,zero);Check(!Damage(r) && !r.samples,"zero adjusted chance consumes no random sample");
    contextKnown=true;contextChance=.5;Blast captured;r=Invoke(e,captured,{.5});
    Check(Damage(r) && lastBase==.5,"captured detonation chance survives AE changes before later victims");contextKnown=false;
    aeAccept=false;aeMultiplier=0.;aeExtra=0.;Blast decline;r=Invoke(e,decline,{.5});
    Check(Damage(r),"declined host modifier preserves veteran-scaled probability");aeAccept=true;
    e=Hit();e.actor={};const int beforeMissing=chanceCalls;Blast missingFirer;r=Invoke(e,missingFirer,{.25});
    Check(Damage(r) && chanceCalls==beforeMissing,"missing firer uses base probability without AE query");e=Hit();
    defaults();input.set("Crit.Chance","0");configure();aeExtra=.5;Blast aeOnly;r=Invoke(e,aeOnly,{.5});Check(Damage(r),"AE extra chance enables zero-base configured critical");
    defaults();input.set("Crit.ApplyChancePerTarget","yes");configure();Blast local;r=Invoke(e,local);second=Invoke(e,local,{.8});Check(Damage(r) && !Damage(second) && r.samples==1 && second.samples==1 && !r.shared,"per-target independent samples");
    defaults();input.set("Crit.ApplyChancePerTarget","yes","CombatDamage");input.set("Crit.ApplyChancePerTarget","no");configure();Blast inherited;r=Invoke(e,inherited);Check(r.shared==1,"warhead explicit false overrides CombatDamage default");
    defaults();input.set("Crit.AffectAbovePercent","25%");input.set("Crit.AffectBelowPercent","50%");configure();health=25;Blast low;r=Invoke(e,low);Check(!Damage(r),"legacy lower HP bound excluded");health=50;Blast high;r=Invoke(e,high);Check(Damage(r),"legacy upper HP bound included");
    defaults();input.set("Crit.AffectBelowPercent","20%");input.set("Crit.AffectsBelowPercent","80%");configure();health=80;Blast modern;r=Invoke(e,modern);Check(Damage(r),"canonical HP spelling overrides legacy spelling");
    defaults();input.set("Crit.Affects","infantry");input.set("Crit.AffectsTarget","land,units");input.set("Crit.AffectsHouses","owner");input.set("Crit.AffectsHouse","enemies");configure();e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_SURFACE);Blast masks;r=Invoke(e,masks);Check(Damage(r),"canonical target and house masks override legacy aliases");
    e.data.trigger_plan.flags|=YR_B_CRIT_WATER;Blast water;r=Invoke(e,water);Check(!Damage(r),"land mask rejects water surface");
    e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_SHIELDED);Blast shield;r=Invoke(e,shield);Check(!Damage(r) && r.samples==1,"only explicitly critical-immune active shield blocks critical");
    defaults();input.set("Crit.AffectsHouse","neutral");configure();neutral=true;e=Hit();Blast neutralHit;r=Invoke(e,neutralHit);Check(Damage(r),"neutral house bit accepts neutral without enemy bit");
    defaults();input.set("Crit.ExtraDamage.ApplyFirepowerMult","yes");configure();e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_FIREPOWER);e.data.critical_plan.firepower=2.5;Blast power;r=Invoke(e,power);Check(Damage(r) && Damage(r)->damage==47,"projectile firepower snapshot uses truncation");
    e=Hit();Blast noBullet;r=Invoke(e,noBullet);Check(Damage(r) && Damage(r)->damage==114,"no-projectile firepower uses current firer plus veteran");
    defaults();input.set("Crit.Warhead","Other");configure();e=Hit();Blast full;r=Invoke(e,full);Check(Damage(r) && (Damage(r)->action&~YR_B_CRITICAL)==YR_B_FULL_WARHEAD && Damage(r)->index==1,"full critical warhead default");
    defaults();input.set("Crit.Warhead","Crit");input.set("Crit.Warhead.FullDetonation","no");configure();Blast self;r=Invoke(e,self);Check(Damage(r) && (Damage(r)->action&~YR_B_CRITICAL)==YR_B_SPLASH && !Damage(r)->index,"self-warhead configuration uses native recursion guard instead of being discarded");
    {
        defaults();std::string many="A";
        for (int i=1;i<33;++i) many+=",B";
        input.set("Crit.AnimList",many.c_str());input.set("Crit.AnimList.CreateAll","yes");
        configure();Blast list;r=Invoke(Hit(),list);
        Check(Art(r,YR_B_CRIT_ANIM)==33 && Damage(r) && Damage(r)->damage==19,
              "all 33 animations precede one critical damage row");
    }
    defaults();input.set("Crit.AnimList","A,B,C");configure();e=Hit();Blast band;r=Invoke(e,band);Check(Art(r,YR_B_CRIT_ANIM)==3 && r.rows.front().index==0 && r.rows.front().damage==2 && r.rows.front().distance==3,"global critical animation defers damage/25 band to the native impact stage");
    defaults();input.set("Crit.AnimList","A,B,C");input.set("Crit.AnimOnAffectedTargets","yes");configure();Blast onTarget;r=Invoke(e,onTarget);Check(Art(r,YR_B_CRIT_ANIM)==1 && r.rows.front().index==0 && r.rows.front().damage==1,"target critical animation defaults to first item");
    input.set("Crit.AnimList.CreateAll","yes");configure();Blast all;r=Invoke(e,all);Check(Art(r,YR_B_CRIT_ANIM)==3 && !r.rows[0].distance && !r.rows[1].distance,"create all keeps each animation unconditional");
    input.set("Crit.AnimList.CreateAll","no");input.set("Crit.AnimList.PickRandom","yes");configure();Blast random;r=Invoke(e,random);Check(Art(r,YR_B_CRIT_ANIM)==3 && r.rows[0].distance==3 && r.rows[2].distance==1,"random animation selection is one host-owned contiguous group");
    defaults();input.set("Crit.AnimList","A,B,C");input.set("EMEffect","yes");configure();Blast em;r=Invoke(e,em);Check(Art(r,YR_B_CRIT_ANIM)==3 && r.rows.front().distance==3,"EMEffect forces random critical animation selection");
    defaults();input.set("Crit.Affects","none");input.set("Crit.AffectsTarget","all");input.set("Crit.AffectsHouses","none");input.set("Crit.AffectsHouse","all");configure();e=Hit();Blast allAlias;r=Invoke(e,allAlias);
    Check(Damage(r),"canonical all is full enum rather than restrictive legacy fallback");
    defaults();input.set("ReturnWarhead","Return");input.set("ReturnWarhead.Chance",".5");input.set("ReturnWarhead.Damage","12");input.set("ReturnWarhead.FullDetonation","no");configure();
    e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_BEGIN);e.target={};Blast mixed;r=Invoke(e,mixed,{.2,.8});
    Check(r.samples==2 && r.shared==3,"BEGIN orders shared crit then shared return before animation RNG");
    e=Hit();r=Invoke(e,mixed);Check(r.samples==0 && r.rows.size()==1 && (r.rows.front().action&YR_B_CRITICAL),"shared return miss and crit hit use their own cached slots");
    // The BEGIN channel layout survives a skipped critical consumer.
    input.set("Crit.SuppressWhenIntercepted","yes");configure();
    for (int reverse=0;reverse<2;++reverse) {
        Blast intercepted;e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_BEGIN);e.target={};
        r=reverse ? Invoke(e,intercepted,{.8,.2}) : Invoke(e,intercepted,{.2,.8});
        Check(r.samples==2 && r.shared==3,"intercept regression begins with two shared channels");
        e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_INTERCEPTED);r=Invoke(e,intercepted);
        Check(!r.samples && (reverse ? (Damage(r) && Damage(r)->damage==12 && !(Damage(r)->action&YR_B_CRITICAL)) : !Damage(r)),
              "suppressed critical preserves the shared return channel");
    }
    input.set("Crit.SuppressWhenIntercepted","no");input.set("Crit.Warhead","Other");configure();
    e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_BEGIN);e.target={};Blast unavailable;r=Invoke(e,unavailable,{.8,.2});
    dummyAvailable=false;e=Hit();r=Invoke(e,unavailable);
    Check(!r.samples && Damage(r) && Damage(r)->damage==12 && !(Damage(r)->action&YR_B_CRITICAL),
          "unavailable critical projectile preserves the shared return channel");
    input.rows.erase({"Crit","Crit.Warhead"});dummyAvailable=true;
    input.set("Crit.ApplyChancePerTarget","yes");configure();e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_BEGIN);e.target={};Blast mixedLocal;r=Invoke(e,mixedLocal,{.2});
    Check(r.samples==1 && r.shared==1,"BEGIN with local crit reserves only shared return");
    e=Hit();r=Invoke(e,mixedLocal,{.8});Check(r.samples==1 && r.rows.size()==1 && !(r.rows.front().action&YR_B_CRITICAL),"local crit follows cached shared return in mixed sampling");
    input.set("Crit.ApplyChancePerTarget","no");input.set("ReturnWarhead.ApplyChancePerTarget","yes");configure();
    e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_BEGIN);e.target={};Blast sharedCritLocalReturn;r=Invoke(e,sharedCritLocalReturn,{.2});
    Check(r.samples==1 && r.shared==1,"BEGIN reserves shared crit before local return");
    e=Hit();r=Invoke(e,sharedCritLocalReturn,{.8});Check(r.samples==1 && r.rows.size()==1 && (r.rows.front().action&YR_B_CRITICAL),"local return follows cached shared crit slot");
    input.set("Crit.ApplyChancePerTarget","yes");configure();e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_BEGIN);e.target={};Blast bothLocal;r=Invoke(e,bothLocal);
    Check(!r.samples,"BEGIN does not sample two local probabilities");
    e=Hit();r=Invoke(e,bothLocal,{.8,.2});Check(r.samples==2 && !r.shared && r.rows.size()==1 && (r.rows.front().action&YR_B_CRITICAL),"both local probabilities draw return before critical");
    // Freeze even a disabled probability, without drawing or displaying art.
    for (const char* initial : {"0","-.5"}) {
        defaults();input.set("Crit.Chance",initial);input.set("Crit.ActiveChanceAnims","A");configure();
        e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_BEGIN);e.target={};Blast frozen;r=Invoke(e,frozen);
        Check(frozen.hasChance && frozen.chance==std::strtod(initial,nullptr) && !r.samples && !Art(r,YR_B_CHANCE_ANIM),
              "nonpositive BEGIN chance is captured without random draws or art");
        aeExtra=1.;const int calls=chanceCalls;e=Hit();r=Invoke(e,frozen);
        Check(!Damage(r) && !r.samples && chanceCalls==calls,"AE gained during blast cannot enable frozen nonpositive critical");
        Blast nextBlast;e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_BEGIN);e.target={};r=Invoke(e,nextBlast,{.25});
        e=Hit();r=Invoke(e,nextBlast);
        Check(Damage(r) && !r.samples,"next blast captures the newly positive AE chance");
    }
    defaults();input.set("Crit.ActiveChanceAnims","A,B");input.set("Crit.SuppressWhenIntercepted","yes");configure();e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_BEGIN|YR_B_CRIT_INTERCEPTED);e.target={};Blast begin;
    r=Invoke(e,begin);Check(Art(r,YR_B_CHANCE_ANIM)==2 && r.samples==1 && !Damage(r),"detonation begin samples shared crit and emits active-chance art without a target even when intercepted");
    e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_INTERCEPTED);r=Invoke(e,begin);Check(!Damage(r) && !Art(r,YR_B_CHANCE_ANIM) && !r.samples,"intercept suppresses per-target critical but not begin art");
    defaults();input.set("ApplyPerTargetEffectsOnDetonate","no");input.set("Crit.SuppressWhenIntercepted","yes");configure();e=Hit();Blast disabled;r=Invoke(e,disabled);Check(!Damage(r) && !r.samples,"detonate-disabled critical skips area hook");
    e=Hit(YR_B_CRIT_PROTOCOL|YR_B_CRIT_RECEIVE|YR_B_CRIT_INTERCEPTED);Blast receive;r=Invoke(e,receive);Check(Damage(r) && r.samples==1 && !r.shared,"receive-damage critical is independent and ignores projectile interception");
    defaults();configure();e=Hit();e.owner={-1,-1,19};Blast ownerless;r=Invoke(e,ownerless);Check(Damage(r) && !Damage(r)->owner.generation,"ownerless critical retains native unowned attribution");
    defaults();input.set("Crit.ExtraDamage","0");input.set("Crit.AnimList","none");input.set("Crit.ActiveChanceAnims","<none>");configure();e=Hit();aeExtra=1.;Blast noCapability;r=Invoke(e,noCapability);
    Check(!Damage(r) && !r.samples && !Art(r,YR_B_CHANCE_ANIM),"explicit none clears animation capability and zero-damage warhead cannot crit");
    // Actual connect negotiation: advertised byte length and table size
    // are independent. Legacy/missing callbacks preserve base Crit behavior.
    const auto contextCallback=critical.critical_context;
    auto legacy=[&](uint32_t advertised,uint32_t declared,bool context) {
        hooks->disconnect(state);trigger=nullptr;triggerUser=nullptr;
        ops.struct_size=declared;tables[YR_B_OPERATIONS_SERVICE].bytes=advertised;
        critical.critical_context=context ? contextCallback : nullptr;
        Check(!hooks->connect(state,&registry) && trigger,"legacy/short critical tail reconnect");
        defaults();configure();aeMultiplier=0.;aeExtra=1.;e=Hit(0);
        Blast old;r=Invoke(e,old,{.5});Check(!Damage(r),"legacy prefix ignores unavailable AE probability service");
        Blast boundary;r=Invoke(e,boundary,{.25});Check(Damage(r) && Damage(r)->action==YR_B_DIRECT,"legacy prefix retains base critical damage action");
    };
    legacy(sizeof(YR_BOrderedLayersV1),sizeof(critical),true);
    legacy(sizeof(critical),sizeof(YR_BOrderedLayersV1),true);
    legacy(sizeof(critical),sizeof(critical),false);
    hooks->disconnect(state);trigger=nullptr;triggerUser=nullptr;tables.clear();api->stop(state);state=nullptr;
    Check(FreeLibrary(dll)!=0,"unload after discarding every borrowed callback");
    std::printf("PASS critical service (%u checks)\n",checks);
}
