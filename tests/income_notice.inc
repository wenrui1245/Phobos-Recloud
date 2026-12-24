// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/income_notice.inc"
inline void CheckIncomeNotice(void (*check)(bool,const char*)) {
    YR_SidebarConfigV2 cfg{};
    cfg.read=[](void*,uint32_t source,const char* section,const char* key,char* out,uint32_t size)->int32_t {
        const bool global=!strcmp(section,"AudioVisual");
        const bool map=source==YR_INI_MAP;
        const char* value="";
        if (!strcmp(key,"DisplayIncome") && global) value="yes";
        if (!strcmp(key,"DisplayIncome.AllowAI")) value=global ? "no":"yes";
        if (!strcmp(key,"DisplayIncome.Delay")) value=global ? "20":map ? "0":"30";
        if (!strcmp(key,"DisplayIncome.Houses")) value=global ? "all":map ? "bad":"team";
        if (!strcmp(key,"DisplayIncome.Offset")) value=map ? "8,?":"-7,11";
        return std::snprintf(out,size,"%s",value);
    };
    const auto parse=[](std::string_view v){return v=="all" ? 15:v=="team" ? 3:-1;};
    PhobosIncome::Style base;
    check(!base.enabled && base.delay==15 && base.allowAI && base.audience==15,"income defaults");
    base.bind({cfg,"AudioVisual"},true,parse);
    auto refinery=base;
    refinery.bind({cfg,"PROC"},false,parse);
    check(!base.x && !base.y && base.delay==20 && base.enabled && !base.allowAI && base.audience==15 &&
        refinery.delay==1 && !refinery.allowAI && refinery.audience==3 && refinery.x==-7 && refinery.y==11,
        "income zero delay and atomic invalid overrides");
    YR_BEventV1 e{sizeof(e)};e.actor.registration=1;e.actor.kind=YR_TECHNO_BUILDING;
    e.owner.generation=1;e.stage=YR_B_SETTLED;e.original=150;e.kind=YR_B_SETTLED_ORE;
    check(refinery.accepts(e),"actual ore balance");
    e.kind=YR_B_SETTLED_GRIND;e.original=-50;
    check(refinery.accepts(e),"signed grinding balance");
    e.kind=YR_B_SETTLED_SHIELD;
    check(!refinery.accepts(e),"no shield as cash");
    e.kind=YR_B_SETTLED_ORE;e.original=0;
    check(!refinery.accepts(e),"no estimated income");
    e.original=99;e.actor.registration=0;
    check(!refinery.accepts(e),"no detached site");
}
