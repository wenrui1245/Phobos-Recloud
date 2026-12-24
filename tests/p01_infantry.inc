// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto infantry=src;
    infantry.number=[](void*,uint32_t layer,const char* section,const char* key,uint32_t field,int32_t fallback)->int32_t {
        if (layer!=YR_RULE_VALUE || field!=YR_BOOLEAN) return fallback;
        if (!strcmp(key,"InfantryAutoDeploy")) return !strcmp(section,"General") ? 1 :
            !strcmp(section,"MG") ? 0 : fallback;
        if (!strcmp(key,"Passengers.SyncOwner")) return !strcmp(section,"General") ? 1 : fallback;
        if (!strcmp(key,"Passengers.SyncOwner.RevertOnExit")) return !strcmp(section,"MG") ? 0 : fallback;
        return fallback;
    };
    infantry.real=[](void*,const char* id,const char* key,double fallback)->double {
        if (!strcmp(id,"General") && !strcmp(key,"ProneSpeed.Crawls")) return .375;
        if (!strcmp(id,"MG") && !strcmp(key,"ProneSpeed")) return 0.;
        if (!strcmp(id,"BAD") && !strcmp(key,"ProneSpeed")) return -1.;
        return fallback;
    };
    PH_TypePlanV1 row{sizeof(row)};
    constexpr auto fields=PH_PLAN_OWNER|PH_PLAN_AUTO|PH_PLAN_PRONE;
    Verify(plan->type_plan(&infantry,"MG",YR_TECHNO_INFANTRY,PH_FACT_CRAWLS,&row) &&
        (row.present&fields)==fields && row.sync_owner && !row.revert_owner && !row.auto_deploy &&
        row.prone==0.,"F077 F079 N073 explicit false and zero override global values");
    Verify(plan->type_plan(&infantry,"OTHER",YR_TECHNO_INFANTRY,PH_FACT_CRAWLS,&row) &&
        row.revert_owner && row.auto_deploy && row.prone==.375,"F079 independent crawling profile");
    Verify(plan->type_plan(&infantry,"BAD",YR_TECHNO_INFANTRY,0,&row) &&
        !(row.present&PH_PLAN_PRONE) && row.auto_deploy,"F079 bad factor only declines prone speed");
    infantry.real=nullptr;
    int32_t shouldStop=-1;
    Verify(plan->type_plan(&infantry,"MG",YR_TECHNO_INFANTRY,0,&row) &&
        !(row.present&PH_PLAN_PRONE) && (row.present&PH_PLAN_AUTO) && !row.auto_deploy &&
        plan->stop_planning(&infantry,&shouldStop) && shouldStop==1,"X022 absent rule defaults to stopping");
    infantry.number=nullptr;
    Verify(!plan->stop_planning(&infantry,&shouldStop) && shouldStop==1,"X022 missing reader preserves native decision");
    Verify(tables.group->enter(YR_GROUP_CLICK,2,0,0,1) &&
        !tables.group->enter(YR_GROUP_HOVER,2,0,2,0) &&
        !tables.group->enter(YR_GROUP_CLICK,2,0,1,-1),"X122 ally and malformed boarding facts");
}
