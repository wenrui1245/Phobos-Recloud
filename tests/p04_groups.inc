// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct Context { int transferReads=0;bool damaged=false; } context;
    YR_SidebarConfigV2 groupCfg{};
    groupCfg.context=&context;
    groupCfg.read=[](void* user,uint32_t source,const char* section,const char* key,char* out,uint32_t cap)->int32_t {
        auto& data=*static_cast<Context*>(user);
        const char* v="";
        if (source!=YR_INI_RULES) return 0;
        if (!strcmp(section,"AttachEffectTypes")) v=*key=='1' ? "Aura" : "Fade";
        else if (!strcmp(section,"Aura")) {
            if (!strcmp(key,"Groups")) v="Front,Rear,front";
            if (!strcmp(key,"AllowTransfer")) { ++data.transferReads;v="on"; }
            if (!strcmp(key,"Cumulative")) v="Y";
            if (!strcmp(key,"Cumulative.MaxCount")) v="3";
        } else if (!strcmp(section,"Fade")) {
            if (!strcmp(key,"Groups")) v="Rear";
            if (!strcmp(key,"AutoDeath.Behavior")) v="VaNiSh";
            if (!strcmp(key,"AutoDeath.VanishAnimation")) v="SMOKE,none,FLASH";
            if (!strcmp(key,"AllowTransfer")) v="invalid";
        } else if (!strcmp(section,"Launcher") || !strcmp(section,"Lab")) {
            if (!strcmp(section,"Lab")) {
                if (strncmp(key,"SpyEffect.",10)) return 0;
                key+=10;
            }
            if (!strcmp(key,"AttachEffect.RemoveGroups")) v="Front,Rear,front";
            if (!strcmp(key,"AttachEffect.RemoveTypes") && !strcmp(section,"Lab")) v="Aura,aura";
            if (!strcmp(key,"AttachEffect.CumulativeRemoveMinCounts")) v="1,2,9";
            if (!strcmp(key,"AttachEffect.CumulativeRemoveMaxCounts")) {
                if (data.damaged) return int32_t(cap)-1;
                v="4,5,10";
            }
            if (!strcmp(key,"AttachEffect.AttachTypes")) v="Aura";
            if (!strcmp(key,"AttachEffect.DurationOverrides")) v="2147483648";
        } else if (!strcmp(section,"Capped")) {
            if (!strcmp(key,"AttachEffect.AttachTypes")) v="Aura";
            if (!strcmp(key,"AttachEffect.CumulativeSourceMaxCount")) v="1";
            if (!strcmp(key,"AttachEffect.CumulativeRefreshSameSourceOnly")) v="on";
        }
        return std::snprintf(out,cap,"%s",v);
    };
    attach->begin(&groupCfg,aeHas,aeKeys);
    const auto query=[&](int kind) {
        YR_BEventV1 input{sizeof(input)};
        input.stage=YR_B_LAYER_INPUT;input.kind=kind;
        input.data.edit.name=kind==1 ? "Launcher" : "Lab";
        YR_BReplyV1 result{sizeof(result)};
        return air[14](module.user,&input,&result)==YR_B_SET ? result.edits : nullptr;
    };
    attach->bind(&groupCfg,aeHas,"Launcher",YR_AE_WEAPON);
    attach->bind(&groupCfg,aeHas,"Lab",YR_AE_UNIT);
    const auto checkCounts=[](const YR_BLayerEditV1* b) {
        return b && b->remove_count==2 && !strcmp(b->remove[0].name,"Aura") &&
            b->remove[0].minimum==1 && b->remove[0].maximum==4 &&
            !strcmp(b->remove[1].name,"Fade") && b->remove[1].minimum==2 && b->remove[1].maximum==5;
    };
    Verify(checkCounts(query(1)) && checkCounts(query(2)),"X061/X014 overlapping groups must not shift removal counts");
    const auto* aura=reinterpret_cast<const YR_AttachTransferRuleV1*>(attach->rule("Aura"));
    const auto* fade=reinterpret_cast<const YR_AttachTransferRuleV1*>(attach->rule("Fade"));
    Verify(aura && fade && aura->prefix.group_count==2 && aura->transfer==1 && fade->transfer==-1 &&
        context.transferReads==1,"N001/I004 group set and transfer tri-state read once");
    Verify(fade->prefix.base.struct_size>=sizeof(YR_AttachDeathRuleV1) &&
        aura->prefix.base.struct_size>=sizeof(YR_AttachDeathRuleV1),"optional automatic death policy");
    const auto* disappearing=reinterpret_cast<const YR_AttachDeathRuleV1*>(fade);
    Verify(disappearing->behavior==YR_AE_DEATH_VANISH && disappearing->animation_count==2 &&
        !strcmp(disappearing->animations[0],"SMOKE") && !strcmp(disappearing->animations[1],"FLASH") &&
        !reinterpret_cast<const YR_AttachDeathRuleV1*>(aura)->behavior,"effect-only disappearance and ordinary effect");
    const auto* weaponBatch=query(1);
    Verify(weaponBatch && weaponBatch->add_count==1 && !weaponBatch->add[0].duration,
        "X061 integer overflow keeps the default duration");
    attach->bind(&groupCfg,aeHas,"Capped",YR_AE_WARHEAD);
    const auto* binding=attach->binding("Capped",YR_AE_WARHEAD);
    Verify(binding && binding->same_source && binding->add.count==1,"N001 source-only policy on");
    const auto decide=reinterpret_cast<const YR_AttachDecisionsV1*>(attach)->decide;
    YR_AttachTimingV1 timing{{sizeof(timing),"Aura",binding,binding->add.items,2,3,8,1,1,1,15},7};
    Verify(decide(&timing.base)==2,"N001 at source cap below global cap, refresh only after subtracting wait");
    timing.pending=6;
    Verify(!decide(&timing.base),"N001 shorter grant cannot replace a longer active duration");
    timing.base.source_count=0;timing.base.eligible_count=timing.base.same_source=0;
    timing.base.remaining=timing.pending=0;
    Verify(decide(&timing.base)==1,"N001 unrelated source below global capacity");
    timing.base.count=3;
    Verify(!decide(&timing.base),"N001 unrelated source at global cap");
    context.damaged=true;
    attach->bind(&groupCfg,aeHas,"Lab",YR_AE_UNIT);
    Verify(!query(2) && checkCounts(query(1)),"X014 invalid rebind retires only the building batch");
    context.damaged=false;
    attach->bind(&groupCfg,aeHas,"Lab",YR_AE_UNIT);
    Verify(checkCounts(query(2)),"X014 rebind after failure");
    attach->reset();
    Verify(!query(1) && !query(2),"X061/X014 no edit after reset");
}
