// SPDX-License-Identifier: GPL-3.0-or-later
namespace {
static void VerifyAttach(const YR_AttachEffectV1* a,const YR_InterceptorV1* intercept)
{
    Verify(a && a->struct_size>=sizeof(*a) && a->begin && a->bind && a->binding &&
           a->enabled && a->reset && a->rule,"attach effect service and ABI");
    struct Entry { const char *section,*key,*value; uint32_t layer=YR_INI_RULES; };
    static constexpr Entry input[]={
        {"AttachEffectTypes","1","Run"},{"AttachEffectTypes","8","Armor",YR_INI_MAP},
        {"Run","Duration","20"},{"Run","Duration","-1",YR_INI_MAP},
        {"Run","ExperienceMultiplier","175%"},{"Run","SpeedMultiplier","125%"},{"Run","DiscardOn","Move,Firing"},
        {"Run","Cumulative","yes"},{"Run","Cumulative.MaxCount","2"},
        {"Run","Groups","Up"},{"Armor","Groups","Up"},{"Armor","Duration","30"},
        {"UNIT","AttachEffect.AttachTypes","run,Armor"},{"UNIT","AttachEffect.DurationOverrides","4"},
        {"UNIT","Passenger.AttachEffect.AttachTypes","ARMOR"},
        {"UNIT","Interceptor","yes"},{"UNIT","Interceptor.Weapon","1"},{"UNIT","Interceptor.Weapon","3",YR_INI_MAP},
        {"WH","AttachEffect.AttachTypes","Run"},{"WH","AttachEffect.CumulativeSourceMaxCount","1"},
        {"WH","AttachEffect.ReplaceLongerDuration","no"},{"General","AttachEffect.ReplaceLongerDuration","yes"},
        {"ALL","AttachEffect.AttachTypes","Run"},{"ALL","AttachEffect.CumulativeSourceMaxCount","1"},
        {"ALL","AttachEffect.CumulativeRefreshAll","yes"},{"REPLACE","AttachEffect.AttachTypes","Armor"},
        {"WH","AttachEffect.RemoveGroups","up"},{"GUN","AttachEffect.RequiredTypes","RUN"},
        {"GUN","AttachEffect.CheckOnFirer","yes"},{"GUN","AttachEffect.DisallowedGroups","Up"}
    };
    YR_SidebarConfigV2 cfg{};
    cfg.read=[](void*,uint32_t layer,const char* section,const char* key,char* out,uint32_t cap)->int32_t {
        for (auto& e:input) if (layer==e.layer && !_stricmp(section,e.section) && !_stricmp(key,e.key))
            return std::snprintf(out,cap,"%s",e.value);
        return std::snprintf(out,cap,"%s","");
    };
    YR_AttachHasV1 has=[](void*,uint32_t layer,const char* section,const char* key)->int32_t {
        for (auto& e:input) if (layer==e.layer && !_stricmp(section,e.section) && !_stricmp(key,e.key)) return 1;
        return 0;
    };
    YR_ListEntriesV1 keys=[](void*,uint32_t layer,const char* section,YR_EntryVisitV1 visit,void* state){
        for (auto& e:input) if (layer==e.layer && !_stricmp(section,e.section)) visit(state,e.key);
    };
    a->begin(&cfg,has,nullptr);
    Verify(intercept && intercept->configure && intercept->reset && intercept->weapon,"interceptor service");
    intercept->configure(&cfg,"UNIT",has);
    Verify(intercept->weapon("unit")==3 && intercept->weapon("none")==-1,"interceptor map priority and absence");
    intercept->reset();
    Verify(intercept->weapon("UNIT")==-1,"interceptor reset");
    Verify(!a->enabled(),"no partial registry without key service");
    {
        auto damaged=cfg;
        damaged.context=&cfg;
        damaged.read=[](void* ctx,uint32_t layer,const char* section,const char* key,char* out,uint32_t cap)->int32_t {
            if (!_stricmp(section,"Run") && !_stricmp(key,"Duration")) return int32_t(cap)-1;
            if (!_stricmp(section,"General") && !_stricmp(key,"AttachEffect.ReplaceLongerDuration")) return -1;
            return static_cast<YR_SidebarConfigV2*>(ctx)->read(nullptr,layer,section,key,out,cap);
        };
        a->begin(&damaged,has,keys);
        a->bind(&damaged,has,"WH",YR_AE_WARHEAD);
        a->bind(&damaged,has,"REPLACE",YR_AE_WARHEAD);
        auto partial=a->binding("WH",YR_AE_WARHEAD);
        Verify(a->enabled()==1 && !a->rule("Run") && a->rule("Armor") && partial && !partial->add.count &&
            partial->remove.count==1 && !strcmp(partial->remove.items[0].name,"Armor") &&
            !a->binding("REPLACE",YR_AE_WARHEAD),"reject truncated definitions and inherited edits without dangling groups");
    }
    a->begin(&cfg,has,keys);
    auto* r=a->rule("RUN");
    Verify(a->struct_size>=sizeof(YR_AttachPlansV1),"attach extension tail");
    const auto* plans=reinterpret_cast<const YR_AttachPlansV1*>(a);
    Verify(plans->insert && plans->experience && r &&
        plans->insert("Run",0,-1,-1,0,0)==1 &&
        plans->insert("Run",2,2,4,0,0)==0 &&
        plans->insert("Run",2,2,4,1,1)==1 &&
        plans->insert("Armor",1,1,4,1,1)==2 &&
        plans->insert("Armor",0,0,4,0,0)==0,"stack cap, protected lease and non-stack refresh");
    Verify(r->experience==1.75 && plans->experience("Run",2,r->experience)==3.5 &&
        plans->experience("Run",0,2)==0 && plans->experience("Run",2,0)==0 &&
        plans->experience("Run",2,-1)<0 && plans->experience(nullptr,2,1)<0,
        "ordered fold, zero factors and invalid arguments");
    const double maxExperience=(std::numeric_limits<double>::max)();
    Verify(plans->experience("Run",maxExperience,1.75)==maxExperience &&
        plans->experience("Run",maxExperience,.5)==maxExperience*.5 &&
        plans->experience("Run",1.,std::numeric_limits<double>::infinity())<0,
        "experience fold saturates finite product and declines nonfinite input");
    Verify(a->enabled()==2 && r && r->duration==-1 && r->speed==1.25 && r->limit==2 &&
           r->discard==(YR_AE_FIRE|YR_AE_MOVING),"effect definitions, case and map overrides");
    Verify(r->struct_size>=sizeof(YR_AttachGroupedRuleV1),"group metadata size");
    const auto& grouped=*reinterpret_cast<const YR_AttachGroupedRuleV1*>(r);
    Verify(grouped.groups && grouped.group_count==1 && !std::strcmp(grouped.groups[0],"Up"),
           "effect group metadata is available to the host");
    a->bind(&cfg,has,"UNIT",YR_AE_UNIT);
    a->bind(&cfg,has,"WH",YR_AE_WARHEAD);
    a->bind(&cfg,has,"GUN",YR_AE_WEAPON);
    auto* unit=a->binding("unit",YR_AE_UNIT);
    auto* wh=a->binding("wh",YR_AE_WARHEAD);
    auto* gun=a->binding("gun",YR_AE_WEAPON);
    Verify(unit && unit->add.count==2 && unit->add.items[1].duration==4 && unit->passenger.count==1 &&
        !strcmp(unit->passenger.items[0].name,"Armor"),"passenger and duration list fallback");
    Verify(a->struct_size>=sizeof(YR_AttachDecisionsV1) && wh && wh->add.count==1,"candidate tail");
    const auto decide=reinterpret_cast<const YR_AttachDecisionsV1*>(a)->decide;
    YR_AttachCandidateV1 facts{sizeof(facts),"Run",wh,wh->add.items,1,2,5,1,1,1,10};
    Verify(decide && decide(&facts)==0,"source cap does not shorten");
    YR_AttachTimingV1 timed{facts,5};
    timed.base.struct_size=sizeof(timed);
    Verify(decide(&timed.base)==2 && decide(&facts)==0,"pending delay is not active duration");
    timed.pending=10;
    Verify(decide(&timed.base)<0,"invalid wait declined");
    timed.base.remaining=-1;
    Verify(decide(&timed.base)==2,"permanent signed comparison");
    facts.duration=10;
    Verify(decide(&facts)==2,"equal remaining refresh");
    facts.source_count=0;facts.eligible_count=0;facts.remaining=0;facts.same_source=0;
    Verify(decide(&facts)==1,"other source may add");
    facts.source_count=1;
    Verify(decide(&facts)==0,"no eligible layer protected");
    facts.struct_size--;
    Verify(decide(&facts)<0,"short candidate");
    facts.struct_size++;facts.binding=nullptr;
    Verify(decide(&facts)<0,"synthesized binding");
    a->bind(&cfg,has,"ALL",YR_AE_WARHEAD);
    facts.binding=a->binding("ALL",YR_AE_WARHEAD);
    facts.item=facts.binding->add.items;facts.eligible_count=1;facts.remaining=20;facts.same_source=1;
    Verify(decide(&facts)==3,"source limit refresh all without new layer");
    a->bind(&cfg,has,"REPLACE",YR_AE_WARHEAD);
    facts.binding=a->binding("REPLACE",YR_AE_WARHEAD);
    facts.item=facts.binding->add.items;facts.effect="Armor";facts.limit=1;
    Verify(decide(&facts)==2,"global replace longer");
    facts.item=wh->add.items;
    Verify(decide(&facts)<0,"unrelated item");
    Verify(wh && wh->remove.count==2 && gun && gun->self && gun->required.count==1 &&
        gun->blocked.count==2 && !a->binding("unit",YR_AE_WEAPON),"effect group expansion and source kind");
    auto broken=cfg;
    broken.read=[](void*,uint32_t,const char*,const char* key,char* out,uint32_t cap)->int32_t {
        if (!strcmp(key,"AttachEffect.AttachTypes")) return std::snprintf(out,cap,"Run");
        if (!strcmp(key,"Passenger.AttachEffect.AttachTypes")) {
            std::snprintf(out,cap,"Armor");
            return int(cap)-1;
        }
        return 0;
    };
    a->bind(&broken,has,"UNIT",YR_AE_UNIT);
    Verify(!a->binding("unit",YR_AE_UNIT) && a->binding("wh",YR_AE_WARHEAD)==wh,
        "truncated passenger input retires only the affected binding");
    a->bind(&cfg,has,"UNIT",YR_AE_UNIT);
    Verify(a->binding("unit",YR_AE_UNIT) && a->binding("unit",YR_AE_UNIT)->passenger.count==1,
        "passenger rebind recovers");
    a->reset();
    Verify(!a->enabled() && !a->rule("RUN") && !a->binding("WH",YR_AE_WARHEAD),"attach reset clears borrowed views");
    auto shared=cfg;
    shared.read=[](void*,uint32_t src,const char* section,const char* key,char* out,uint32_t cap)->int32_t {
        auto* v="";
        if (!_stricmp(section,"AETypes")) v="Cold";
        if (!_stricmp(section,"AttachEffectTypes")) v="Legacy";
        if (!_stricmp(section,"Cold") && !_stricmp(key,"Delay.Init")) v="4";
        if (!_stricmp(section,"Cold") && !_stricmp(key,"SpeedMultiplier")) v="150%";
        if (!_stricmp(section,"Unit") && !_stricmp(key,"AE.AttachTypes")) v="Cold,Legacy";
        if (!_stricmp(section,"Unit") && !_stricmp(key,"AttachEffect.AttachTypes")) v="Cold";
        return std::snprintf(out,cap,"%s",v);
    };
    auto present=+[](void*,uint32_t src,const char*,const char* key)->int32_t {
        return src==YR_INI_RULES && !_stricmp(key,"AE.AttachTypes");
    };
    a->begin(&shared,present,[](void*,uint32_t src,const char* section,YR_EntryVisitV1 visit,void* ctx){
        if (src==YR_INI_RULES && (!_stricmp(section,"AETypes") || !_stricmp(section,"AttachEffectTypes"))) visit(ctx,"1");
    });
    const auto* cold=a->rule("cold");
    const auto* legacy=a->rule("Legacy");
    Verify(cold && cold->struct_size>=sizeof(YR_AttachUnifiedRuleV1) && cold->duration==-1 &&
        cold->speed==1.5 && reinterpret_cast<const YR_AttachUnifiedRuleV1*>(cold)->unified &&
        reinterpret_cast<const YR_AttachUnifiedRuleV1*>(cold)->initial==4 &&
        legacy && legacy->struct_size>=sizeof(YR_AttachUnifiedRuleV1) && !legacy->duration &&
        !reinterpret_cast<const YR_AttachUnifiedRuleV1*>(legacy)->unified,
        "explicit shared marker and legacy defaults");
    a->bind(&shared,present,"Unit",YR_AE_UNIT);
    auto* mixed=a->binding("Unit",YR_AE_UNIT);
    Verify(mixed && mixed->add.count==2 && mixed->add.items[0].delay==-1 &&
        mixed->add.items[1].delay==0,"one mixed binding, legacy loop unchanged");
    a->reset();
}
}
