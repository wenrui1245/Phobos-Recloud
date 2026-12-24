// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_SidebarConfigV2 access{"",nullptr,[](void*,uint32_t layer,const char* id,
            const char* key,char* dest,uint32_t cap)->int32_t {
        const char* v="";
        const auto is=[&](const char* k){return !strcmp(k,key);};
        if (!strcmp(id,"General") && layer==YR_INI_RULES) {
            if (is("NoQueueUpToEnter") || is("AmphibiousUnload")) v="yes";
            if (is("NoQueueUpToUnload") || is("AmphibiousEnter")) v="no";
            if (is("NoQueueUpToEnter.BoardDistance")) v="512";
        } else if (!strcmp(id,"General") && layer==YR_INI_MAP) {
            if (is("NoQueueUpToEnter.Buildings")) v="no";
            if (is("NoQueueUpToUnload.Buildings")) v="yes";
        } else if (!strcmp(id,"SPECIAL") && layer==YR_INI_RULES) {
            if (is("NoQueueUpToEnter")) v="yes";
            if (is("NoQueueUpToUnload") || is("AmphibiousUnload")) v="no";
            if (is("NoQueueUpToEnter.BoardDistance")) v="192";
        } else if (!strcmp(id,"SPECIAL") && layer==YR_INI_MAP) {
            if (is("NoQueueUpToEnter.BoardDistance")) v="131073";
        }
        return std::snprintf(dest,cap,"%s",v);
    },nullptr};
    auto bindAccess=[&](int kind,const char* id) {
        waterExit=buildingEnter=buildingExit=board=-2;
        module.configure(module.user,&access,kind,13,id);
    };
    bindAccess(YR_TECHNO_BUILDING,"DEFAULT");
    Verify(!buildingEnter && buildingExit==1 && board==-2 && waterExit==-2,
        "N094 building defaults independent of vehicle and water");
    bindAccess(YR_TECHNO_BUILDING,"SPECIAL");
    Verify(buildingEnter==1 && !buildingExit && board==192 && waterExit==-2,
        "N094 building type overrides and invalid distance layer");
    bindAccess(YR_TECHNO_UNIT,"DEFAULT");
    Verify(waterExit==1 && buildingEnter==-2 && buildingExit==-2 && board==512,
        "N121 water unload independent of enter and building flags");
    bindAccess(YR_TECHNO_UNIT,"SPECIAL");
    Verify(!waterExit && board==192,"N121 explicit type disable");
    bindAccess(YR_TECHNO_INFANTRY,"SPECIAL");
    Verify(waterExit==-2 && buildingEnter==-2 && buildingExit==-2 && board==-2,
        "N094 N121 no inherited carrier calls for infantry");
    oldBoardKeys=true;
    bindAccess(YR_TECHNO_BUILDING,"SPECIAL");
    Verify(buildingEnter==-2 && buildingExit==-2 && board==-2,"N094 old host never receives building distance");
    bindAccess(YR_TECHNO_UNIT,"DEFAULT");
    Verify(waterExit==-2 && board==512,"N121 declined key preserves legacy fast board");
    oldBoardKeys=false;
    rejectDistance=true;
    bindAccess(YR_TECHNO_BUILDING,"SPECIAL");
    Verify(buildingEnter==-1 && !buildingExit && board==-2,"N094 distance failure cancels only entry");
    rejectDistance=false;
    module.configure(module.user,nullptr,0,-1,nullptr);
}
