// SPDX-License-Identifier: GPL-3.0-or-later
#include "client_plans.h"
#include "directional_armor.h"
#include "phobos_rule_views.h"
#include <cstring>

struct RuleViewTables {
    struct Slot { const void* table{}; uint32_t bytes{}; };
    Slot P01;
    Slot directional;
    Slot P15;
    Slot A05;
    Slot V07;
    Slot V12;
    Slot P06;
    void Store(const char* id,const void* table,uint32_t bytes) {
        if (!std::strcmp(id,YR_SHIELD_POLICY_SERVICE)) P01={table,bytes};
        if (!std::strcmp(id,YR_DIRECTIONAL_ARMOR_SERVICE)) directional={table,bytes};
        if (!std::strcmp(id,PH_PLACING_SERVICE)) P15={table,bytes};
        if (!std::strcmp(id,PH_AI_CONDITIONS_SERVICE)) A05={table,bytes};
        if (!std::strcmp(id,"Phobos.HUD")) V07={table,bytes};
        if (!std::strcmp(id,"Phobos.SelectedDisplay")) V12={table,bytes};
        if (!std::strcmp(id,PH_TECHNO_POLICY_SERVICE)) P06={table,bytes};
    }
    const void* FindService(const char* id,uint32_t abi,uint32_t size) const {
        if (abi!=1) return nullptr;
        if (!std::strcmp(id,YR_SHIELD_POLICY_SERVICE) && size<=P01.bytes) return P01.table;
        if (!std::strcmp(id,YR_DIRECTIONAL_ARMOR_SERVICE) && size<=directional.bytes) return directional.table;
        if (!std::strcmp(id,PH_PLACING_SERVICE) && size<=P15.bytes) return P15.table;
        if (!std::strcmp(id,PH_AI_CONDITIONS_SERVICE) && size<=A05.bytes) return A05.table;
        if (!std::strcmp(id,"Phobos.HUD") && size<=V07.bytes) return V07.table;
        if (!std::strcmp(id,"Phobos.SelectedDisplay") && size<=V12.bytes) return V12.table;
        if (!std::strcmp(id,PH_TECHNO_POLICY_SERVICE) && size<=P06.bytes) return P06.table;
        return nullptr;
    }
};

