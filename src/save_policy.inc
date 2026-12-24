// SPDX-License-Identifier: GPL-3.0-or-later
int32_t __cdecl InitialSavePlan(int32_t id,const char*,void* context,YR_PlanBoolV1 read,int32_t* enabled) noexcept {
    if (id!=0 || !context || !read || !enabled) return 0;
    const auto value=read(context,"Phobos","SaveGameOnScenarioStart",1);
    if (unsigned(value)>1) return 0;
    *enabled=value;
    return 1;
}
int32_t __cdecl VariablesPlan(int32_t ending,void* context,YR_PlanBoolV1 read,YR_ExportPlanV1* plan) noexcept {
    if (unsigned(ending)>1 || !plan || plan->struct_size<sizeof(*plan) || !context || !read) return 0;
    // Manual export is already gated by the host, including loaded map overrides.
    const auto value=ending ? read(context,"General","SaveVariablesOnScenarioEnd",0) : 1;
    if (unsigned(value)>1) return 0;
    *plan={sizeof(*plan),value};
    return 1;
}
const YR_MapPlansV1& WorldWithSavePlans() {
    static const auto api=[] {
        YR_MapPlansV1 table{};
        table.base=*PhobosWorldRulesAPI();
        table.base.struct_size=sizeof(table);
        table.save=InitialSavePlan;
        table.variables=VariablesPlan;
        return table;
    }();
    return api;
}
