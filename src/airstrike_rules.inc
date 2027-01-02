// SPDX-License-Identifier: GPL-3.0-or-later
// Configuration only. The public catalog exposes type ordinals, not live teams.
void BindDropTeams(State& s,const Rules& g) {
    if (s.teamReady || !s.api->catalog) return;
    const int count=s.api->catalog(YR_CATALOG_TEAM,-1,nullptr,0);
    if (count<0) return;
    // No reverse lookup for aimd.ini. Resolve once against the same index
    // used for spawn queues. The allocation callback is a single lookup.
    decltype(s.teams) plans;
    // Use the existing team catalog pass for release overrides too.
    constexpr auto key="SetRecruitableOnLiberate";
    // Both settings use the same rule. Negative preserves the native
    // decision, zero forbids recruitment and positive values allow it.
    const auto releaseRule=[&](const char* section,uint32_t layer,int fallback) {
        int value=fallback;
        YRpp::Ini::Read<80>(g.ini,section,key,layer,YR_INI_MAP,[&](auto text) {
            int parsed{};
            if (!YRpp::Ini::Integer(text,parsed)) {
                uint32_t flag{};
                if (!YRpp::Ini::Boolean(text,flag)) return false;
                parsed=int(flag);
            }
            value=parsed;
            return true;
        });
        return value;
    };
    const int fallback=s.recruit.release ? releaseRule(g.section,YR_INI_RULES,-1) : -1;
    decltype(s.recruit.byTeam) overrides;
    bool complete=true;
    for (int i=0;i<count;++i) {
        char id[128]{},name[96]{};
        if (s.api->catalog(YR_CATALOG_TEAM,i,id,sizeof(id))!=1 || !*id || id[127]) {
            complete=false;
            continue;
        }
        if (s.recruit.release) {
            const int value=releaseRule(id,YR_INI_AI,fallback);
            if ((value>0)!=(fallback>0) || (value<0)!=(fallback<0)) overrides.emplace(i,value);
        }
        if (!s.plane) continue;
        if (Rules{g.ini,id}.text("ParaDropAircraft",name,YR_INI_AI,YR_INI_MAP)!=Result::Applied) continue;
        if (!IndexTypes(s)) return;
        const auto it=s.byName.find(Fold(name));
        if (it!=s.byName.end() && it->second>=0 && it->second%4==YR_TYPE_AIRCRAFT)
            plans.emplace(i,it->second/4);
    }
    s.teams.swap(plans);
    s.recruit.byTeam.swap(overrides);
    s.recruit.onRelease=complete ? fallback : -1;
    s.teamReady=true;
}
int MissionRule(const Rules& c,const char* key,int fallback) {
    // Public event kind 3 uses the native mission ordinal. Resolve each
    // configured name at bind time, never on a live paradrop.
    static const std::map<std::string,int,CaseLess> names{
        {"Sleep",0},{"Attack",1},{"Move",2},{"QMove",3},{"Retreat",4},{"Guard",5},
        {"Sticky",6},{"Enter",7},{"Capture",8},{"Eaten",9},{"Harvest",10},{"Area Guard",11},
        {"Return",12},{"Stop",13},{"Ambush",14},{"Hunt",15},{"Unload",16},{"Sabotage",17},
        {"Construction",18},{"Selling",19},{"Repair",20},{"Rescue",21},{"Missile",22},{"Harmless",23},
        {"Open",24},{"Patrol",25},{"Paradrop Approach",26},{"Paradrop Overfly",27},{"Wait",28},
        {"Attack Move",29},{"Spyplane Approach",30},{"Spyplane Overfly",31}};
    YRpp::Ini::Read<64>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view token) {
        char name[48]{};
        if (!Text::ParseName(token,name)) return false;
        const auto it=names.find(name);
        if (it==names.end()) return false;
        fallback=it->second;
        return true;
    });
    return fallback;
}
void ConfigureLanding(State& s,const Rules& c,const Rules& g,int kind,int index) {
    if (kind!=YR_TECHNO_UNIT && kind!=YR_TECHNO_INFANTRY) return;
    const auto key=uint64_t(index)*4+kind;
    const auto human=MissionRule(c,"ParadropMission",MissionRule(g,"ParadropMission",5));
    const auto ai=MissionRule(c,"AIParadropMission",MissionRule(g,"AIParadropMission",15));
    s.missions.insert_or_assign(key,LandingPlan{human,ai});
}
// Caller color and target permission use different sources. Only AIR_DRAW
// reads the former. The draw callback never changes simulation state.
int LineColor(const Rules& c,int fallback) {
    YRpp::Ini::Read<80>(c.ini,c.section,"AirstrikeLineColor",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view text) {
            int32_t rgb[3]{};
            if (!Text::ParseRGB(text,rgb)) return false;
            fallback=(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];
            return true;
        });
    return fallback;
}
enum TargetMask { FootSoldier=1,Vehicle=2,Structure=4 };
// Mix FootClass_IronCurtain_Organics. Resolve nullable type overrides
// independently for the mode and the warhead, including ordinal zero.
State::Curtain CurtainRule(const State& s,const Rules& cfg,const char* mode,const char* kill,
                           State::Curtain p) {
    char name[128]{};
    if (cfg.text(mode,name)==Result::Applied) {
        if (!_stricmp(name,"kill")) p.mode=0;
        else if (!_stricmp(name,"invulnerable")) p.mode=1;
        else if (!_stricmp(name,"ignore")) p.mode=2;
    }
    if (cfg.text(kill,name)==Result::Applied) {
        const auto it=s.warheadIndex.find(name);
        if (it!=s.warheadIndex.end() && it->second>=0) p.warhead=it->second;
    }
    return p;
}
// Mix WarheadType/Detonate.cpp:55-107. The audience, local redraw and
// coverage are owned by the host. Both actions belong to one impact.
int32_t __cdecl ImpactView(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_AREA_VIEW || !e->owner.generation || e->owner.slot<0 || e->owner.id<0 ||
        (e->actor.registration && e->actor.generation!=e->owner.generation) ||
        e->type_index<0 || e->data.combat.warhead!=e->type_index) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.areaView || !s.strikeReady || s.views.empty()) return YR_B_PASS;
    const auto it=s.views.find(CombatOrdinal(s,*e,YR_TYPE_WARHEAD,e->type_index));
    if (it==s.views.end()) return YR_B_PASS;
    out->value=1;
    out->dx=it->second.reveal;
    out->dy=it->second.cover;
    return YR_B_SET;
}
int32_t __cdecl HitCredits(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_HIT_CREDITS || !e->owner.generation || e->owner.slot<0 ||
        (e->kind!=1 && e->kind!=2) || e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.hitCredits || !s.strikeReady || s.transactions.empty()) return YR_B_PASS;
    const auto it=s.transactions.find(CombatOrdinal(s,*e,YR_TYPE_WARHEAD,e->type_index));
    if (it==s.transactions.end()) return YR_B_PASS;
    // Preflight tests expenses only. A detonation may retain the source
    // house even after the firing unit is gone. Only the host posts money.
    if (e->kind==1 && (it->second>=0 || !e->actor.registration ||
        e->actor.generation!=e->owner.generation)) return YR_B_PASS;
    out->value=it->second;
    return YR_B_SET;
}
void ConfigureStrikes(State& s,const Rules& c,int kind,int index) {
    if (!s.strikeReady) {
        s.combatGaps.clear();
        s.views.clear();s.rings.clear();s.warheadIndex.clear();s.curtains.clear();s.transactions.clear();
        if (s.ops) AlertDefaults(s.alerts,Rules{c.ini,"AudioVisual"});
        s.hitOverrides.clear();s.lighting.flashes.clear();
        s.impacts.resetRules();
        s.worldBlast.reset();
        s.deathSequences.clear();s.crewLosses.clear();
        s.carrierHit.reset();
        s.hitOrders.reset();
        s.postHit.resetRules();
        s.parasites.clear();
        s.ammoEffects.reset();
        s.mapEffects.reset();
        s.warheads.reset();
        s.suppressAI.clear();
        s.warheads.negative=Rules{c.ini,"General"}.flag("ApplyModifiersOnNegativeDamage",0)!=0;
        const Rules damage{c.ini,"CombatDamage"};
        s.hitMode=stacking(damage,YR_DURATION_NATIVE);
        s.preserve=!Rules{c.ini,"General"}.flag("DecloakDamagedTargets",1);
        s.scatter=damage.flag("Warhead.PreventScatter",-1);
        s.psychedelic.clear();s.penetrate.clear();
        s.releases.clear();
        s.delays.clear();
        const int delay=s.controlChange && s.controlRule ?
            Rules{c.ini,"General"}.number("MindControl.ThreatDelay",0,0,INT_MAX) : 0;
        if (s.delivery || s.hitOrders.handler || s.supers.next || s.supers.plan || s.supers.eligible || s.supers.pick || s.supers.pulse || s.events) BindDeliveries(s,c);
        const int silent=s.releaseHit ? Rules{c.ini,"AudioVisual"}.flag("RemoveMindControl.Silent",0) : 0;
        const bool allies=s.frenzyHit && damage.flag("AllowBerzerkOnAllies",0);
        s.frenzyMission=MissionRule(damage,"BerzerkMission",15);
        s.controlled=damage.flag("AutoTarget.InsignificantWhenMindControlled",-1);
        s.lineDefault=LineColor(Rules{c.ini,"AudioVisual"},-1);
        const int count=s.api->catalog ? s.api->catalog(YR_TYPE_WARHEAD,-1,nullptr,0) : -1;
        if (s.incomeReceipt) s.damageLabels.begin(count);
        // Only the public forward catalog maps a warhead INI name to the
        // event ordinal. Parse its sparse overrides once per configuration.
        for (int i=0;i<count;++i) {
            char id[128]{};
            if (s.api->catalog(YR_TYPE_WARHEAD,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
            const Rules wh{c.ini,id};
            s.warheads.bind(wh,damage,i,WeaponFilter::Mask(wh,"AffectsVeterancy",WeaponFilter::List::Ranks,7));
            if (s.provoke && wh.flag("SuppressRetaliation.AI",0)==1) s.suppressAI.insert(i);
            BindImpact(s,wh,i);
            if (s.incomeReceipt) s.damageLabels.bind(wh,i);
            if (s.alerts.enabled) {
                const int suppress=wh.flag("CombatAlert.Suppress",wh.flag("Nonprovocative",0) ? 1:-1);
                if (s.alertPreview && suppress>=0) s.alerts.suppression.emplace(i,suppress!=0);
            }
            BindWorldBlast(s,wh,i);
            BindCarrierHit(s,wh,i);
            const int seq=wh.number("NotHuman.DeathSequence",0,1,INT_MAX);
            if (seq>0) s.deathSequences.push_back({i,0,(std::min)(5,seq)});
            static_assert(YR_LOSS_NO_CREW==1 && YR_LOSS_NO_PASSENGERS==2 && YR_LOSS_NO_OCCUPANTS==4);
            const auto flags=EscapeFlags(wh.flag("PreventCrewEscape",0),wh.flag("PreventPassengerEscape",0),
                wh.flag("PreventOccupantEscape",0));
            if (flags) s.crewLosses.push_back({i,flags,0});
            BindHitOrders(s,wh,i);
            ReadParasite(s,wh,damage,i);
            BindAmmoEffects(s,wh,i);
            BindPostHit(s.postHit,wh,damage,i);
            BindMapEffects(s,wh,i);
            if (s.ops) Light::Override(s.lighting,i,wh);
            if (wh.flag("SuppressWreckage",0)) s.wreckage.suppress.insert(i);
            if (wh.flag("ActivateWreckage",0)) s.wreckage.activate.insert(i);
            char ring[128]{};
            if (s.art && wh.text("MindControl.Anim",ring)==Result::Applied) {
                if (!_stricmp(ring,"<none>") || !_stricmp(ring,"none")) s.rings.emplace(i,-1);
                else if (IndexAnims(s,c.ini)) {
                    const auto found=s.animNames.find(Fold(ring));
                    if (found!=s.animNames.end() && found->second>=0) s.rings.emplace(i,found->second);
                }
            }
            const auto [entry,added]=s.warheadIndex.try_emplace(id,i);
            if (!added) entry->second=-1;
            if (s.areaView) {
                const int reveal=wh.number("Reveal",0,INT_MIN,INT_MAX);
                const int cover=wh.number("CreateGap",0,INT_MIN,INT_MAX);
                // Never broaden or silently clamp an unsupported radius.
                if ((reveal || cover) && reveal<=10 && cover<=40)
                    s.views.emplace(i,State::ViewImpact{reveal<0 ? -1:reveal,cover<0 ? -1:cover});
            }
            if (s.hitCredits) {
                const int cash=wh.number("TransactMoney",0,-INT_MAX,INT_MAX);
                if (cash) s.transactions.emplace(i,cash);
            }
            if (s.controlChange && s.controlRule) {
                const int n=wh.number("MindControl.ThreatDelay",delay,0,INT_MAX);
                if (n>0) s.delays.emplace(i,n);
            }
            if (s.releaseHit || s.changeHit || s.parasiteExit) {
                try {BindRelease(s,wh,i,silent);} catch (...) {s.releases.erase(i);}
            }
            if (allies && wh.flag("Psychedelic",0)) s.psychedelic.insert(i);
            if (s.api->hit_rule) {
                const int mode=stacking(wh,s.hitMode);
                const int keep=!wh.flag("DecloakDamagedTargets",!s.preserve);
                if (mode!=s.hitMode || keep!=s.preserve) s.hitOverrides.push_back({i,mode,keep});
            }
            if (s.timing) ConfigureScale(s,wh,i);
            const int iron=wh.flag("PenetratesIronCurtain",-1);
            const int force=wh.flag("PenetratesForceShield",iron);
            if (s.protection && (iron>=0 || force>=0)) s.penetrate.emplace(i,State::Penetrate{iron,force});
            if (s.taunts.api) {
                auto& p=s.taunts.policies[id];
                p.index=i;
                p.enabled=wh.flag("Taunt",0) && ReadAffect(wh,p.filter);
                p.iron=iron==1;
                p.force=force==1;
            }
            YRpp::Ini::Read<256>(c.ini,id,"AirstrikeTargets",YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view list) {
                    int mask=0;
                    // The ordered list is read once, never on Can_Fire.
                    for (;;) {
                        const auto pos=list.find(',');
                        char key[24]{};
                        if (!Text::ParseName(list.substr(0,pos),key)) return false;
                        if (!_stricmp(key,"infantry")) mask|=FootSoldier;
                        else if (!_stricmp(key,"units")) mask|=Vehicle;
                        else if (!_stricmp(key,"buildings")) mask|=Structure;
                        else if (!_stricmp(key,"all")) mask|=FootSoldier|Vehicle|Structure;
                        else if (_stricmp(key,"none")) return false;
                        if (pos==list.npos) break;
                        list.remove_prefix(pos+1);
                    }
                    s.targetMasks.insert_or_assign(i,mask);
                    return true;
                });
        }
        s.veinWarhead=-1;
        char vein[128]{};
        if (s.veinPulse && damage.text("VeinholeWarhead",vein)==Result::Applied) {
            const auto found=s.warheadIndex.find(vein);
            if (found!=s.warheadIndex.end() && found->second>=0) {
                // Only configured sessions need reply storage. Reserve it
                // once so a pulse never reallocates or exposes a partial hit.
                try {
                    s.veinHits.reserve(s.veinDirect ? YR_B_MAX_PULSE : YR_B_MAX_ACTIONS);
                    s.veinWarhead=found->second;
                } catch (...) {s.veinWarhead=-1;}
            }
        }
        s.defaults.iron=CurtainRule(s,damage,"IronCurtain.EffectOnOrganics","IronCurtain.KillOrganicsWarhead",{});
        s.defaults.force=CurtainRule(s,damage,"ForceShield.EffectOnOrganics","ForceShield.KillOrganicsWarhead",{});
        s.impacts.counters.finishRules(s.impacts);
        s.strikeReady=true;
    }
    if (s.worldBlast.typed) s.worldBlast.types.insert_or_assign(uint64_t(index)*4+kind,Fold(c.section));
    if (s.api->struct_size>=offsetof(YR_ActionsV1,loss_rules)+sizeof(s.api->loss_rules) && s.api->loss_rules) {
        const bool infantry=kind==YR_TECHNO_INFANTRY;
        const auto& table=infantry ? s.deathSequences : s.crewLosses;
        // The host checks NotHuman on the actual victim. Its random draw
        // precedes even an explicit warhead override; keep additive flags.
        const uint32_t defaults=infantry && c.flag("NotHuman.RandomDeathSequence",
            Rules{c.ini,"General"}.flag("NotHuman.RandomDeathSequence",0)) ? YR_LOSS_RANDOM_SEQUENCE : 0;
        if (table.size()<=65536)
            s.api->loss_rules(defaults,table.empty() ? nullptr : table.data(),uint32_t(table.size()));
    }
    const auto key=uint64_t(index)*4+kind;
    if (s.special) {
        const Rules general{c.ini,"General"}, damage{c.ini,"CombatDamage"};
        State::CombatGap gap;
        gap.walls=c.flag("AllowWeaponSelectAgainstWalls",damage.flag("AllowWeaponSelectAgainstWalls",0)) ?
            (c.flag("NoSecondaryWeaponFallback",0) ? 2 : 1) : 0;
        const double range=c.real("MindControlRangeLimit",0.,-1.e20,1.e20);
        gap.controlRange=std::isfinite(range) && range>0 ? int(std::min(range*256.,double(INT_MAX))) : 0;
        gap.updateTarget=c.flag("AttackMove.UpdateTarget",general.flag("AttackMove.UpdateTarget",0));
        if (gap.walls || gap.controlRange || gap.updateTarget) s.combatGaps.insert_or_assign(key,gap);
        else s.combatGaps.erase(key);
    }
    if (s.alerts.enabled) AlertType(s.alerts,c,key,s.alertPreview!=0);
    if (s.special && kind!=YR_TECHNO_BUILDING) {
        const auto iron=CurtainRule(s,c,"IronCurtain.Effect","IronCurtain.KillWarhead",s.defaults.iron);
        const auto force=CurtainRule(s,c,"ForceShield.Effect","ForceShield.KillWarhead",s.defaults.force);
        if (iron.mode!=s.defaults.iron.mode || iron.warhead!=s.defaults.iron.warhead ||
            force.mode!=s.defaults.force.mode || force.warhead!=s.defaults.force.warhead)
            s.curtains.insert_or_assign(key,State::Curtains{iron,force});
        else s.curtains.erase(key);
    }
    const int color=LineColor(c,-1);
    const int allow=c.flag("AllowAirstrike",-1);
    const int tint=c.number("LaserTargetColor",-1,0,15);
    if (color>=0 || allow>=0 || tint>=0) s.strikeTypes.insert_or_assign(key,StrikeType{color,tint,allow});
    else s.strikeTypes.erase(key);
}
int StrikeTarget(const State& s,const YR_BEventV1& e) {
    if (e.data.scene.palette<0 || !s.strikeReady || !s.reader || !s.reader->read ||
        !ValidHitTarget(e)) return -1;
    YR_TechnoSnapshotV1 target{};
    if (s.reader->read(&e.target,YR_TECHNO_ANY_TYPE,&target)!=YR_TECHNO_OK ||
        target.type_index<0 || target.strength<=0) return -1;
    const int ordinal=CombatOrdinal(s,e,YR_TYPE_WARHEAD,e.data.scene.palette);
    if (ordinal<0) return -1;
    const auto mask=s.targetMasks.find(ordinal);
    const int allowed=mask==s.targetMasks.end() ? Structure : mask->second;
    const auto it=s.strikeTypes.find(uint64_t(target.type_index)*4+e.target.kind);
    const auto* type=it==s.strikeTypes.end() ? nullptr : &it->second;
    const bool building=e.target.kind==YR_TECHNO_BUILDING;
    const auto flags=e.data.scene.flags;
    if (building && !(flags&YR_B_TARGET_BUILDING_FACTS))
        return type && type->allow==0 ? 0 : -1;
    const int category=e.target.kind==YR_TECHNO_INFANTRY ? FootSoldier :
        building && !(flags&YR_B_TARGET_STRANGE) ? Structure : Vehicle;
    if (!(allowed&category)) return 0;
    if (type && type->allow>=0) return type->allow;
    return !building || (flags&YR_B_TARGET_CAN_C4) ? 1 : 0;
}
int32_t __cdecl SpecialDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    // Optional combat decisions, scoped to the live actor type. Older hosts
    // never issue these kinds and retain their original behavior.
    if (e->stage==YR_B_SPECIAL_RULE && s.special && e->kind>=YR_B_COMBAT_WALL_SELECT && e->kind<=YR_B_COMBAT_ATTACK_MOVE_REFRESH) {
        if (!e->actor.registration || !e->actor.generation || e->actor.id<=0 ||
            e->instance!=e->actor.id || unsigned(e->actor.kind)>YR_TECHNO_BUILDING ||
            (e->owner.generation && e->owner.generation!=e->actor.generation)) return YR_B_PASS;
        const auto it=s.combatGaps.find(uint64_t(e->type_index)*4+e->actor.kind);
        if (it==s.combatGaps.end()) return YR_B_PASS;
        out->value=e->kind==YR_B_COMBAT_WALL_SELECT ? it->second.walls : e->kind==YR_B_COMBAT_CONTROL_RANGE ? it->second.controlRange : it->second.updateTarget;
        return YR_B_SET;
    }
    if (e->stage==YR_B_SPECIAL_RULE && s.special && e->kind==YR_B_COMBAT_ARC_FOUNDATION &&
        s.runs.ready && e->actor.registration && e->data.scene.frame>=0) {
        const auto it=s.projectiles.profiles.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->data.scene.frame));
        if (it==s.projectiles.profiles.end() || !it->second.foundation) return YR_B_PASS;
        out->value=1;return YR_B_SET;
    }
    if (e->stage==YR_B_SPECIAL_RULE && s.special && e->kind==YR_B_COMBAT_AMBIENT_WARHEAD && e->actor.registration &&
        e->actor.generation && e->instance==e->actor.id && s.runs.ready && s.ops && s.ops->asset &&
        e->data.scene.resource>=0) {
        const int weapon=CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->data.scene.resource);
        const auto it=s.extras.ambientWarheads.find(weapon);
        if (it==s.extras.ambientWarheads.end()) return YR_B_PASS;
        const int warhead=s.ops->asset(e->actor.generation,YR_TYPE_WARHEAD,it->second.c_str(),-1);
        if (warhead<0) return YR_B_PASS;
        out->value=warhead;return YR_B_SET;
    }
    // Only the host knows the active production art and whether a slot
    // was already paused. Leave actual power and restoration untouched.
    if (e->stage==YR_B_SPECIAL_RULE && s.special && e->kind==6) {
        if (s.temporalPower!=0 || e->actor.kind!=YR_TECHNO_BUILDING || !e->actor.registration ||
            !e->actor.generation || e->actor.generation!=e->owner.generation ||
            e->actor.id!=e->instance || e->instance<0 || e->data.scene.frame<0) return YR_B_PASS;
        out->value=0;
        return YR_B_SET;
    }
    if (e->stage==YR_B_SPECIAL_RULE && s.special && (e->kind==4 || e->kind==7))
        return WeaponFilter::Special(s,*e,*out);
    if (e->stage==YR_B_SPECIAL_RULE && s.special && e->kind==21)
        return MultiSlot::Secondary(s,*e,*out);
    if (e->stage==YR_B_SPECIAL_RULE && s.special && s.strikeReady &&
        (e->kind==1 || e->kind==2) && e->actor.registration && e->actor.generation &&
        (!e->owner.generation || e->owner.generation==e->actor.generation) &&
        e->actor.id>0 && e->instance==e->actor.id && unsigned(e->actor.kind)<YR_TECHNO_BUILDING) {
        const auto it=s.curtains.find(uint64_t(e->type_index)*4+e->actor.kind);
        const auto& pair=it==s.curtains.end() ? s.defaults:it->second;
        const auto& p=(e->data.scene.flags&1) ? pair.force:pair.iron;
        const int value=e->kind==1 ? p.mode : (p.mode>0 ? -1:p.warhead);
        if (value<0) return YR_B_PASS;
        out->value=value;
        return YR_B_SET;
    }
    if (e->stage==YR_B_DROP_PLANE && s.plane) {
        const auto it=s.teams.find(e->type_index);
        if (it==s.teams.end()) return YR_B_PASS;
        out->value=it->second;
    } else if (e->stage==YR_B_SPECIAL_RULE && s.special && e->kind==5) {
        const int value=StrikeTarget(s,*e);
        if (value<0) return YR_B_PASS;
        out->value=value;
    } else if (e->stage==YR_B_SPECIAL_RULE && s.special && e->kind==3 &&
               (e->actor.kind==YR_TECHNO_UNIT || e->actor.kind==YR_TECHNO_INFANTRY)) {
        const auto it=s.missions.find(uint64_t(e->type_index)*4+e->actor.kind);
        if (it==s.missions.end()) return YR_B_PASS;
        out->value=(e->data.scene.flags&2) ? it->second.human : it->second.ai;
    } else return YR_B_PASS;
    return YR_B_SET;
}