template<class Registry,class CheckFn>
void CheckRuleViews(Registry& game,CheckFn check) {
    struct Example {
        const char* key;
        const char* value;
        uint32_t source;
        const char* overlay;
    } example{};
    YR_SidebarConfigV2 cfg{"",&example,[](void* ctx,uint32_t source,const char*,const char* key,char* out,uint32_t cap)->int32_t {
        const auto& ex=*static_cast<const Example*>(ctx);
        if (std::strcmp(key,ex.key)) return 0;
        const auto value=source==ex.source ? ex.value : (source==YR_INI_MAP ? ex.overlay : nullptr);
        if (!value) return 0;
        const auto n=std::strlen(value);
        if (n>=cap) return 0;
        std::memcpy(out,value,n+1);
        return static_cast<int32_t>(n);
    },nullptr};
    const auto* tP01=static_cast<const PhobosShieldRulesV1*>(game.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PhobosShieldRulesV1)));
    check(tP01 && game.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(YR_ShieldPolicyV1))==tP01 &&
          !game.FindService(YR_SHIELD_POLICY_SERVICE,2,sizeof(YR_ShieldPolicyV1)) &&
          game.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldCarrierV1))==tP01 &&
        game.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldBreakPlansV1))==tP01 &&
        game.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldArtV1))==tP01 &&
        game.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldSignedV1))==tP01 &&
        game.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldRuntimeV1))==tP01 &&
        game.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldFullV1))==tP01 &&
        game.FindService(YR_SHIELD_POLICY_SERVICE,1,tP01->base.struct_size)==tP01 &&
        !game.FindService(YR_SHIELD_POLICY_SERVICE,1,tP01->base.struct_size+1),"PhobosShieldRulesV1 prefix and bounds");
    RuleViewTables shortened{};
    shortened.Store(YR_SHIELD_POLICY_SERVICE,tP01,sizeof(PH_ShieldFullV1));
    check(shortened.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldFullV1))==tP01 &&
        !shortened.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldBindingV1)),
        "full table without the optional carrier resolver remains usable");
    shortened.Store(YR_SHIELD_POLICY_SERVICE,tP01,sizeof(PH_ShieldRuntimeV1));
    check(shortened.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldRuntimeV1))==tP01 &&
        !shortened.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldRuntimeV1)+1) &&
        !shortened.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldFullV1)),"short runtime rejects extended table");
    const auto* runtime=reinterpret_cast<const PH_ShieldRuntimeV1*>(tP01);
    check(runtime->edit && runtime->named && runtime->idle,"PhobosShieldRulesV1 runtime callbacks");
    check(tP01->base.struct_size>=sizeof(*tP01),"PhobosShieldRulesV1 size");
    {
        auto read=tP01->bind_defense;
        PH_BindDefenseV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P01 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P01 missing");
        example={"ConditionYellow","50%",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.condition_yellow==0.5,"P01 ConditionYellow");
        example={"ConditionRed","25%",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.condition_red==0.25,"P01 ConditionRed");
        example={"Armor","steel",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              !std::strcmp(result.armor,"steel"),"P01 Armor");
        example={"InheritArmorFromTechno","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.inherit_armor_from_techno==0,"P01 InheritArmorFromTechno");
        example={"Powered","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.powered==1,"P01 Powered");
        example={"InheritArmor.From","steel",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<5) &&
              !std::strcmp(result.inherit_from,"steel"),"P01 InheritArmor.From");
    }
    const auto* tP15=static_cast<const PhobosSiteRulesV1*>(game.FindService(PH_PLACING_SERVICE,1,sizeof(PhobosSiteRulesV1)));
    check(tP15 && game.FindService(PH_PLACING_SERVICE,1,sizeof(PhobosPlacingAutoV1))==tP15 &&
          !game.FindService(PH_PLACING_SERVICE,2,sizeof(PhobosPlacingAutoV1)) &&
          !game.FindService(PH_PLACING_SERVICE,1,tP15->base.base.struct_size+1),"PhobosSiteRulesV1 prefix and bounds");
    check(tP15->base.base.struct_size>=sizeof(*tP15),"PhobosSiteRulesV1 size");
    {
        auto read=tP15->placement_rules;
        PH_PlacementRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P15 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P15 missing");
        PH_DeployFormsV1 forms{};
        example={"PlaceBuilding.Extra","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&forms.base,sizeof(forms))==1 && forms.extra && forms.base.present==8,"P15 deployment extra");
        PH_DeployViewV1 view{};
        check(read(&cfg,"T",&view.base.base,sizeof(view))==1 && view.count_as_main &&
            view.base.base.present==72,"default main identity");
        YR_SidebarConfigV2 formsCfg{"",nullptr,[](void*,uint32_t layer,const char*,const char* k,char* buf,uint32_t n)->int32_t {
            const char* v="";
            if (layer==YR_INI_MAP) {
                if (!strcmp(k,"PlaceBuilding.CountAsMain")) v="no";
            } else if (layer==YR_INI_RULES) {
                if (!strcmp(k,"PlaceBuilding.Extra")) v="yes";
                if (!strcmp(k,"PlaceBuilding.OnLand")) v="W,E,W,E";
                if (!strcmp(k,"PlaceBuilding.OnWater")) v="DOCK";
                if (!strcmp(k,"PlaceBuilding.DirectionShape")) v="dir.shp";
                if (!strcmp(k,"PlaceBuilding.DirectionPalette")) v="dir.pal";
            }
            return std::snprintf(buf,n,"%s",v);
        },nullptr};
        check(read(&formsCfg,"T",&view.base.base,sizeof(view))==1 && view.base.base.present==504 &&
            !view.count_as_main && !strcmp(view.base.land,"W,E,W,E") && !strcmp(view.base.water,"DOCK") &&
            !strcmp(view.direction_shape,"dir.shp") && !strcmp(view.direction_palette,"dir.pal"),"full deploy view");
        view.count_as_main=99;
        check(read(&formsCfg,"T",&view.base.base,sizeof(view)-1)==1 && view.count_as_main==99 &&
            view.base.base.present==56,"short deploy preserves tail");
        example={"PlaceBuilding.Extra","no",YR_INI_MAP,nullptr};
        check(read(&cfg,"T",&view.base.base,sizeof(view))==1 && view.base.base.present==8 &&
            !view.base.extra && !view.count_as_main && !view.base.land[0] && !view.base.water[0] &&
            !view.direction_shape[0] && !view.direction_palette[0],"N024 X044 no stale forms, identity or art on explicit disable");
        check(read(&formsCfg,"T",&view.base.base,sizeof(view))==1 && *view.direction_palette,
            "X044 rebind after disabled mode");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&view.base.base,sizeof(view)) && !view.base.base.present &&
            !view.direction_shape[0] && !view.direction_palette[0],"X044 absent list resets reusable full output");
        example={"PlaceBuilding.Extra","yes",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P15 legacy prefix");
        example={"CanBeBuiltOn","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.can_be_built_on==1,"P15 CanBeBuiltOn");
        example={"ExtraBaseNormal","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.extra_base_normal==1,"P15 ExtraBaseNormal");
        example={"ExtraBaseForAllyBuilding","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.extra_base_for_ally_building==0,"P15 ExtraBaseForAllyBuilding");
    }
    const auto* tA05=static_cast<const PhobosTriggerRulesV1*>(game.FindService(PH_AI_CONDITIONS_SERVICE,1,sizeof(PhobosTriggerRulesV1)));
    check(tA05 && game.FindService(PH_AI_CONDITIONS_SERVICE,1,sizeof(PhobosAIConditionsV1))==tA05 &&
          !game.FindService(PH_AI_CONDITIONS_SERVICE,2,sizeof(PhobosAIConditionsV1)) &&
          !game.FindService(PH_AI_CONDITIONS_SERVICE,1,sizeof(PhobosTriggerRulesV1)+1),"PhobosTriggerRulesV1 prefix and bounds");
    check(tA05->base.struct_size>=sizeof(*tA05),"PhobosTriggerRulesV1 size");
    {
        auto read=tA05->trigger_rules;
        PH_TriggerRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"A05 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"A05 missing");
        example={"AI.Scheduler","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.ai_scheduler==1,"A05 AI.Scheduler");
        example={"AI.Group","Infantry",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              !std::strcmp(result.group,"Infantry"),"A05 AI.Group");
        example={"AI.Priority","3",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.priority==3,"A05 AI.Priority");
        example={"AI.MaxPreparing","8",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.max_preparing==8,"A05 AI.MaxPreparing");
        example={"AI.PrepareTimeout","120",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.prepare_timeout==120,"A05 AI.PrepareTimeout");
    }
    const auto* tV07=static_cast<const PhobosHudRulesV1*>(game.FindService("Phobos.HUD",1,sizeof(PhobosHudRulesV1)));
    check(tV07 && game.FindService("Phobos.HUD",1,sizeof(PhobosFactoryHudV1))==tV07 &&
          !game.FindService("Phobos.HUD",2,sizeof(PhobosFactoryHudV1)) &&
          game.FindService("Phobos.HUD",1,sizeof(YR_ClientFactoryV1))==tV07 &&
          game.FindService("Phobos.HUD",1,sizeof(YR_PlatformHudV1))==tV07 &&
          !game.FindService("Phobos.HUD",1,sizeof(YR_PlatformHudV1)+1),"PhobosHudRulesV1 prefix and bounds");
    check(reinterpret_cast<const YR_PlatformHudV1*>(tV07)->menu_layout,"PhobosHudRulesV1 platform layout");
    check(tV07->base.base.struct_size>=sizeof(*tV07),"PhobosHudRulesV1 size");
    {
        auto read=tV07->display_options;
        PH_DisplayOptionsV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"V07 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"V07 missing");
        example={"SelectionFlashDuration","15",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.selection_flash_duration==15,"V07 SelectionFlashDuration");
        example={"ShowDesignatorRange","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.show_designator_range==1,"V07 ShowDesignatorRange");
        example={"PlacementPreview","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.placement_preview==1,"V07 PlacementPreview");
        example={"PlacementPreview.Translucency","50",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.placement_preview_translucency==50,"V07 PlacementPreview.Translucency");
        example={"BuildRange.Fill","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.build_range_fill==1,"V07 BuildRange.Fill");
        example={"BuildRange.DisableYellow","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<5) &&
              result.build_range_disable_yellow==0,"V07 BuildRange.DisableYellow");
        example={"BuildRange.DisableRed","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<6) &&
              result.build_range_disable_red==1,"V07 BuildRange.DisableRed");
    }
    {
        auto read=tV07->input_options;
        PH_InputOptionsV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"V08 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"V08 missing");
        example={"ScrollSidebarStripInTactical","yes",YR_INI_PLAYER,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.scroll_sidebar_strip_in_tactical==1,"V08 ScrollSidebarStripInTactical");
        example={"ScrollSidebarStripWhenHoldAlt","no",YR_INI_PLAYER,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.hold_alt==0,"V08 ScrollSidebarStripWhenHoldAlt");
        example={"ScrollSidebarStripWhenHoldCtrl","no",YR_INI_PLAYER,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.hold_ctrl==0,"V08 ScrollSidebarStripWhenHoldCtrl");
        example={"ScrollSidebarStripWhenHoldShift","yes",YR_INI_PLAYER,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.hold_shift==1,"V08 ScrollSidebarStripWhenHoldShift");
        example={"SelectCapturedKeyEnabled","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.select_captured==1,"V08 SelectCapturedKeyEnabled");
        example={"AllowSwitchNoMoveCommand","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<5) &&
              result.switch_no_move==1,"V08 AllowSwitchNoMoveCommand");
    }
    const auto* tV12=static_cast<const PhobosEntryRulesV1*>(game.FindService("Phobos.SelectedDisplay",1,sizeof(PhobosEntryRulesV1)));
    check(tV12 && game.FindService("Phobos.SelectedDisplay",1,sizeof(PhobosSelectedV1))==tV12 &&
          !game.FindService("Phobos.SelectedDisplay",2,sizeof(PhobosSelectedV1)) &&
          !game.FindService("Phobos.SelectedDisplay",1,sizeof(PhobosEntryRulesV1)+1),"PhobosEntryRulesV1 prefix and bounds");
    {
        auto read=tV12->entry_style;
        PH_EntryStyleV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"V12 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"V12 missing");
        example={"UniqueTechno","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.unique_techno==1,"V12 UniqueTechno");
        example={"LowSelectionPriority","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.low_selection_priority==0,"V12 LowSelectionPriority");
        PH_EntryFiltersV1 filter{};
        filter.low_deploy=42;
        example={"LowDeployPriority","yes",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&filter.base,sizeof(filter)-1) && filter.low_deploy==42,"V12 short tail untouched");
        check(read(&cfg,"T",&filter.base,sizeof(filter))==1 && filter.base.present==4 &&
            filter.low_deploy && !filter.high_deploy,"V12 deploy low independent from selection");
        example={"HighDeployPriority","yes",YR_INI_RULES,"no"};
        check(read(&cfg,"T",&filter.base,sizeof(filter))==1 && filter.base.present==8 &&
            !filter.high_deploy && !filter.low_deploy,"V12 high map false");
        example={"DeployForbidTypes","A,B",YR_INI_RULES," C, D "};
        check(read(&cfg,"T",&filter.base,sizeof(filter))==1 && filter.base.present==16 &&
            !std::strcmp(filter.forbid,"C, D"),"V12 forbid map replaces list");
        PH_InputFiltersV1 input{};
        auto controls=tV07->input_options;
        example={"BuildingTypeSelectable","no",YR_INI_RULES,"yes"};
        check(controls(&cfg,"Phobos",&input.base,sizeof(input))==1 &&
            input.base.present==256 && input.buildings,"U017 map overrides global building type selection");
        example={"PriorityDeployFiltering","no",YR_INI_PLAYER,"yes"};
        check(!controls(&cfg,"Phobos",&input.base,sizeof(input.base)),"V08 short view");
        check(controls(&cfg,"Phobos",&input.base,sizeof(input))==1 &&
            input.base.present==128 && input.box && !input.deploy,"V08 independent local deployment");
        example={"PrioritySelectionFiltering","no",YR_INI_PLAYER,nullptr};
        check(controls(&cfg,"Phobos",&input.base,sizeof(input))==1 &&
            input.base.present==64 && !input.box && input.deploy,"V08 independent local box");
    }
    const auto* tP06=static_cast<const PhobosTypeRulesV1*>(game.FindService(PH_TECHNO_POLICY_SERVICE,1,sizeof(PhobosTypeRulesV1)));
    check(tP06 && game.FindService(PH_TECHNO_POLICY_SERVICE,1,sizeof(PhobosTechnoPolicyV1))==tP06 &&
          !game.FindService(PH_TECHNO_POLICY_SERVICE,2,sizeof(PhobosTechnoPolicyV1)) &&
          game.FindService(PH_TECHNO_POLICY_SERVICE,1,sizeof(PH_TypePlanRulesV1))==tP06 &&
          !game.FindService(PH_TECHNO_POLICY_SERVICE,1,sizeof(PH_TypePlanRulesV1)+1),"PhobosTypeRulesV1 prefix and bounds");
    check(tP06->base.struct_size>=sizeof(*tP06),"PhobosTypeRulesV1 size");
    {
        const auto* policy=tP06->buildings;
        check(policy && policy->struct_size>=sizeof(*policy) && policy->begin && policy->reset,"building policy v1");
        check(policy->form(5,3)==0 && policy->form(6,3)==1 && policy->form(16,3)==1 &&
            policy->form(17,3)==2 && policy->form(26,3)==2 && policy->form(27,3)==0 &&
            policy->form(38,3)==1 && policy->form(31,1)==0,"N024 non-power-of-two facing boundaries");
        check(policy->form(0,4)==0 && policy->form(4,4)==1 && policy->form(25,4)==3 &&
            policy->form(31,4)==0 && policy->form(16,0)==0,"form direction wraps");
        check(policy->output(100,.5,1.,10.)==60 && policy->output(100,.5,0.,10.)==110 &&
            policy->output(100,.2,2.,10.)==10 && policy->output(3,.5,1.,0.)==1 &&
            policy->output(-100,.5,3.,140.)==190 && policy->output(-100,.5,3.,80.)==0 &&
            policy->output(-100,.5,1.,140.)==90,"damage applied before flat power");
        check(policy->requires_link(0,0) && !policy->requires_link(1,0) && policy->requires_link(1,1) &&
            policy->use_pointer(1) && !policy->use_pointer(0),"X039 clone exit and X043 battlefield pointer");
        {
        YR_BindSourceV1 source{};
        source.number=[](void* overrides,uint32_t,const char*,const char* key,uint32_t,int value)->int {
            if (!strcmp(key,"AircraftDockingDir")) return 18;
            if (!strcmp(key,"AircraftDockingDir1")) return 190;
            if (overrides && !strcmp(key,"PoseDir.Production")) return 258;
            if (overrides && !strcmp(key,"PoseDir.Field")) return 149;
            return value;
        };
        source.real=[](void*,const char*,const char*,double d){return d;};
        source.resolve=[](uint32_t,const char*){return -1;};
        source.text=[](void*,uint32_t,const char*,const char*,char*,uint32_t){return 0;};
        YR_SidebarConfigV2 config{"",nullptr,
            [](void*,uint32_t,const char*,const char*,char*,uint32_t){return 0;},nullptr};
        YR_BuildDefaultsV1 defaults{};
        YR_LandingV1 view{-1,-1,0,7,3,0,1,INT_MIN,0,53,13};
        check(policy->begin(&source,&config,&defaults) && policy->landing(&view)==96,
            "unlinked field pose ignores cargo heading");
        view.production=1;
        check(policy->landing(&view)==3,"production pose default");
        source.context=&defaults;
        check(policy->begin(&source,&config,&defaults) && policy->landing(&view)==2,"custom production direction");
        view.production=0;
        check(policy->landing(&view)==149,"custom field direction");
        view.landing=-1;
        check(policy->landing(&view)==53,"negative landing keeps free aircraft direction");
        view.airport=1;
        check(policy->landing(&view)==255,"airport heading wraps");
        YR_FactoryFactsV1 factory{2,0,0,0,0,2,0,"BASE","ART"};
        YR_FactoryPlanV1 result{};
        policy->factory(&source,&factory,&result);
        view.dock=2;
        check(policy->landing(&view)==18,"unnumbered dock zero");
        view.slot=1;
        check(policy->landing(&view)==190,"explicit docking slot");
        view.carrier=79;
        check(policy->landing(&view)==79,"spawner first");
        view.carrier=-1;view.slot=2;view.landing=INT_MIN;
        check(policy->landing(&view)==3,"missing slot retains dock pose");
        view.production=1;
        check(policy->landing(&view)==2,"production override if slot missing");
        view.slot=1;
        check(policy->landing(&view)==190,"explicit slot precedes production");
        source.number=[](void*,uint32_t layer,const char* section,const char* key,uint32_t,int d)->int {
            if (strcmp(key,"AircraftDockingDir.DefaultToPoseDir")) return d;
            if (!strcmp(section,"AudioVisual")) return 0;
            if (layer==YR_ART_VALUE && !strcmp(section,"ART")) return 1;
            return d;
        };
        check(policy->begin(&source,&config,&defaults) && !defaults.defaultPose,
            "global landing follows dock heading");
        view.production=0;view.landing=145;
        result={};policy->factory(&source,&factory,&result);
        check(result.defaultPose && policy->landing(&view)==145,
            "art-only pose override survives without any docking slot");
        view.landing=INT_MIN;
        check(policy->landing(&view)==3,"pose fallback when type heading absent");
        factory.art="PLAIN";
        result={};policy->factory(&source,&factory,&result);
        check(!result.defaultPose && policy->landing(&view)==7,"rebind restores facing of the dock");
        view.production=1;
        check(policy->landing(&view)==3,"production does not inherit dock heading");
        view.carrier=215;
        check(policy->landing(&view)==215,"spawn owner precedes airport heading");
        check(defaults.building.face==-1 && defaults.building.sell==23 &&
            defaults.building.delay==-1 && defaults.building.vehicle==-1,"native fallbacks");
        source.number=[](void*,uint32_t layer,const char* section,const char* key,uint32_t,int d)->int {
            if (layer==YR_ART_VALUE && !strcmp(section,"ART") && !strcmp(key,"ZShapePointMove.OnBuildup")) return 1;
            if (!strcmp(section,"General") && !strcmp(key,"BuildingStartFacing")) return 84;
            if (!strcmp(section,"General") && !strcmp(key,"BuildingStartFacing.Random")) return 1;
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"NoAlphaImageOnBuildup")) return 1;
            return d;
        };
        check(policy->begin(&source,&config,&defaults),"building defaults");
        PH_BuildingOptionsV1 options{};
        YR_BuildingPlanV1 site{};
        YR_PreviewV1 artPreview{};
        static int draws=0;
        auto syncDraw=[]()->int32_t {++draws;return 255;};
        auto bindSite=[&] {return policy->building(&source,"T","ART",&options,&site,&artPreview)&1;};
        check(bindSite() && site.depth && site.hideAlpha && site.face==84 && site.random &&
            policy->face(&site,-1,syncDraw)==255 && policy->face(&site,255,syncDraw)==255 && draws==1,
            "global alpha, art depth and one synchronized draw through sale");
        config.read=[](void*,uint32_t layer,const char* id,const char* key,char* buf,uint32_t n)->int32_t {
            if (strcmp(id,"T")) return 0;
            const char* v="";
            if (layer==YR_INI_RULES) {
                if (!strcmp(key,"ConsideredVehicle")) v="no";
                if (!strcmp(key,"StartFacing")) v="179";
                if (!strcmp(key,"StartFacing.Random")) v="no";
                if (!strcmp(key,"SellBuildupLength")) v="6";
                if (!strcmp(key,"DeployFireDelay")) v="0";
                if (!strcmp(key,"TurretAnim.IdleFrames")) v="2";
                if (!strcmp(key,"TurretAnim.LowPowerIdleFrames")) v="1";
                if (!strcmp(key,"TurretAnim.FiringFrames")) v="3";
                if (!strcmp(key,"TurretAnim.LowPowerFiringFrames")) v="2";
                if (!strcmp(key,"TurretAnim.FiringRate")) v="2";
            } else if (layer==YR_INI_MAP && !strcmp(key,"NoAlphaImageOnBuildup")) v="no";
            return std::snprintf(buf,n,"%s",v);
        };
        check(tP06->factory_rules(&config,"T",&options.base,sizeof(options))==1 &&
            bindSite() && !site.vehicle && !site.hideAlpha && site.sell==6 && !site.delay &&
            policy->face(&site,-1,syncDraw)==179 && draws==1,"typed overrides without RNG");
        check(policy->deploy(1,0,0,0,0) && !policy->deploy(1,1,0,0,0) && !policy->deploy(1,0,1,0,0) &&
            !policy->deploy(1,0,0,1,0) && !policy->deploy(1,0,0,0,1) && !policy->deploy(0,0,0,0,0),
            "factory, gap and passenger actions preempt deploy fire");
        uint64_t clock=0;
        auto animate=[&](int face,int low,int tick,int count=256) {
            return policy->animation(&site,face,low,tick,&clock,count);
        };
        check(animate(2,0,8)==4 && animate(2,0,9)==5 && animate(2,1,9)==66,"idle blocks");
        animate(-1,0,10);
        const auto savedShot=clock;
        animate(-1,0,11);
        check(clock==savedShot && animate(2,0,12)==103 && animate(2,0,12)==103,
            "burst does not keep restarting the firing sequence");
        clock=savedShot;
        check(animate(2,0,14)==104 && animate(2,0,16)==4,"restore and firing end");
        animate(-1,1,17);
        check(animate(2,1,19)==197 && animate(2,1,19,197)==2,"low power and short art");
        animate(-1,1,22);
        check(animate(2,1,22)==196,"later shot restarts after omitted updates");
        site.fireRate=0;
        const auto intact=clock;
        check(animate(2,1,23)==2 && clock==intact && !policy->validate(UINT64_MAX),"invalid clock/rate");
        policy->reset();
    }
    YR_BindSourceV1 art{};
        art.number=[](void*,uint32_t layer,const char*,const char* key,uint32_t kind,int32_t fallback)->int32_t {
            if (layer!=YR_ART_VALUE || kind!=YR_BOOLEAN) return fallback;
            if (!std::strcmp(key,"PowerUp2Powered")) return 0;
            if (!std::strcmp(key,"PowerUp2PoweredLight")) return 1;
            if (!std::strcmp(key,"PowerUp2PoweredEffect")) return 0;
            if (!std::strcmp(key,"PowerUp2PoweredSpecial")) return 1;
            return fallback;
        };
        check(policy->upgrade_art(&art,"SITE",1,5)==10 && policy->upgrade_art(&art,"SITE",0,5)==5 &&
            policy->upgrade_art(&art,"SITE",3,5)==5,"four upgrade power flags and slot bounds");
        YR_PowerPartV1 watts{};
        YR_FacilityPlanV1 plan{};
        plan.customAI=1; plan.aiPower=-4;
        policy->component(&plan,20,20,0,1.5,5,&watts);
        check(watts.supply==30 && watts.loadDelta==4 && !watts.budget && !watts.budgetExtra,"unscaled AI load");
        PH_FacilityRulesV1 owner{},building{};
        owner.present=384; owner.engineer_capture_delay=40; owner.engineer_ignore_neutral=1;
        building.present=128;
        check(!policy->capture(&owner,&building,0),"explicit zero capture override");
        building.engineer_capture_delay=20;
        check(policy->capture(&owner,&building,0)==20 && !policy->capture(&owner,&building,1),"neutral bypass");
        check(policy->copies(5,2)==2 && policy->copies(5,-1)==5 && !policy->accepts(1,1,1) &&
            policy->accepts(0,0,0),"plant cap and exclusion");
        YR_BuildingPlanV1 facing{};
        facing.random=1;
        auto draw=[]()->int32_t {return 42;};
        check(policy->face(&facing,-1,draw)==42 && policy->face(&facing,17,draw)==17,"one facing per building");
    }
    {
        auto read=tP06->combat_rules;
        PH_CombatRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P06 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P06 missing");
        example={"PsychicDetectable","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.psychic_detectable==1,"P06 PsychicDetectable");
        example={"AggressiveStance","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.aggressive_stance==0,"P06 AggressiveStance");
        example={"ExtraThreat.IsThreat","1.75",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.extra_threat_is_threat==1.75,"P06 ExtraThreat.IsThreat");
        example={"Engineer.CanAutoFire","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.engineer_can_auto_fire==0,"P06 Engineer.CanAutoFire");
    }
    {
        auto read=tP06->life_rules;
        PH_LifeRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P07 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P07 missing");
        example={"IronCurtain.KeptOnDeploy","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.iron_curtain_kept_on_deploy==1,"P07 IronCurtain.KeptOnDeploy");
        example={"Ammo.AutoConvertMinimumAmount","3",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.ammo_auto_convert_minimum_amount==3,"P07 Ammo.AutoConvertMinimumAmount");
        example={"Cloak.KickOutParasite","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.cloak_kick_out_parasite==1,"P07 Cloak.KickOutParasite");
        example={"AutoDeath.AllowLimboed","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.auto_death_allow_limboed==0,"P07 AutoDeath.AllowLimboed");
        example={"MindControl.IgnoreSize","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.mind_control_ignore_size==1,"P07 MindControl.IgnoreSize");
        example={"Convert.ResetMindControl","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<5) &&
              result.convert_reset_mind_control==0,"P07 Convert.ResetMindControl");
    }
    {
        auto read=tP06->movement_rules;
        PH_MovementRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P08 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P08 missing");
        example={"DamagedSpeed","75%",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.damaged_speed==0.75,"P08 DamagedSpeed");
        example.overlay="125%";
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.damaged_speed==1.25,
              "F115 map preserves the actual multiplier, including acceleration");
        example.overlay="-1";
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.damaged_speed==.75,
              "F115 reject negative overlay without losing valid rules");
        example={"DamagedSpeed","-4",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,
              "F115 invalid type retains host fallback");
        example.overlay="0";
        check(read(&cfg,"T",&result,sizeof(result))==1 && !result.damaged_speed,
              "F115 zero is an explicit multiplier");
        auto aliases=cfg;
        aliases.read=[](void*,uint32_t layer,const char* section,const char* key,char* out,uint32_t cap)->int32_t {
            if (!strcmp(key,"AttackMove.PursuitTarget")) return snprintf(out,cap,"1");
            if (!strcmp(key,"ApproachTarget.PursuitTarget") && (layer==YR_INI_RULES || !strcmp(section,"Both")))
                return snprintf(out,cap,"0");
            return 0;
        };
        check(read(&aliases,"Both",&result,sizeof(result))==1 && !result.approach_target_pursuit_target,"new key wins");
        check(read(&aliases,"Map",&result,sizeof(result))==1 && result.approach_target_pursuit_target,"map alias wins");
        example={"ApproachTarget.PursuitTarget","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.approach_target_pursuit_target==1,"P08 ApproachTarget.PursuitTarget");
        example={"SubterraneanHeight","-256",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.subterranean_height==-256,"P08 SubterraneanHeight");
        example={"KeepTargetOnMove","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.keep_target_on_move==1,"P08 KeepTargetOnMove");
        example={"AttackMove.Follow","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.attack_move_follow==0,"P08 AttackMove.Follow");
        example={"FiringByPassMovingCheck","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<5) &&
              result.firing_by_pass_moving_check==1,"P08 FiringByPassMovingCheck");
        example={"KeepWarping","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<6) &&
              result.keep_warping==0,"P08 KeepWarping");
    }
    {
        auto read=tP06->transport_rules;
        PH_TransportRulesV1 result{};
        result.present=123;
        constexpr auto prefix=offsetof(PH_TransportRulesV1,no_queue_up_to_unload);
        check(read && read(&cfg,"T",&result,prefix-1)==-1 && result.present==123,"P09 short buffer");
        result.no_queue_up_to_unload=123;
        example={"NoQueueUpToUnload","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,prefix)==0 && result.no_queue_up_to_unload==123,"P09 old caller tail protected");
        check(read(&cfg,"T",&result,sizeof result)==1 && result.present==32 && result.no_queue_up_to_unload==1,
            "P09 fast ground exit");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P09 missing");
        example={"Parasite.AllowWaterExit","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.parasite_allow_water_exit==1,"P09 Parasite.AllowWaterExit");
        example.overlay="no";
        check(read(&cfg,"T",&result,prefix)==1 && result.present==1 && !result.parasite_allow_water_exit,
              "F117 naval override survives the original transport prefix");
        example={"Parasite.AllowWaterExit","unknown",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,prefix) && !result.present,"F117 unknown keeps naval default");
        example={"Passengers.SyncOwner","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.passengers_sync_owner==1,"P09 Passengers.SyncOwner");
        example={"OpenTopped.IgnoreRangefinding","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.open_topped_ignore_rangefinding==0,"P09 OpenTopped.IgnoreRangefinding");
        example={"NoQueueUpToEnter","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.no_queue_up_to_enter==1,"P09 NoQueueUpToEnter");
        example={"AmphibiousEnter","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.amphibious_enter==0,"P09 AmphibiousEnter");
        example={"AmphibiousEnter","yes",YR_INI_RULES,"invalid"};
        check(read(&cfg,"General",&result,prefix)==1 && result.present==16 &&
              result.amphibious_enter==1,"N121 General preserved on invalid overlay");
        example={"AmphibiousEnter","yes",YR_INI_RULES,"no"};
        check(read(&cfg,"T",&result,prefix)==1 && result.present==16 &&
              !result.amphibious_enter,"N121 explicit map disable in legacy prefix");
        example={"NoQueueUpToUnload","no",YR_INI_RULES,"yes"};
        check(read(&cfg,"T",&result,sizeof result)==1 && result.present==32 &&
              result.no_queue_up_to_unload,"N094 exit independent from water entry");
    }
    {
        auto read=tP06->mount_rules;
        PH_MountRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P10 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P10 missing");
        example={"RateDown.Delay","15",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.rate_down_delay==15,"P10 RateDown.Delay");
        example={"ForceWeapon.InRange.TechnoOnly","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.force_weapon_in_range_techno_only==1,"P10 ForceWeapon.InRange.TechnoOnly");
        example={"CanManualReload","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.can_manual_reload==1,"P10 CanManualReload");
        example={"RecountBurst","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.recount_burst==0,"P10 RecountBurst");
        example={"Ammo.Shared","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.ammo_shared==1,"P10 Ammo.Shared");
    }
    {
        auto read=tP06->spawn_rules;
        PH_SpawnRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P11 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P11 missing");
        example={"Spawner.AttackImmediately","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.spawner_attack_immediately==1,"P11 Spawner.AttackImmediately");
        example={"Spawns.Queue","ORCA,ORCA",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              !std::strcmp(result.spawns_queue,"ORCA,ORCA"),"P11 Spawns.Queue");
        example={"InitialSpawnsNumber","2",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.initial_spawns_number==2,"P11 InitialSpawnsNumber");
        example={"Promote.IncludeSpawns","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.promote_include_spawns==1,"P11 Promote.IncludeSpawns");
        example={"MissileSpawnUseOtherFLHs","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.missile_spawn_use_other_flhs==1,"P11 MissileSpawnUseOtherFLHs");
    }
    {
        auto read=tP06->facility_rules;
        PH_FacilityRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P12 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P12 missing");
        PH_FacilityOptionsV1 site{};
        site.fields=99;
        example={"ExtraBunkerDamageMultiplier","175%",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&site.base,sizeof(site)-1) && site.fields==99,"P12 partial options never written");
        check(read(&cfg,"T",&site.base,sizeof(site))==1 && !site.base.present &&
            site.fields==(1u<<7) && site.extra_damage==1.75,"P12 vehicle scales only its bunker");
        example={"SpySat.Powered","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&site.base,sizeof(site))==1 && site.fields==(1u<<14) && !site.satellite,
            "P12 explicit false is distinct from missing");
        example={"Power","-70",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&site.base,sizeof(site))==1 && site.fields==(1u<<16) && site.power==-70,
            "P12 signed mobile drain");
        example={"Engineer.CaptureDelay","35",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.engineer_capture_delay==35 &&
              result.present==(1u<<7),"P12 engineer delay");
        check(!read(&cfg,"T",&result,56) && !result.present && result.engineer_capture_delay==35,"P12 old prefix");
        example={"Engineer.CaptureDelay","0",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && !result.engineer_capture_delay &&
              result.present==(1u<<7),"P12 building disables delay");
        example={"Engineer.CaptureDelay.IgnoreNeutral","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.engineer_ignore_neutral==1,"P12 neutral");
        example={"PowerPlant.DamageFactor","50%",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.power_plant_damage_factor==0.5,"P12 PowerPlant.DamageFactor");
        example={"Grinding.AllowAllies","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.grinding_allow_allies==0,"P12 Grinding.AllowAllies");
        example={"Grinding.AllowOwner","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.grinding_allow_owner==1,"P12 Grinding.AllowOwner");
        example={"Units.RepairRate","0.05",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.units_repair_rate==0.05,"P12 Units.RepairRate");
        example={"Units.RepairStep","5",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.units_repair_step==5,"P12 Units.RepairStep");
        example={"Units.RepairPercent","25%",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<5) &&
              result.units_repair_percent==0.25,"P12 Units.RepairPercent");
        example={"Units.UseRepairCost","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<6) &&
              result.units_use_repair_cost==1,"P12 Units.UseRepairCost");
    }
    {
        auto read=tP06->factory_rules;
        PH_FactoryRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P14 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P14 missing");
        PH_BuildingOptionsV1 more{};
        more.fields=0xffffffff;
        example={"CleanUpAirBarrier","17",YR_INI_RULES,nullptr};
        check(read(&cfg,"General",&more.base,sizeof(more))==1 && more.air_barrier==17,
            "X136 accepts an interval, not a toggle");
        more.fields=0xffffffff;
        example={"StartFacing","191",YR_INI_MAP,nullptr};
        check(!read(&cfg,"T",&more.base,sizeof(more)-1) && more.fields==0xffffffff,
            "P14 short extension reads only the old prefix");
        check(read(&cfg,"T",&more.base,sizeof(more))==1 && more.fields==2 && more.face==191,
            "P14 building facing uses a full 256 point circle");
        example={"ConsideredVehicle","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&more.base,sizeof(more))==1 && more.fields==1 && !more.vehicle,
            "P14 explicit false is distinct from omission");
        example={"BarracksExitCell","1,0",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              !std::strcmp(result.barracks_exit_cell,"1,0"),"P14 BarracksExitCell");
        example={"ExcludeFromMultipleFactoryBonus","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.exclude_from_multiple_factory_bonus==1,"P14 ExcludeFromMultipleFactoryBonus");
        example={"FactoryPlant.MaxCount","3",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.factory_plant_max_count==3,"P14 FactoryPlant.MaxCount");
    }
    {
        auto read=tP06->fire_rules;
        PH_FireRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P19 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P19 missing");
        example={"AttackNoThreatBuildings","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.attack_no_threat_buildings==1,"P19 AttackNoThreatBuildings");
        example={"CylinderRangefinding","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.cylinder_rangefinding==0,"P19 CylinderRangefinding");
        example={"AreaFire.Target","random",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              !std::strcmp(result.area_fire_target,"random"),"P19 AreaFire.Target");
        example={"ROF.RandomDelay","0,2",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              !std::strcmp(result.rof_random_delay,"0,2"),"P19 ROF.RandomDelay");
        example={"Burst.Delays","3,5",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              !std::strcmp(result.burst_delays,"3,5"),"P19 Burst.Delays");
    }
    {
        auto read=tP06->damage_rules;
        PH_DamageRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P20 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P20 missing");
        example={"Temporal.ApplyVersus","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.temporal_apply_versus==1,"P20 Temporal.ApplyVersus");
        example={"CreateAnimsOnZeroDamage","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.create_anims_on_zero_damage==0,"P20 CreateAnimsOnZeroDamage");
        example={"MergeBuildingDamage","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.merge_building_damage==1,"P20 MergeBuildingDamage");
        example={"AffectsUnderground","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.affects_underground==1,"P20 AffectsUnderground");
        example={"DetonateOnAllMapObjects","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.detonate_on_all_map_objects==0,"P20 DetonateOnAllMapObjects");
        example={"NoCellSpread","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<5) &&
              result.no_cell_spread==1,"P20 NoCellSpread");
        example={"AffectsHarmless","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<6) &&
              result.affects_harmless==0,"P20 AffectsHarmless");
    }
    {
        auto read=tP06->impact_rules;
        PH_ImpactRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P21 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P21 missing");
        example={"RemoveMindControl.Silent","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.remove_mind_control_silent==1,"P21 RemoveMindControl.Silent");
        example={"RemoveMindControl.OnVictim","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.remove_mind_control_on_victim==1,"P21 RemoveMindControl.OnVictim");
        example={"TransactMoney","-100",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.transact_money==-100,"P21 TransactMoney");
        example={"RemoveParasite","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.remove_parasite==1,"P21 RemoveParasite");
        example={"RemoveDisguise","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.remove_disguise==1,"P21 RemoveDisguise");
        example={"BuildingSell","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<5) &&
              result.building_sell==0,"P21 BuildingSell");
        example={"VoxelScale.Factor","0.5",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<6) &&
              result.voxel_scale_factor==0.5,"P21 VoxelScale.Factor");
    }
    {
        auto read=tP06->attachment_rules;
        PH_AttachmentRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P25 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P25 missing");
        example={"FLH","128,0,64",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              !std::strcmp(result.flh,"128,0,64"),"P25 FLH");
        example={"IsOnTurret","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              result.is_on_turret==1,"P25 IsOnTurret");
        example={"RespawnAtCreation","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<2) &&
              result.respawn_at_creation==1,"P25 RespawnAtCreation");
        example={"RespawnDelay","90",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<3) &&
              result.respawn_delay==90,"P25 RespawnDelay");
        example={"InheritCommands","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<4) &&
              result.inherit_commands==1,"P25 InheritCommands");
        example={"InheritCommands.StopCommand","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<5) &&
              result.inherit_commands_stop_command==1,"P25 InheritCommands.StopCommand");
        example={"InheritCommands.DeployCommand","no",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<6) &&
              result.inherit_commands_deploy_command==0,"P25 InheritCommands.DeployCommand");
    }
    {
        auto read=tP06->visibility_rules;
        PH_VisibilityRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P26 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P26 missing");
        example={"RadarJamHouses","enemies",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              !std::strcmp(result.radar_jam_houses,"enemies"),"P26 RadarJamHouses");
        example={"RadarInvisibleToHouse","enemies",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<1) &&
              !std::strcmp(result.radar_invisible_to_house,"enemies"),"P26 RadarInvisibleToHouse");
    }
    {
        auto read=tP06->relation_rules;
        PH_RelationRulesV1 result{};
        result.present=123;
        check(read && read(&cfg,"T",&result,sizeof(result)-1)==-1 && result.present==123,"P30 short buffer");
        example={"no_key","x",YR_INI_RULES,nullptr};
        check(!read(&cfg,"T",&result,sizeof(result)) && !result.present,"P30 missing");
        example={"BuildingRadioLink.SyncOwner","yes",YR_INI_RULES,nullptr};
        check(read(&cfg,"T",&result,sizeof(result))==1 && result.present==(1u<<0) &&
              result.building_radio_link_sync_owner==1,"P30 BuildingRadioLink.SyncOwner");
    }
    PH_LifeRulesV1 out{};
    example={"IronCurtain.KeptOnDeploy","yes",YR_INI_RULES,"no"};
    check(tP06->life_rules(&cfg,"T",&out,sizeof(out))==1 && !out.iron_curtain_kept_on_deploy,"explicit false");
    example.overlay="invalid";
    check(tP06->life_rules(&cfg,"T",&out,sizeof(out))==1 && out.iron_curtain_kept_on_deploy,"bad map preserves rules");
    PH_MovementRulesV1 move{};
    example={"DamagedSpeed","nan",YR_INI_RULES,"invalid"};
    check(tP06->movement_rules(&cfg,"T",&move,sizeof(move))==0 && !move.present,"finite scalars only");
}
