// SPDX-License-Identifier: GPL-3.0-or-later
// Mix-ECpack 314a8b2. Exercise the actual module through the published ABI.
{
    // Old INI_EX -> Parser<T>::TryParse, ShieldTypeClass::LoadFromINI and
    // WarheadTypeExt::ExtData::LoadFromINI. Test through the DLL, including
    // map overrides, instead of calling the parser implementation directly.
    struct Row { const char* name; const char* key; const char* base; const char* map=nullptr; };
    static constexpr Row rows[]={
        {"Energy","Strength","64h"},
        {"Energy","InitialStrength","$75"},
        {"Energy","Powered","Y"},
        {"Energy","AllowTransfer","T"},
        {"Energy","ImmuneToBerserk","1"},
        {"Energy","ImmuneToCrit","on"},
        {"Energy","SelfHealing.RestartInCombat","f"},
        {"Energy","SelfHealing.RestartInCombatDelay","0aH"},
        {"Energy","Respawn.RestartInCombat","N"},
        {"Energy","AbsorbPercent","10% extra"},
        {"Energy","PassPercent","0.25extra"},
        {"Energy","ReceivedDamage.Minimum","$-3"},
        {"Energy","BracketDelta","-0Ah"},
        {"Energy","Pips","$9,0AH,11"},
        {"Energy","Tint.Color","10h,$32,FFh"},
        {"Energy","InheritArmor.Allowed","bogus,Tank"},
        {"Energy","InheritArmor.Disallowed","Drone"},
        {"Other","Strength","50"},
        {"Other","InitialStrength","-7"},
        {"Other","SelfHealing","-85.75"},
        {"Other","Respawn","125.75"},
        {"Other","InheritArmorFromTechno","yes"},
        {"Other","InheritArmor.Allowed","bogus"},
        {"Other","InheritArmor.Disallowed","Tank"},
        {"Tank","ShieldType","other"},
        {"Drone","ShieldType","Other","<none>"},
        {"Ghost","ShieldType","bogus"},
        {"B","Shield.Break","T"},
        {"B","Shield.SelfHealing.Duration","$23"},
        {"B","Shield.SelfHealing.Rate","-0.0001"},
        {"B","Shield.Respawn.Duration","0fH"},
        {"B","Shield.Respawn.RestartInCombat","f"},
        {"B","Shield.ReceivedDamage.Maximum","$21"},
        {"B","Shield.AttachTypes","Other"},
        {"B","Shield.ReplaceOnly","Y"},
        {"B","Shield.MinimumReplaceDelay","10h"},
        {"B","Shield.HitFlash","n"},
        {"B","ApplyPerTargetEffectsOnDetonate","t","f"},
        {"B","EffectsRequireVerses","N"}
    };
    int reads=0;
    YR_SidebarConfigV2 cfg{"",&reads,[](void* ctx,uint32_t layer,const char* id,const char* key,
            char* out,uint32_t cap)->int32_t {
        ++*static_cast<int*>(ctx);
        for (const auto& row:rows) {
            if (strcmp(row.name,id) || strcmp(row.key,key)) continue;
            const auto* v=layer==YR_INI_MAP ? row.map : row.base;
            return v ? std::snprintf(out,cap,"%s",v) : 0;
        }
        return 0;
    },nullptr};
    const auto* api=static_cast<const PH_ShieldFullV1*>(
        tables.rules.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldFullV1)));
    Verify(api && s->begin(&cfg,values),"Mix parser registration");
    const auto* binding=static_cast<const PH_ShieldBindingV1*>(
        tables.rules.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldBindingV1)));
    const auto inherit=reinterpret_cast<const PH_ShieldCarrierV1*>(s)->inherit;
    // A failed pointer lookup does not make an empty allow vector nonempty.
    // ShieldClass::GetArmorType consults Disallowed only with valid Allowed.
    if (binding && binding->resolve) binding->resolve([](const char* techno)->int32_t {
        return !_stricmp(techno,"Tank") || !_stricmp(techno,"Drone");
    });
    const bool allowed=inherit("Other","Tank",1)==1 && inherit("Energy","Drone",1)==0 &&
        inherit("Energy","Tank",1)==1 && inherit("Energy","bogus",1)==0;
    char name[128]="sentinel";
    const int before=reads;
    const bool bound=binding && binding->carrier && binding->carrier(&cfg,"Tank",name,sizeof(name))==1 &&
        !strcmp(name,"Other") && reads-before==2 && !binding->carrier(&cfg,"Drone",name,sizeof(name)) &&
        !binding->carrier(&cfg,"Ghost",name,sizeof(name)) && !binding->carrier(&cfg,"Tank",name,5) &&
        !strcmp(name,"Other") && !binding->carrier(nullptr,"Tank",name,sizeof(name));
    PH_ShieldTypeV1 t{};
    const bool numbers=api->type(&cfg,"Energy",&t) && t.rule.maximum==100 &&
        t.rule.initial==75 && t.powered && t.transfer==1 && t.immune_berserk && !t.immune_crit &&
        !t.heal.restart && t.heal.delay==10 && !t.respawn.restart && t.minimum==-3 && t.rule.offset==-10 &&
        t.absorb==double(10.f*.01f) && t.pass==.25 && t.visual.pips[0]==9 && t.visual.pips[1]==10 &&
        t.visual.pips[2]==11 && t.visual.tint[0]==16 && t.visual.tint[1]==32 && t.visual.tint[2]==255;
    // SetHP uses only min(amount, Strength). GetPercentageAmount truncates
    // fixed amounts. RespawnShield assigns the result directly, even > Strength.
    const bool amounts=api->type(&cfg,"Other",&t) && t.rule.initial==-7 &&
        t.rule.heal==-85 && t.rule.respawn==125 && t.heal.amount==-85.75 && t.respawn.amount==125.75;
    PH_ShieldEffectsV1 wh{};
    const bool effects=api->effects(&cfg,"B",&wh) && wh.shatter && wh.heal.duration==23 &&
        !wh.heal.rate && wh.respawn.duration==15 && !wh.respawn.restart &&
        wh.has_max && wh.maximum==21 && wh.edits.replace_only && wh.edits.minimum_delay==16 &&
        !wh.fx.flash && !wh.detonate && !wh.require_verses;
    if (!(numbers && amounts && effects && allowed && bound))
        std::fprintf(stderr,"Mix 314a8b2 type=%d recovery=%d (%d,%d,%d) warhead=%d (%d,%d,%d) allow=%d binding=%d\n",
            int(numbers),int(amounts),t.rule.initial,t.rule.heal,t.rule.respawn,int(effects),
            wh.shatter,wh.heal.duration,wh.respawn.duration,int(allowed),int(bound));
    Verify(numbers && amounts && effects,"Mix INI_EX, absolute recovery and warhead overrides");
    Verify(allowed && bound && binding->resolve && s->struct_size==sizeof(PH_ShieldBindingV1),
        "Mix resolved techno list and one ShieldType read per layer");
    Verify(!s->begin(nullptr,nullptr) && !binding->carrier(&cfg,"Tank",name,sizeof(name)) &&
        s->begin(&cfg,values) && inherit("Other","Tank",1)==0,"Mix resolver reset and old host fallback");
    Verify(s->begin(&config,values),"restore signed shield fixture");
}
{
    YR_SidebarConfigV2 fixture{"",nullptr,[](void*,uint32_t src,const char* id,const char* key,
                                             char* out,uint32_t n)->int32_t {
        const bool map=src==YR_INI_MAP;
        const char* value=nullptr;
        if (!strcmp(id,"Tank") && !map && !strcmp(key,"ShieldType")) value="Energy";
        if (!strcmp(id,"Energy")) {
            if (!map && !strcmp(key,"Strength")) value="100";
            if (!strcmp(key,"InitialStrength")) value=map?"<default>":"25";
        }
        if (!strcmp(id,"Change")) {
            if (!map && !strcmp(key,"Shield.Penetrate")) value="yes";
            if (!map && !strcmp(key,"Shield.AffectTypes")) value="Energy";
            if (!strcmp(key,"Shield.Penetrate.Types")) value=map?"<DeFAult>":"Other";
            if (!map && !strcmp(key,"Shield.AttachTypes")) value="Unregistered,Energy,Other";
        }
        return value?std::snprintf(out,n,"%s",value):0;
    },nullptr};
    const auto* old=reinterpret_cast<const PH_ShieldRuntimeV1*>(s);
    Verify(s->struct_size>=sizeof(*old) && s->begin(&fixture,values),"shield reset scenario");
    YR_ShieldRuleV1 type{};
    int32_t key=-1;
    PH_ShieldEditV1 op{};
    const auto* impactTable=reinterpret_cast<const PH_ShieldPlansV1*>(s);
    const bool reset=s->bind(&fixture,"Tank",&type) && type.initial==100;
    const bool pierce=impactTable->warhead(&fixture,"Change",&key) &&
        impactTable->impact(key,"Energy")==PH_SHIELD_PIERCE && impactTable->impact(key,"Other")==PH_SHIELD_COVER;
    const bool list=old->edit(&fixture,"Change",&op) && op.attach_count==2 &&
        !strcmp(op.attach[0],"Energy") && !strcmp(op.attach[1],"Other");
    if (!reset || !pierce || !list)
        std::fprintf(stderr,"Mix shield initial=%d (100), inherited filter=%d (1), valid names=%u (2)\n",
            int(type.initial),int(pierce),unsigned(op.attach_count));
    Verify(reset && pierce && list,"Mix shield map resets and resolved attachment order");
    Verify(s->begin(&config,values),"restore N005 baseline");
}
{
    // Real SDK table + actual DLL. Every result is checked before another
    // callback can invalidate the borrowed lists. The two layers exercise the
    // distinction between an empty list, inherited <default> and a zero value.
    struct Pair { const char* section; const char* key; const char* rule; const char* map=nullptr; };
    static constexpr Pair fixture[]={
        {"CombatDamage","ShieldApplyArmorMult","yes"},
        {"CombatDamage","ApplyPerTargetEffectsOnDetonate","no"},
        {"AudioVisual","Shield.ConditionYellow","63%"},
        {"AudioVisual","Shield.ConditionRed","27%"},
        {"AudioVisual","Pips.Shield","10,11,12"},
        {"AudioVisual","Pips.Shield.Building","21,22,23"},
        {"AudioVisual","Pips.Shield.Building.Empty","6"},
        {"AudioVisual","Pips.Shield.Background","BAR.SHP"},
        {"Energy","Strength","101"},
        {"Energy","InitialStrength","75","<none>"},
        {"Energy","ConditionRed","13%"},
        {"Energy","Armor","Heavy"},
        {"Energy","InheritArmor.From","TANK"},
        {"Energy","InheritArmorFromTechno","yes"},
        {"Energy","InheritArmor.Allowed","Tank,Boat"},
        {"Energy","InheritArmor.Disallowed","Boat"},
        {"Energy","ApplyArmorMult","no","<default>"},
        {"Energy","AllowTransfer","yes","<default>"},
        {"Energy","AllowTransfer.Convert","no"},
        {"Energy","ImmuneToCrit","yes"},
        {"Energy","ImmuneToBerserk","yes"},
        {"Energy","Powered","yes"},
        {"Energy","AbsorbPercent","1.1256"},
        {"Energy","PassPercent","-0.0005"},
        {"Energy","ReceivedDamage.Minimum","-17"},
        {"Energy","ReceivedDamage.Maximum","61"},
        {"Energy","BracketDelta","-211"},
        {"Energy","SelfHealing","-50%","<default>"},
        {"Energy","SelfHealing.Rate","0.015","<default>"},
        {"Energy","SelfHealing.RestartInCombat","no"},
        {"Energy","SelfHealing.RestartInCombatDelay","17"},
        {"Energy","SelfHealing.EnabledBy","NAREFN,GAREFN"},
        {"Energy","Respawn","2.75"},
        {"Energy","Respawn.Rate","0.125"},
        {"Energy","Respawn.RestartInCombatDelay","7"},
        {"Energy","Respawn.Anim","Grow,Heal"},
        {"Energy","Respawn.Weapon","Rise"},
        {"Energy","Pips.Building","31,32,33"},
        {"Energy","Pips.HideIfNoStrength","yes"},
        {"Energy","IdleAnim","Good"},
        {"Energy","IdleAnim.ConditionYellow","Warn"},
        {"Energy","IdleAnim.ConditionRed","Bad"},
        {"Energy","IdleAnimDamaged","Worn"},
        {"Energy","IdleAnimDamaged.ConditionYellow","Dented"},
        {"Energy","IdleAnimDamaged.ConditionRed","Critical"},
        {"Energy","IdleAnim.OfflineAction","PausedTemporal"},
        {"Energy","IdleAnim.TemporalAction","none"},
        {"Energy","HitAnim","One,Two,One"},
        {"Energy","BreakAnim","Burst"},
        {"Energy","BreakWeapon","Zap"},
        {"Energy","HitFlash","yes"},
        {"Energy","HitFlash.FixedSize","5"},
        {"Energy","HitFlash.Green","no"},
        {"Energy","HitFlash.Black","yes"},
        {"Energy","Tint.Color","14,20,225"},
        {"Energy","Tint.Intensity","37%"},
        {"Energy","Tint.VisibleToHouses","owner,enemies"},
        {"Other","Strength","50"},
        {"Other","InitialStrength","-1"},
        {"Both","Shield.Penetrate","yes"},
        {"Both","Shield.Break","yes"},
        {"Both","Shield.AffectTypes","Energy"},
        {"Both","Shield.Penetrate.Types","Other","<default>"},
        {"Both","Shield.Break.Types","Energy,Other"},
        {"Both","Shield.AbsorbPercent","0"},
        {"Both","Shield.PassPercent","25%","<default>"},
        {"Both","Shield.ReceivedDamage.Minimum","0"},
        {"Both","Shield.ReceivedDamage.Maximum","94"},
        {"Both","Shield.ReceivedDamage.MinMultiplier","0.5"},
        {"Both","Shield.ReceivedDamage.MaxMultiplier","1.2"},
        {"Both","Shield.SelfHealing.Duration","105"},
        {"Both","Shield.SelfHealing.Amount","0"},
        {"Both","Shield.SelfHealing.Rate","0.25"},
        {"Both","Shield.SelfHealing.RestartInCombat","yes"},
        {"Both","Shield.SelfHealing.RestartInCombatDelay","9"},
        {"Both","Shield.SelfHealing.Types","Other"},
        {"Both","Shield.Respawn.Duration","65"},
        {"Both","Shield.Respawn.Amount","-1","<default>"},
        {"Both","Shield.Respawn.RestartTimer","yes"},
        {"Both","Shield.Respawn.Types","none"},
        {"Both","Shield.Respawn.Anim","Revive"},
        {"Both","Shield.Respawn.Weapon","Restore"},
        {"Both","Shield.BreakAnim","Override"},
        {"Both","Shield.BreakWeapon","NewGun"},
        {"Both","Shield.HitAnim","Hit"},
        {"Both","Shield.SkipHitAnim","yes"},
        {"Both","Shield.HitFlash","no"},
        {"Both","ApplyPerTargetEffectsOnDetonate","yes","<default>"},
        {"Both","EffectsRequireVerses","no"},
        {"Gas","Psychedelic","yes"},
        {"Gas","Shield.Penetrate","yes"},
        {"Gas","Shield.Penetrate.Types","Unknown"},
        {"Reset","Shield.SelfHealing.RestartTimer","yes"},
        {"InvalidEdit","Shield.AttachTypes","Unregistered"},
        {"EditOnly","Shield.AttachTypes","Bad,energy,Other"},
        {"EditOnly","Shield.RemoveTypes","Other"},
        {"EditOnly","Shield.ReplaceOnly","yes"},
        {"EditOnly","Shield.ReplaceNonRespawning","yes"},
        {"EditOnly","Shield.InheritStateOnReplace","yes"},
        {"EditOnly","Shield.MinimumReplaceDelay","10"}
    };
    int calls=0;
    YR_SidebarConfigV2 cfg{"",&calls,[](void* ctx,uint32_t source,const char* id,const char* key,char* out,uint32_t n)->int32_t {
        ++*static_cast<int*>(ctx);
        for (const auto& row:fixture) {
            if (strcmp(row.section,id) || strcmp(row.key,key)) continue;
            const auto* v=source==YR_INI_MAP ? row.map : row.rule;
            return v?std::snprintf(out,n,"%s",v):0;
        }
        return 0;
    },nullptr};
    const auto* api=static_cast<const PH_ShieldFullV1*>(
        tables.rules.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldFullV1)));
    Verify(api && api->type && api->effects && api->matches && s->begin(&cfg,values),"Mix full shield table");
    PH_ShieldTypeV1 stage{};
    // Mix 314a8b2 Parser<double> narrows first and performs the percent
    // multiplication in binary32. The host uses a different rounding mode.
    const auto csr=_mm_getcsr();
    for (unsigned mode:{unsigned(_MM_ROUND_NEAREST),unsigned(_MM_ROUND_TOWARD_ZERO)}) {
        _mm_setcsr((csr&~_MM_ROUND_MASK)|mode);
        YR_SidebarConfigV2 numbers{"",nullptr,[](void*,uint32_t src,const char* section,const char* key,
            char* out,uint32_t cap)->int32_t {
            if (src!=YR_INI_RULES) return 0;
            const bool first=!std::strcmp(section,"Energy");
            const char* token=!std::strcmp(key,"Strength") ? "100" :
                !std::strcmp(key,"AbsorbPercent") ? "10%" :
                !std::strcmp(key,"PassPercent") ? "0.1" :
                !std::strcmp(key,"SelfHealing.Rate") ? (first ? ".01" : ".03") :
                !std::strcmp(key,"Respawn.Rate") ? (first ? ".02" : ".1") : nullptr;
            return token ? std::snprintf(out,cap,"%s",token) : 0;
        },nullptr};
        const bool ok=api->type(&numbers,"Energy",&stage);
        std::printf("Mix precision mode=%u heal=%d respawn=%d percent=%.17g decimal=%.17g\n",
            mode,stage.heal.rate,stage.respawn.rate,stage.absorb,stage.pass);
        Verify(ok && stage.heal.rate==8 && stage.respawn.rate==17 &&
            stage.absorb==double(10.f*.01f) && stage.pass==double(.1f) &&
            int(stage.absorb*100)==9 && int(stage.pass*100)==10,
            "old parser distinguishes percent and decimal, .01=8, .02=17");
        Verify(api->type(&numbers,"Other",&stage) && stage.heal.rate==26 && stage.respawn.rate==90 &&
            (_mm_getcsr()&_MM_ROUND_MASK)==mode,".03=26 and .1=90 in both host modes, caller restored");
    }
    _mm_setcsr(csr);
    Verify(api->type(&cfg,"energy",&stage) && !strcmp(stage.rule.name,"Energy") &&
        stage.rule.initial==101 && stage.rule.heal==-51 && stage.rule.respawn==2 &&
        stage.rule.offset==-211 && stage.absorb==double(1.1256f) && stage.pass==double(-.0005f) &&
        stage.minimum==-17 && stage.maximum==61,"Mix exact amount, bracket, clamping and nullable initial strength");
    Verify(stage.apply_armor && stage.powered && stage.immune_crit && stage.immune_berserk &&
        stage.transfer==-1 && !stage.convert && stage.inherit && !strcmp(stage.armor,"Heavy") &&
        !strcmp(stage.inherit_from,"TANK"),"Mix shield defaults, transfer, power and immunity");
    Verify(stage.heal.amount==-0.5 && stage.heal.has_amount && stage.heal.rate==13 && !stage.heal.restart &&
        stage.heal.delay==17 && stage.respawn.amount==2.75 && stage.respawn.rate==112 &&
        stage.respawn.restart && stage.respawn.delay==7 && stage.enabled_by.count==2 &&
        !strcmp(stage.enabled_by.names[1],"GAREFN"),"Mix signed heal and independent respawn clocks");
    const auto& v=stage.visual;
    Verify(v.yellow==double(63.f*.01f) && v.red==double(13.f*.01f) && v.pips[0]==10 && v.pips[2]==12 && v.building[1]==32 &&
        v.empty==6 && v.hide && !strcmp(v.background,"BAR.SHP") && !strcmp(v.idle[0],"Good") &&
        !strcmp(v.idle[1],"Warn") && !strcmp(v.idle[2],"Bad") && !strcmp(v.idle[3],"Worn") &&
        !strcmp(v.idle[4],"Dented") && !strcmp(v.idle[5],"Critical") && !v.temporal_action &&
        v.offline_action==4 && v.tint[0]==14 && v.tint[1]==20 && v.tint[2]==225 &&
        v.tint_intensity==double(37.f*.01f) && v.tint_houses==5,"Mix effective pips, thresholds, idle state and tint");
    Verify(v.fx.hit_anim.count==3 && !strcmp(v.fx.hit_anim.names[2],"One") &&
        v.fx.break_anim.count==1 && !strcmp(v.fx.break_anim.names[0],"Burst") &&
        v.fx.respawn_anim.count==2 && !strcmp(v.fx.respawn_anim.names[1],"Heal") &&
        !strcmp(v.fx.break_weapon,"Zap") && !strcmp(v.fx.respawn_weapon,"Rise") &&
        v.fx.flash && v.fx.flash_size==5 && v.fx.flash_black && v.fx.flash_red &&
        !v.fx.flash_green && v.fx.flash_blue,"Mix weighted animation lists, weapons and flash channels");
    const auto* carrier=reinterpret_cast<const PH_ShieldCarrierV1*>(s);
    Verify(carrier->inherit("energy","boat",1)==0 && carrier->inherit("energy","tank",1)==1,
        "Mix inherited armor uses registered shield rule");
    YR_ShieldRuleV1 signedRule{};
    Verify(api->base.named(&cfg,"Energy",&signedRule) && signedRule.heal==-51 && signedRule.offset==-128,
        "signed named attachment with compatible prefix");
    Verify(api->type(&cfg,"Other",&stage) && stage.rule.initial==-1 && !stage.heal.amount &&
        !stage.enabled_by.count && !stage.visual.fx.break_anim.count && !stage.visual.fx.respawn_anim.count &&
        stage.visual.offline_action==1 && stage.visual.temporal_action==1 && stage.visual.tint[0]==-1 &&
        stage.transfer==-1 && stage.convert==-1 && !stage.powered && !stage.immune_berserk,
        "Mix clean type rebind and inactive initial shield");
    PH_ShieldEffectsV1 wh{};
    Verify(api->effects(&cfg,"Both",&wh) && wh.shatter && !wh.detonate && !wh.require_verses &&
        wh.has_absorb && !wh.absorb && !wh.has_pass && wh.has_min && !wh.minimum && wh.has_max &&
        wh.maximum==94 && wh.max_multiplier==double(1.2f) && wh.min_multiplier==.5,"Mix independent warhead overrides");
    Verify(wh.heal.duration==105 && wh.heal.has_amount && !wh.heal.amount && wh.heal.rate==225 &&
        wh.heal.restart==1 && wh.heal.delay==9 && wh.respawn.duration==65 && !wh.respawn.has_amount &&
        wh.respawn.rate==-1 && wh.respawn.restart==-1 && wh.respawn.delay==-1 && wh.respawn.reset,
        "Mix zero and inherited modifiers are distinct");
    Verify(wh.fx.skip_hit && !wh.fx.flash && wh.fx.hit_anim.count==1 && !strcmp(wh.fx.hit_anim.names[0],"Hit") &&
        wh.fx.break_anim.count==1 && !strcmp(wh.fx.break_anim.names[0],"Override") &&
        wh.fx.respawn_anim.count==1 && !strcmp(wh.fx.respawn_anim.names[0],"Revive") &&
        !strcmp(wh.fx.break_weapon,"NewGun") && !strcmp(wh.fx.respawn_weapon,"Restore"),"Mix effect overrides");
    const int cookie=wh.cookie;
    const int configReads=calls;
    Verify(api->matches(cookie,"ENERGY")==(PH_SHIELD_MATCH_PIERCE|PH_SHIELD_MATCH_BREAK|
        PH_SHIELD_MATCH_ABSORB|PH_SHIELD_MATCH_RESPAWN) && api->matches(cookie,"Other")==
        (PH_SHIELD_MATCH_BREAK|PH_SHIELD_MATCH_HEAL|PH_SHIELD_MATCH_RESPAWN) &&
        api->matches(cookie,"Unknown")<0 && api->matches(-1,"Other")<0 && calls==configReads,
        "Mix independent per-type filters without repeated config reads");
    Verify(api->effects(&cfg,"Gas",&wh) && !wh.shatter && wh.fx.flash &&
        !(api->matches(wh.cookie,"Energy")&PH_SHIELD_MATCH_PIERCE) &&
        (api->matches(wh.cookie,"Other")&PH_SHIELD_MATCH_PIERCE),"psychedelic respects class immunity");
    Verify(api->effects(&cfg,"Reset",&wh) && !wh.heal.duration && wh.heal.reset && !wh.respawn.reset,
        "Mix reset-only healing modifier");
    PH_ShieldEditV1 op{};
    Verify(api->effects(&cfg,"EditOnly",&wh) && !wh.detonate && wh.require_verses &&
        wh.edits.attach_count==2 && !strcmp(wh.edits.attach[0],"Energy") &&
        wh.edits.remove_count==1 && !strcmp(wh.edits.remove[0],"Other") &&
        wh.edits.replace_only && wh.edits.replace_nonrespawning &&
        wh.edits.inherit_state && wh.edits.minimum_delay==10 &&
        api->base.edit(&cfg,"EditOnly",&op) && op.attach_count==2 && !strcmp(op.attach[0],"Energy") &&
        op.remove_count==1 && !strcmp(op.remove[0],"Other") && op.replace_only && op.replace_nonrespawning &&
        op.inherit_state && op.minimum_delay==10,"pure edit warheads use the configured timing");
    Verify(!api->effects(&cfg,"InvalidEdit",&wh) && !api->effects(&cfg,"Unrelated",&wh) &&
        !api->effects(nullptr,"Both",&wh) &&
        !api->type(&cfg,"Unknown",&stage) && !s->begin(nullptr,nullptr) && api->matches(cookie,"Energy")<0 &&
        !api->type(&cfg,"Energy",&stage) && !api->effects(&cfg,"Both",&wh),"Mix scenario teardown invalidates indexes");
    Verify(s->begin(&config,values),"restore signed shield baseline");
}
