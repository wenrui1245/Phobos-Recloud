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
        {"Run","SpeedMultiplier","125%"},{"Run","DiscardOn","Move,Firing"},
        {"Run","Cumulative","yes"},{"Run","Cumulative.MaxCount","2"},
        {"Run","Groups","Up"},{"Armor","Groups","Up"},{"Armor","Duration","30"},
        {"UNIT","AttachEffect.AttachTypes","run,Armor"},{"UNIT","AttachEffect.DurationOverrides","4"},
        {"UNIT","Passenger.AttachEffect.AttachTypes","ARMOR"},
        {"UNIT","Interceptor","yes"},{"UNIT","Interceptor.Weapon","1"},{"UNIT","Interceptor.Weapon","3",YR_INI_MAP},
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
    a->begin(&cfg,has,keys);
    auto* r=a->rule("RUN");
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
    Verify(wh && wh->remove.count==2 && gun && gun->self && gun->required.count==1 &&
        gun->blocked.count==2 && !a->binding("unit",YR_AE_WEAPON),"effect group expansion and source kind");
    a->reset();
    Verify(!a->enabled() && !a->rule("RUN") && !a->binding("WH",YR_AE_WARHEAD),"attach reset clears borrowed views");
}
}
