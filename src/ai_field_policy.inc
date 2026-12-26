// SPDX-License-Identifier: GPL-3.0-or-later
#include "ai_field_api.h"
#include "ai_support.h"
#include "ai_assault.h"
#include "ai_map_role.h"
#include "ai_garrison.h"
#include "ai_spacing.h"
#include "task_state.h"
namespace {
int32_t __cdecl FieldSettings(const YR_SidebarConfigV2* cfg,PH_FieldSettingsV1* out) {
    if (!cfg || !cfg->read || !out) return 0;
    const auto tasks=PhobosTasks::Settings::Read(*cfg);
    const PhobosRules::Rules ai{*cfg,"AI"};
    PhobosAI::Support s;s.bind(ai);PhobosAI::Garrison g;g.bind(ai);PhobosAI::Spacing d;d.bind(ai);
    *out={int(tasks.mode),int(tasks.diagnostics),int(tasks.trace),tasks.scan,tasks.interval,
        int(tasks.arbitrate),tasks.submits,tasks.reserve,tasks.candidates,tasks.factories,tasks.ageStep,tasks.ageLimit,
        int(s.enabled),int(s.deploy),s.radius,s.naval,s.chase,s.seaChase,s.quiet,s.duration,s.responders,
        int(g.enabled),g.limit,int(d.reactive),d.quiet,d.reserve,
        ai.number("AI.Strategy.AssaultPeriod",0,0,180000),ai.number("AI.Strategy.ScanBudget",12,1,64),
        ai.flag("AI.Strategy.ForwardBases",0),ai.flag("AI.Strategy.RescueControlled",0),ai.flag("AI.Strategy.AvoidControl",0),
        ai.flag("AI.MapAdaptation",0),ai.real("AI.MapAdaptation.NavalWeight",2.,1.,16.),ai.real("AI.MapAdaptation.AntiAirWeight",1.5,1.,16.),tasks.probe,d.predict,d.lookAhead};
    return 1;
}
int32_t __cdecl GarrisonPlans(const YR_SidebarConfigV2* cfg,const char* building,int32_t tank,int32_t capacity,
    void* context,PH_AIResolveV1 unit,PH_AICountryV1 country,PH_AIPlanSinkV1 sink) {
    if (!cfg || !cfg->read || !building || !unit || !country || !sink || capacity<1) return 0;
    char names[1025]{};using G=PhobosAI::Garrison;
    if (G::field({*cfg,building},"AI.GarrisonDefense.Plans",names)!=YRpp::Ini::Result::Applied) return 0;
    int count=0;
    const bool valid=G::tokens(names,[&](auto name) {
        if (name.size()>=128) return false;
        char id[128]{};memcpy(id,name.data(),name.size());G::Plan plan{};
        const PhobosRules::Rules section{*cfg,id};
        const auto copy=[](auto token,char (&buffer)[128]) {
            if (token.empty() || token.size()>=sizeof(buffer)) return false;
            memcpy(buffer,token.data(),token.size());buffer[token.size()]=0;return true;
        };
        if (G::compile(section,capacity,tank!=0,[&](auto token) {char text[128]{};return copy(token,text) ? country(context,text):-1;},
            [&](auto token,bool vehicle) {char text[128]{};return copy(token,text) ? unit(context,text,vehicle):-1;},plan)!=G::Error::None) return false;
        PH_GarrisonPlanV1 result{};result.count=int(plan.size);result.total=plan.total;result.roles=plan.roles;
        result.allowed=plan.allowed;result.priority=section.number("Priority",0,INT_MIN,INT_MAX);
        for (unsigned i=0;i<plan.size;++i) result.entries[i]={plan.entries[i].type,plan.entries[i].count};
        if (sink(context,&result)!=1) return false;
        ++count;return true;
    });
    return valid ? count:-1;
}
PhobosAI::Support FieldSupport(const PH_FieldSettingsV1& f) {
    PhobosAI::Support s;s.enabled=f.support!=0;s.deploy=f.combat_deploy!=0;s.radius=f.radius;s.naval=f.naval_radius;
    s.chase=f.chase;s.seaChase=f.naval_chase;s.quiet=f.quiet;s.duration=f.duration;s.responders=f.responders;return s;
}
int32_t __cdecl SupportOffer(const PH_FieldSettingsV1* f,const PH_SupportIncidentV1* i,int32_t assigned,int32_t ready,int32_t range) {
    if (!f || !i) return 0;
    return FieldSupport(*f).offer({{i->protect_x,i->protect_y},{i->attacker_x,i->attacker_y},i->frame,i->last_damage,
        i->active!=0,i->hostile!=0,i->visible!=0,i->victim_alive!=0,i->victim_ours!=0,i->sea!=0,
        i->discovered_sea!=0,i->cross_domain!=0},assigned,ready!=0,range!=0);
}
int32_t __cdecl SupportReview(const PH_FieldSettingsV1* f,const PH_SupportOrderV1* o,int32_t threat) {
    if (!f || !o) return 1;
    return int(FieldSupport(*f).review({{o->protect_x,o->protect_y},{o->home_x,o->home_y},{o->unit_x,o->unit_y},
        {o->target_x,o->target_y},o->now,o->started,o->active!=0,o->same_task!=0,o->live_target!=0,
        o->in_range!=0,o->sea!=0,o->air!=0},threat!=0));
}
int32_t __cdecl ArbitrateTask(const PH_FieldSettingsV1* f,const PH_TaskWalletV1* w,const PH_TaskOfferV1* o) {
    if (!f || !w || !o || unsigned(o->source)>unsigned(PhobosTasks::Source::Repair)) return -1;
    PhobosTasks::Settings s;s.mode=PhobosTasks::Mode(f->mode);s.arbitrate=f->arbitrate!=0;
    s.reserve=f->reserve;s.ageStep=f->age_step;s.ageLimit=f->age_limit;
    PhobosTasks::Winner win;
    return win.consider(s,{w->money,w->unpaid,w->promised,w->fragile!=0},
        {PhobosTasks::Source(o->source),o->recovery!=0,o->air_defense!=0,o->attacked!=0,o->cost,o->startup,o->age,o->credit}) ? win.score:-1;
}
}
namespace {
int32_t __cdecl AssaultWave(const PH_FieldSettingsV1* f,int32_t frame,int32_t slot,int32_t roster,int32_t epoch) {
    if (!f) return -1;PhobosAI::Assault a;a.period=f->assault_period;a.budget=f->assault_budget;
    if (a.period>0 && a.period<600) a.period=600;
    return a.wave(frame,slot,roster,epoch,f->mode==2);
}
int32_t __cdecl TypeOptions(const YR_SidebarConfigV2* c,const char* name,double* spacing,int32_t* deploy) {
    if (!c || !c->read || !name || !spacing || !deploy) return 0;
    const PhobosRules::Rules type{*c,name};*spacing=type.real("AI.Defense.MinSpacing",0.,0.,64.);
    *deploy=type.flag("AI.CombatDeploy",0);return 1;
}
int32_t __cdecl MapWeight(const PH_FieldSettingsV1* f,int32_t native,int32_t roles,int32_t known,int32_t island) {
    if (!f) return native;PhobosAI::MapRole p;p.enabled=f->map_adapt!=0;p.naval=f->naval_weight;p.antiAir=f->air_weight;
    return p.weight(native,unsigned(roles),f->mode==2,known!=0,island!=0);
}
}
namespace {
int32_t __cdecl FieldSettingsLegacy(const YR_SidebarConfigV2* c,PH_FieldSettingsV1* out) {
    if (!out) return 0;
    PH_FieldSettingsV1 full{};const auto result=FieldSettings(c,&full);
    if (result==1) std::memcpy(out,&full,offsetof(PH_FieldSettingsV1,probe));
    return result;
}
}
extern "C" const PhobosAIFieldV1* PhobosAIFieldLegacyAPI() {
    static constexpr PhobosAIFieldV1 api{sizeof(api),1,FieldSettingsLegacy,GarrisonPlans,SupportOffer,SupportReview,ArbitrateTask,AssaultWave,TypeOptions,MapWeight};
    return &api;
}
extern "C" const PhobosAIFieldV1* PhobosAIFieldAPI() {
    static constexpr PhobosAIFieldV1 api{sizeof(api),1,FieldSettings,GarrisonPlans,SupportOffer,SupportReview,ArbitrateTask,AssaultWave,TypeOptions,MapWeight};
    return &api;
}
