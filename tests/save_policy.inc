// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto plan=static_cast<const YR_MapPlansV1*>(game.FindService(YR_WORLD_RULES_SERVICE,1,sizeof(YR_MapPlansV1)));
    check(plan && &plan->base==apiWorldRules && plan->base.struct_size>=sizeof(*plan) &&
        plan->save && plan->variables && !game.FindService(YR_WORLD_RULES_SERVICE,1,sizeof(*plan)+1),"world plan prefix");
    YR_PlanBoolV1 read=[](void* p,const char* section,const char* key,int32_t fallback)->int32_t {
        if ((!std::strcmp(section,"Phobos") && !std::strcmp(key,"SaveGameOnScenarioStart") && fallback==1) ||
            (!std::strcmp(section,"General") && !std::strcmp(key,"SaveVariablesOnScenarioEnd") && !fallback))
            return *static_cast<int*>(p);
        return -1;
    };
    int val=0,enabled=1;
    check(plan->save(0,nullptr,&val,read,&enabled)==1 && !enabled,"skip campaign initial save");
    val=1;
    check(!plan->save(500,"tag",&val,read,&enabled) && !enabled &&
        !plan->save(0,nullptr,&val,nullptr,&enabled) && !enabled,"leave script save to host");
    YR_ExportPlanV1 output{sizeof(output)};
    check(plan->variables(1,&val,read,&output)==1 && output.enabled && !*output.local_name &&
        !*output.global_name,"end export native names");
    val=0;
    check(plan->variables(1,&val,read,&output)==1 && !output.enabled &&
        plan->variables(0,&val,read,&output)==1 && output.enabled,"debug export separate");
    val=-1;
    check(!plan->variables(1,&val,read,&output) && output.enabled,"reject invalid setting");
    --output.struct_size;
    check(!plan->variables(0,&val,read,&output),"short export buffer");
}
