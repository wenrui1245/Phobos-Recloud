// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckTechnoPolicy(const PhobosTechnoPolicyV1& api)
{
    Verify(api.struct_size >= sizeof(api) && api.semantics == 1 && api.configure_type && api.configure_global &&
        api.configure_warhead && api.configure_crates && api.configure_weapon && api.configure_timers &&
        api.configure_crate_reroll && api.configure_wall_damage && api.configure_engineer_repair &&
        api.configure_power_plant_damage &&
        api.capabilities == (PH_TECHNO_CAP_ENGINEER_REPAIR | PH_TECHNO_CAP_NO_KICK_OUT_PASSENGERS |
            PH_TECHNO_CAP_ALLOW_DAMAGE_ON_SELF | PH_TECHNO_CAP_IGNORE_FOR_BASE_CENTER |
            PH_TECHNO_CAP_TARGETING_OPTIONS | PH_TECHNO_CAP_COMBAT_TARGETING |
            PH_TECHNO_CAP_FACILITY_POWER | PH_TECHNO_CAP_CLONING_POWER |
            PH_TECHNO_CAP_POWER_PLANT_DAMAGE),
        "techno policy ABI");
    struct Config {
        const char* overrideMove;
        bool wrongSource;
        const char* allowRules;
        const char* allowMap;
        const char* waypointsRules;
        const char* waypointsMap;
        const char* canRules;
        const char* canMap;
        const char* attackRules;
        const char* attackMap;
        const char* stopAliasRules;
        const char* stopAliasMap;
        const char* stopRules;
        const char* stopMap;
        const char* globalStopAliasRules;
        const char* globalStopAliasMap;
        const char* globalStopRules;
        const char* globalStopMap;
        const char* berzerkRules;
        const char* berzerkMap;
        const char* crateRules;
        const char* crateMap;
        const char* healRules;
        const char* healMap;
        const char* freeRules;
        const char* freeMap;
        const char* capRules;
        const char* capMap;
        const char* thresholdRules;
        const char* thresholdMap;
        const char* delayRules;
        const char* delayMap;
        const char* chanceRules;
        const char* chanceMap;
        const char* timerGeneralRules[4]{};
        const char* timerGeneralMap[4]{};
        const char* timerRules[4]{};
        const char* timerMap[4]{};
        const char* wallRules;
        const char* wallMap;
        const char* engineerInfRules;
        const char* engineerInfMap;
        const char* engineerBldRules;
        const char* engineerBldMap;
        const char* soundRules;
        const char* soundMap;
        const char* selfRules;
        const char* selfMap;
        const char* kickRules;
        const char* kickMap;
        const char* kickGlobalRules;
        const char* kickGlobalMap;
        const char* ignoreRules;
        const char* ignoreMap;
        const char* disableOptimizationRules;
        const char* disableOptimizationMap;
        const char* aircraftLoanerRules;
        const char* aircraftLoanerMap;
        const char* autoTargetRules;
        const char* autoTargetMap;
        const char* autoTargetSelfRules;
        const char* autoTargetSelfMap;
        const char* autoFireAliasRules;
        const char* autoFireAliasMap;
        const char* autoFireSelfAliasRules;
        const char* autoFireSelfAliasMap;
        const char* rateDownResetRules;
        const char* rateDownResetMap;
        const char* factoryPowerRules;
        const char* factoryPowerMap;
        const char* purifierPowerRules;
        const char* purifierPowerMap;
        const char* cloningPowerRules;
        const char* cloningPowerMap;
        const char* powerPlantRules;
        const char* powerPlantMap;
    } data{};
    data.overrideMove = "no";
    data.allowRules = "yes";
    const YR_SidebarConfigV2 cfg{"",&data,
        [](void* ctx, uint32_t source, const char* section, const char* key, char* dst, uint32_t n) -> int32_t {
            auto& config = *static_cast<Config*>(ctx);
            if (source != YR_INI_RULES && source != YR_INI_MAP) config.wrongSource = true;
            const char* option = "";
            if (!strcmp(section,"P4")) {
                if (source == YR_INI_RULES && (!strcmp(key,"NoManualMove") || !strcmp(key,"NoManualEject")))
                    option = "yes";
                if (source == YR_INI_MAP) {
                    if (!strcmp(key,"NoManualMove")) option = config.overrideMove;
                    if (!strcmp(key,"Deploy.NoPassenger")) option = "t";
                    if (!strcmp(key,"Deploy.SkipPassengerUnload")) option = "1";
                    if (!strcmp(key,"NoAutoFire.AI")) option = "Yes";
                }
            }
            if (!strcmp(section,"General") && !strcmp(key,"AllowDeployControlledMCV")) {
                if (source == YR_INI_RULES) option = config.allowRules;
                if (source == YR_INI_MAP) option = config.allowMap;
            }
            if (!strcmp(section,"General") && !strcmp(key,"BuildingWaypoints")) {
                if (source == YR_INI_RULES) option = config.waypointsRules;
                if (source == YR_INI_MAP) option = config.waypointsMap;
            }
            if (!strcmp(section,"General") && !strcmp(key,"AttackMove.IgnoreWeaponCheck")) {
                if (source == YR_INI_RULES) option = config.attackRules;
                if (source == YR_INI_MAP) option = config.attackMap;
            }
            if (!strcmp(section,"STOP") || !strcmp(section,"General")) {
                const bool general = !strcmp(section,"General");
                const char* aliasRules = general ? config.globalStopAliasRules : config.stopAliasRules;
                const char* aliasMap = general ? config.globalStopAliasMap : config.stopAliasMap;
                const char* rules = general ? config.globalStopRules : config.stopRules;
                const char* map = general ? config.globalStopMap : config.stopMap;
                if (!strcmp(key,"AttackMove.StopWhenTargetAcquired")) {
                    if (source == YR_INI_RULES) option = aliasRules;
                    if (source == YR_INI_MAP) option = aliasMap;
                }
                if (!strcmp(key,"ApproachTarget.StopWhenInRange")) {
                    if (source == YR_INI_RULES) option = rules;
                    if (source == YR_INI_MAP) option = map;
                }
            }
            if (!strcmp(section,"WH") && !strcmp(key,"CanKill")) {
                if (source == YR_INI_RULES) option = config.canRules;
                if (source == YR_INI_MAP) option = config.canMap;
            }
            if (!strcmp(section,"WEAPON") && !strcmp(key,"Burst.NoDelay")) {
                if (source == YR_INI_RULES) option = config.delayRules;
                if (source == YR_INI_MAP) option = config.delayMap;
            }
            if (!strcmp(section,"WH") && !strcmp(key,"AllowDamageOnSelf")) {
                if (source == YR_INI_RULES) option = config.selfRules;
                if (source == YR_INI_MAP) option = config.selfMap;
            }
            if (!strcmp(section,"WEAPON") &&
                (!strcmp(key,"KickOutPassengers") || !strcmp(key,"AircraftWeapon.KickOutPassengers"))) {
                if (source == YR_INI_RULES) option = config.kickRules;
                if (source == YR_INI_MAP) option = config.kickMap;
            }
            if (!strcmp(section,"General") && !strcmp(key,"AircraftWeapon.KickOutPassengers")) {
                if (source == YR_INI_RULES) option = config.kickGlobalRules;
                if (source == YR_INI_MAP) option = config.kickGlobalMap;
            }
            if (!strcmp(key,"IgnoreForBaseCenter")) {
                if (source == YR_INI_RULES) option = config.ignoreRules;
                if (source == YR_INI_MAP) option = config.ignoreMap;
            }
            if (!strcmp(section,"General") && !strcmp(key,"DisableOveroptimizationInTargeting")) {
                if (source == YR_INI_RULES) option = config.disableOptimizationRules;
                if (source == YR_INI_MAP) option = config.disableOptimizationMap;
            }
            if (!strcmp(section,"AIR") && !strcmp(key,"IsALoaner")) {
                if (source == YR_INI_RULES) option = config.aircraftLoanerRules;
                if (source == YR_INI_MAP) option = config.aircraftLoanerMap;
            }
            if (!strcmp(section,"AIR")) {
                const auto pick = [&](const char* rules, const char* map) {
                    return source == YR_INI_RULES ? rules : map;
                };
                if (!strcmp(key,"AutoTargetOwnPosition"))
                    option = pick(config.autoTargetRules,config.autoTargetMap);
                if (!strcmp(key,"AutoTargetOwnPosition.Self"))
                    option = pick(config.autoTargetSelfRules,config.autoTargetSelfMap);
                if (!strcmp(key,"AutoFire"))
                    option = pick(config.autoFireAliasRules,config.autoFireAliasMap);
                if (!strcmp(key,"AutoFire.TargetSelf"))
                    option = pick(config.autoFireSelfAliasRules,config.autoFireSelfAliasMap);
                if (!strcmp(key,"RateDown.Reset"))
                    option = pick(config.rateDownResetRules,config.rateDownResetMap);
            }
            if (!strcmp(section,"UNIT") && !strcmp(key,"CrateGoodie.RerollChance")) {
                if (source == YR_INI_RULES) option = config.chanceRules;
                if (source == YR_INI_MAP) option = config.chanceMap;
            }
            if (!strcmp(section,"PLANT") && !strcmp(key,"FactoryPlant.Powered")) {
                option = source == YR_INI_RULES ? config.factoryPowerRules : config.factoryPowerMap;
            }
            if (!strcmp(section,"REFINERY") && !strcmp(key,"OrePurifier.Powered")) {
                option = source == YR_INI_RULES ? config.purifierPowerRules : config.purifierPowerMap;
            }
            if (!strcmp(section,"CLONE") && !strcmp(key,"Cloning.Powered")) {
                option = source == YR_INI_RULES ? config.cloningPowerRules : config.cloningPowerMap;
            }
            if (!strcmp(section,"POWER") && !strcmp(key,"PowerPlant.DamageFactor")) {
                option = source == YR_INI_RULES ? config.powerPlantRules : config.powerPlantMap;
            }
            if (!strcmp(section,"General") || !strcmp(section,"TIMERS")) {
                static const char* keys[] = {
                    "NoRearm.UnderEMP","NoRearm.Temporal","NoReload.UnderEMP","NoReload.Temporal"};
                const bool general = !strcmp(section,"General");
                for (int i = 0; i < 4; ++i) {
                    if (strcmp(key,keys[i])) continue;
                    if (general)
                        option = source == YR_INI_RULES ? config.timerGeneralRules[i] : config.timerGeneralMap[i];
                    else
                        option = source == YR_INI_RULES ? config.timerRules[i] : config.timerMap[i];
                }
            }
            if (!strcmp(section,"CombatDamage") && !strcmp(key,"BerzerkTargeting")) {
                if (source == YR_INI_RULES) option = config.berzerkRules;
                if (source == YR_INI_MAP) option = config.berzerkMap;
            }
            if (!strcmp(section,"CombatDamage") && !strcmp(key,"AdjacentWallDamage")) {
                if (source == YR_INI_RULES) option = config.wallRules;
                if (source == YR_INI_MAP) option = config.wallMap;
            }
            if (!strcmp(section,"ENGINF") || !strcmp(section,"ENGBLD")) {
                const bool infantry = !strcmp(section,"ENGINF");
                if (!strcmp(key,"EngineerRepairAmount")) {
                    if (source == YR_INI_RULES)
                        option = infantry ? config.engineerInfRules : config.engineerBldRules;
                    if (source == YR_INI_MAP)
                        option = infantry ? config.engineerInfMap : config.engineerBldMap;
                }
                if (!infantry && !strcmp(key,"BuildingRepairedSound")) {
                    if (source == YR_INI_RULES) option = config.soundRules;
                    if (source == YR_INI_MAP) option = config.soundMap;
                }
            }
            if (!strcmp(section,"CrateRules") && !strcmp(key,"CrateOnlyOnLand")) {
                if (source == YR_INI_RULES) option = config.crateRules;
                if (source == YR_INI_MAP) option = config.crateMap;
            }
            if (!strcmp(section,"CrateRules") && !strcmp(key,"HealBaseNoScatter")) {
                if (source == YR_INI_RULES) option = config.healRules;
                if (source == YR_INI_MAP) option = config.healMap;
            }
            if (!strcmp(section,"CrateRules")) {
                if (!strcmp(key,"FreeMCV")) option = source == YR_INI_RULES ? config.freeRules : config.freeMap;
                if (!strcmp(key,"UnitCrateVehicleCap")) option = source == YR_INI_RULES ? config.capRules : config.capMap;
                if (!strcmp(key,"FreeMCV.CreditsThreshold"))
                    option = source == YR_INI_RULES ? config.thresholdRules : config.thresholdMap;
            }
            return option ? std::snprintf(dst,n,"%s",option) : 0;
        },nullptr};
    Verify(api.configure_type(&cfg,YR_TECHNO_UNIT,"P4") == (PH_NO_MANUAL_EJECT | PH_NO_AUTO_FIRE_AI |
        PH_DEPLOY_NO_PASSENGER | PH_DEPLOY_SKIP_PASSENGER_UNLOAD), "rule/map merge and explicit no");
    data.overrideMove = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"P4") == (PH_NO_MANUAL_MOVE | PH_NO_AUTO_FIRE_AI),
        "invalid overlay retains lower layer and vehicle flags stay local");
    Verify(!api.configure_type(&cfg,YR_TECHNO_UNIT,"OTHER") && !api.configure_type(&cfg,4,"P4") &&
        !api.configure_type(nullptr,0,nullptr) && !data.wrongSource, "default off and simulation-only config sources");
    data.healRules = "no";
    Verify(api.configure_global(&cfg) == PH_ALLOW_DEPLOY_CONTROLLED_MCV,
        "global rule enables controlled MCV deployment");
    data.allowMap = "no";
    Verify(!api.configure_global(&cfg), "explicit map false overrides the global rule");
    data.allowMap = "bad";
    Verify(api.configure_global(&cfg) == PH_ALLOW_DEPLOY_CONTROLLED_MCV,
        "unparseable map overlay retains the global lower layer");
    data.allowMap = "TRUE";
    Verify(api.configure_global(&cfg) == PH_ALLOW_DEPLOY_CONTROLLED_MCV,
        "global map true enables controlled MCV deployment");
    data.attackRules = "yes";
    Verify(api.configure_global(&cfg) == (PH_ALLOW_DEPLOY_CONTROLLED_MCV | PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK),
        "global rule enables attack-move without a type weapon");
    data.attackMap = "no";
    Verify(api.configure_global(&cfg) == PH_ALLOW_DEPLOY_CONTROLLED_MCV,
        "explicit map false disables attack-move independently");
    data.attackMap = "bad";
    Verify(api.configure_global(&cfg) == (PH_ALLOW_DEPLOY_CONTROLLED_MCV | PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK),
        "unparseable attack-move overlay retains the global rule");
    data.attackRules = "no";
    data.attackMap = "TRUE";
    Verify(api.configure_global(&cfg) == (PH_ALLOW_DEPLOY_CONTROLLED_MCV | PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK),
        "global map true enables attack-move independently");
    data.attackRules = "no";
    data.attackMap = "";
    data.allowMap = "";
    data.allowRules = "no";
    Verify(!api.configure_global(&cfg) && !api.configure_global(nullptr),
        "global rule defaults off and requires a reader");
    Verify(!api.configure_global(&cfg), "BuildingWaypoints defaults off");
    data.waypointsRules = "yes";
    Verify(api.configure_global(&cfg) == PH_BUILDING_WAYPOINTS,
        "BuildingWaypoints enables building waypoint planning");
    data.waypointsMap = "no";
    Verify(!api.configure_global(&cfg), "explicit map BuildingWaypoints false overrides rules");
    data.waypointsMap = "bad";
    Verify(api.configure_global(&cfg) == PH_BUILDING_WAYPOINTS,
        "unparseable BuildingWaypoints overlay retains rules");
    data.waypointsRules = "no";
    data.waypointsMap = "TRUE";
    Verify(api.configure_global(&cfg) == PH_BUILDING_WAYPOINTS,
        "map BuildingWaypoints true enables planning independently");
    data.waypointsRules = data.waypointsMap = nullptr;
    Verify(!api.configure_global(&cfg), "BuildingWaypoints resets with the global rules");
    constexpr uint32_t stop = PH_APPROACH_STOP_IN_RANGE_SET | PH_APPROACH_STOP_IN_RANGE;
    Verify(!api.configure_type(&cfg,YR_TECHNO_BUILDING,"STOP") && !api.configure_global(&cfg),
        "approach targeting stop rules default to off");
    data.stopRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"STOP") == stop,
        "approach targeting stop rule enables a type");
    data.stopMap = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_UNIT,"STOP") == PH_APPROACH_STOP_IN_RANGE_SET,
        "explicit type false overrides the rules value");
    data.stopMap = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_UNIT,"STOP") == stop,
        "invalid type overlay retains the rules value");
    data.stopMap = "<default>";
    data.stopAliasMap = "yes";
    Verify(!api.configure_type(&cfg,YR_TECHNO_UNIT,"STOP"),
        "type reset clears the map value and shadows rules");
    data.stopMap = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_UNIT,"STOP") == stop,
        "invalid canonical keeps the alias value");
    data.stopMap = "";
    data.stopAliasMap = "";
    data.stopAliasRules = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_UNIT,"STOP") == stop,
        "canonical rules value overrides the alias");
    data.stopRules = "<default>";
    Verify(!api.configure_type(&cfg,YR_TECHNO_UNIT,"STOP"),
        "reset canonical clears the alias rules value");
    data.stopRules = "no";
    data.stopAliasRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_UNIT,"STOP") == PH_APPROACH_STOP_IN_RANGE_SET,
        "canonical rules false overrides the alias");
    data.stopRules = data.stopAliasRules = "";
    data.globalStopRules = "yes";
    Verify(api.configure_global(&cfg) == PH_APPROACH_STOP_IN_RANGE,
        "global approach targeting stop rule");
    data.globalStopMap = "no";
    Verify(!api.configure_global(&cfg),
        "explicit global map false overrides the rules value");
    data.globalStopMap = "bad";
    Verify(api.configure_global(&cfg) == PH_APPROACH_STOP_IN_RANGE,
        "invalid global overlay retains the rules value");
    data.globalStopMap = "<default>";
    data.globalStopAliasMap = "yes";
    Verify(!api.configure_global(&cfg),
        "global reset clears the map value and shadows rules");
    data.globalStopMap = data.globalStopAliasMap = "";
    data.globalStopRules = data.globalStopAliasRules = "";
    data.wrongSource = false;
    const auto berzerk = [](uint32_t mask) {
        return PH_BERZERK_TARGETING | (mask << PH_BERZERK_TARGETING_SHIFT);
    };
    Verify(!api.configure_global(&cfg), "BerzerkTargeting defaults to all houses");
    data.berzerkRules = "ALL";
    Verify(!api.configure_global(&cfg), "explicit BerzerkTargeting all uses the default");
    data.berzerkRules = "owner";
    Verify(api.configure_global(&cfg) == berzerk(1), "BerzerkTargeting owner is case-insensitive");
    data.berzerkMap = "";
    Verify(api.configure_global(&cfg) == berzerk(1), "missing map BerzerkTargeting retains rules");
    data.berzerkMap = "allies,enemies";
    Verify(api.configure_global(&cfg) == berzerk(6),
        "BerzerkTargeting map overrides rules and ORs comma-separated houses");
    data.berzerkMap = "bad";
    Verify(api.configure_global(&cfg) == berzerk(1),
        "unknown map BerzerkTargeting retains the rules value");
    data.berzerkMap = "all";
    Verify(!api.configure_global(&cfg), "explicit map all overrides a restricted rules value");
    data.berzerkMap = "none";
    Verify(api.configure_global(&cfg) == berzerk(0),
        "explicit BerzerkTargeting none stays active with an empty mask");
    data.berzerkMap = " team , NEUTRAL ";
    Verify(api.configure_global(&cfg) == berzerk(11),
        "BerzerkTargeting trims entries and combines team with neutral");
    data.berzerkMap = "ally,enemy";
    Verify(api.configure_global(&cfg) == berzerk(6), "BerzerkTargeting accepts ally and enemy aliases");
    data.berzerkMap = "self";
    Verify(api.configure_global(&cfg) == berzerk(1), "BerzerkTargeting accepts the self alias");
    data.berzerkMap = "others";
    Verify(api.configure_global(&cfg) == berzerk(7), "BerzerkTargeting accepts others");
    data.berzerkRules = "enemy";
    data.berzerkMap = "owner,bogus";
    Verify(api.configure_global(&cfg) == berzerk(4),
        "an unknown BerzerkTargeting list entry rejects the whole map value");
    data.berzerkMap = "owner,";
    Verify(api.configure_global(&cfg) == berzerk(4), "empty trailing BerzerkTargeting entry is invalid");
    data.berzerkMap = "owner,,enemy";
    Verify(api.configure_global(&cfg) == berzerk(4), "empty middle BerzerkTargeting entry is invalid");
    char overlong[161];
    std::memset(overlong,'o',160);
    overlong[160] = 0;
    data.berzerkRules = "neutral";
    data.berzerkMap = overlong;
    Verify(api.configure_global(&cfg) == berzerk(8),
        "overlong BerzerkTargeting retains the rules value");
    Verify(!api.configure_global(nullptr), "BerzerkTargeting requires a reader");
    data.berzerkRules = "";
    data.berzerkMap = "";
    Verify(!api.configure_global(&cfg), "land-only crate placement defaults off");
    data.crateRules = "yes";
    Verify(api.configure_global(&cfg) == PH_CRATE_ONLY_ON_LAND,
        "CrateOnlyOnLand enables random crate placement on land only");
    data.crateMap = "no";
    Verify(!api.configure_global(&cfg), "explicit map CrateOnlyOnLand false overrides rules");
    data.crateMap = "bad";
    Verify(api.configure_global(&cfg) == PH_CRATE_ONLY_ON_LAND,
        "unparseable CrateOnlyOnLand overlay retains rules");
    data.crateRules = "no";
    data.crateMap = "TRUE";
    Verify(api.configure_global(&cfg) == PH_CRATE_ONLY_ON_LAND,
        "global map true enables CrateOnlyOnLand independently");
    data.crateRules = "no";
    data.crateMap = "";
    Verify(!api.configure_global(&cfg), "CrateOnlyOnLand defaults off without configuration");
    data.healRules = "";
    data.healMap = "";
    Verify(api.configure_global(&cfg) == PH_HEAL_BASE_NO_SCATTER,
        "HealBaseNoScatter defaults enabled");
    data.healRules = "no";
    Verify(!api.configure_global(&cfg), "explicit rules false disables HealBaseNoScatter");
    data.healMap = "bad";
    Verify(!api.configure_global(&cfg), "unparseable HealBaseNoScatter overlay retains rules");
    data.healMap = "TRUE";
    Verify(api.configure_global(&cfg) == PH_HEAL_BASE_NO_SCATTER,
        "map true enables HealBaseNoScatter independently");
    data.healRules = "bad";
    data.healMap = "";
    Verify(api.configure_global(&cfg) == PH_HEAL_BASE_NO_SCATTER,
        "invalid HealBaseNoScatter rules retain the enabled default");
    data.healRules = "";
    PhobosCrateOptionsV1 options{};
    Verify(!api.configure_crates(nullptr,&options) && !api.configure_crates(&cfg,nullptr),
        "crate options require a reader and output");
    Verify(api.configure_crates(&cfg,&options) == (PH_CRATE_OPTIONS | PH_FREE_MCV) &&
        options.unitCrateVehicleCap == 50 && options.freeMcvCreditsThreshold == 1500,
        "crate options default to a 50 vehicle cap, 1500 credits and free MCV enabled");
    data.capRules = "80h";
    data.thresholdRules = "$2000";
    data.freeRules = "no";
    Verify(api.configure_crates(&cfg,&options) == PH_CRATE_OPTIONS && options.unitCrateVehicleCap == 128 &&
        options.freeMcvCreditsThreshold == 2000, "CrateRules integer forms and explicit FreeMCV false");
    data.capMap = "100";
    data.thresholdMap = "20h";
    data.freeMap = "yes";
    Verify(api.configure_crates(&cfg,&options) == (PH_CRATE_OPTIONS | PH_FREE_MCV) &&
        options.unitCrateVehicleCap == 100 && options.freeMcvCreditsThreshold == 32,
        "map crate options override rules");
    data.capMap = "bad";
    data.thresholdMap = "bad";
    data.freeMap = "bad";
    Verify(api.configure_crates(&cfg,&options) == PH_CRATE_OPTIONS &&
        options.unitCrateVehicleCap == 128 && options.freeMcvCreditsThreshold == 2000,
        "unparseable crate option overlays retain rules");
    data.capMap = "-1";
    Verify(api.configure_crates(&cfg,&options) == PH_CRATE_OPTIONS &&
        options.unitCrateVehicleCap == -1 && options.freeMcvCreditsThreshold == 2000,
        "a negative crate vehicle cap disables the cap");
    data.capMap = "-999999999999999999999";
    data.thresholdMap = "999999999999999999999";
    Verify(api.configure_crates(&cfg,&options) == PH_CRATE_OPTIONS &&
        options.unitCrateVehicleCap == 128 && options.freeMcvCreditsThreshold == 2000,
        "out-of-range crate options retain rules instead of wrapping or disabling the cap");
    data.thresholdMap = "bad";
    data.capMap = "100junkh";
    Verify(api.configure_crates(&cfg,&options) == PH_CRATE_OPTIONS &&
        options.unitCrateVehicleCap == 128,
        "malformed hexadecimal value retains the lower layer");
    data.capMap = "100junk";
    Verify(api.configure_crates(&cfg,&options) == PH_CRATE_OPTIONS &&
        options.unitCrateVehicleCap == 100,
        "decimal value follows the original leading-number parsing");
    data.capMap = "$100junk";
    Verify(api.configure_crates(&cfg,&options) == PH_CRATE_OPTIONS &&
        options.unitCrateVehicleCap == 100,
        "currency value follows the original leading-number parsing");
    data.capMap = "";
    data.freeRules = "bad";
    data.freeMap = "";
    Verify(api.configure_crates(&cfg,&options) == (PH_CRATE_OPTIONS | PH_FREE_MCV),
        "invalid FreeMCV retains the enabled default");
    data.capRules = "";
    data.thresholdRules = "";
    Verify(api.configure_crates(&cfg,&options) == (PH_CRATE_OPTIONS | PH_FREE_MCV) &&
        options.unitCrateVehicleCap == 50 && options.freeMcvCreditsThreshold == 1500,
        "crate option defaults survive reset fields");
    Verify(api.configure_warhead && api.configure_warhead(&cfg,"WH") == 0,
        "CanKill defaults to true");
    data.canRules = "false";
    Verify(api.configure_warhead(&cfg,"WH") == PH_NO_KILL,
        "CanKill false suppresses lethal damage");
    data.canMap = "yes";
    Verify(api.configure_warhead(&cfg,"WH") == 0, "map CanKill overrides rules");
    data.canMap = "False";
    data.canRules = "yes";
    Verify(api.configure_warhead(&cfg,"WH") == PH_NO_KILL,
        "explicit map CanKill false overrides rules");
    data.canMap = "bad";
    data.canRules = "false";
    Verify(api.configure_warhead(&cfg,"WH") == PH_NO_KILL,
        "unparseable CanKill overlay retains rules");
    data.canMap = "";
    data.canRules = "TRUE";
    Verify(api.configure_warhead(&cfg,"WH") == 0, "CanKill accepts the first ASCII character");
    Verify(api.configure_warhead(nullptr,"WH") == 0 && api.configure_warhead(&cfg,nullptr) == 0 &&
        api.configure_warhead(&cfg,"") == 0, "CanKill requires a reader and section");
    Verify(api.configure_weapon(&cfg,"WEAPON") == 0, "Burst.NoDelay defaults to false");
    data.delayRules = "yes";
    Verify(api.configure_weapon(&cfg,"WEAPON") == PH_BURST_NO_DELAY,
        "Burst.NoDelay suppresses inter-shot delays");
    data.delayMap = "no";
    Verify(api.configure_weapon(&cfg,"WEAPON") == 0, "map Burst.NoDelay overrides rules");
    data.delayMap = "bad";
    Verify(api.configure_weapon(&cfg,"WEAPON") == PH_BURST_NO_DELAY,
        "unparseable Burst.NoDelay overlay retains rules");
    data.delayRules = "no";
    data.delayMap = "TRUE";
    Verify(api.configure_weapon(&cfg,"WEAPON") == PH_BURST_NO_DELAY,
        "map Burst.NoDelay enables the weapon independently");
    Verify(api.configure_weapon(nullptr,"WEAPON") == 0 && api.configure_weapon(&cfg,nullptr) == 0 &&
        api.configure_weapon(&cfg,"") == 0, "Burst.NoDelay requires a reader and section");
    data.healRules = "no";
    constexpr uint32_t timerPauses = PH_NO_REARM_UNDER_EMP | PH_NO_REARM_TEMPORAL |
        PH_NO_RELOAD_UNDER_EMP | PH_NO_RELOAD_TEMPORAL;
    Verify(api.configure_timers(&cfg,-1,nullptr) == 0, "timer pauses default to off");
    data.timerGeneralRules[0] = "yes";
    Verify(api.configure_timers(&cfg,-1,nullptr) == PH_NO_REARM_UNDER_EMP,
        "NoRearm.UnderEMP enables the global pause");
    data.timerGeneralMap[0] = "no";
    Verify(api.configure_timers(&cfg,-1,nullptr) == 0, "map NoRearm.UnderEMP overrides rules");
    data.timerGeneralMap[0] = "bad";
    Verify(api.configure_timers(&cfg,-1,nullptr) == PH_NO_REARM_UNDER_EMP,
        "unparseable global timer overlay retains rules");
    data.timerGeneralRules[0] = "no";
    data.timerGeneralMap[0] = "TRUE";
    Verify(api.configure_timers(&cfg,-1,nullptr) == PH_NO_REARM_UNDER_EMP,
        "map NoRearm.UnderEMP enables the pause independently");
    data.timerGeneralRules[0] = "";
    data.timerGeneralMap[0] = "";
    for (int i = 0; i < 4; ++i) data.timerGeneralRules[i] = "yes";
    Verify(api.configure_timers(&cfg,-1,nullptr) == timerPauses,
        "all four global timer pauses combine");
    Verify(api.configure_timers(nullptr,-1,nullptr) == 0, "timer policy requires a reader");
    Verify(api.configure_timers(&cfg,YR_TECHNO_UNIT,"TIMERS") == 0, "type timer overrides default to General");
    constexpr uint32_t rearmEmp = PH_NO_REARM_UNDER_EMP_SET | PH_NO_REARM_UNDER_EMP;
    data.timerRules[0] = "yes";
    Verify(api.configure_timers(&cfg,YR_TECHNO_UNIT,"TIMERS") == rearmEmp,
        "a type enables the rearm pause explicitly");
    data.timerMap[0] = "no";
    Verify(api.configure_timers(&cfg,YR_TECHNO_UNIT,"TIMERS") == PH_NO_REARM_UNDER_EMP_SET,
        "an explicit type false overrides General");
    data.timerMap[0] = "bad";
    Verify(api.configure_timers(&cfg,YR_TECHNO_UNIT,"TIMERS") == rearmEmp,
        "unparseable type timer overlay retains rules");
    data.timerMap[0] = "<default>";
    Verify(api.configure_timers(&cfg,YR_TECHNO_UNIT,"TIMERS") == 0,
        "type reset clears the override and lets General apply");
    data.timerMap[0] = "";
    data.timerRules[0] = "no";
    data.timerMap[0] = "TRUE";
    Verify(api.configure_timers(&cfg,YR_TECHNO_UNIT,"TIMERS") == rearmEmp,
        "map timer true enables the override independently");
    for (int i = 0; i < 4; ++i) {
        data.timerRules[i] = "yes";
        data.timerMap[i] = "";
    }
    Verify(api.configure_timers(&cfg,YR_TECHNO_UNIT,"TIMERS") ==
        (timerPauses | PH_NO_REARM_UNDER_EMP_SET | PH_NO_REARM_TEMPORAL_SET |
        PH_NO_RELOAD_UNDER_EMP_SET | PH_NO_RELOAD_TEMPORAL_SET),
        "all four type timer overrides combine");
    Verify(api.configure_timers(&cfg,4,"TIMERS") == 0 && api.configure_timers(&cfg,0,nullptr) == 0 &&
        api.configure_timers(&cfg,0,"") == 0, "timer policy validates category and section");
    const auto bitsOf = [](float value) {
        uint32_t bits = 0;
        std::memcpy(&bits,&value,sizeof(bits));
        return bits;
    };
    PhobosCrateRerollV1 chance{};
    Verify(api.configure_crate_reroll(&cfg,"UNIT",&chance) == 0 && !chance.chanceBits,
        "CrateGoodie.RerollChance defaults to off");
    data.chanceRules = "0.25";
    Verify(api.configure_crate_reroll(&cfg,"UNIT",&chance) == PH_CRATE_REROLL &&
        chance.chanceBits == bitsOf(0.25f), "CrateGoodie.RerollChance reads a rules value");
    data.chanceMap = "0";
    Verify(api.configure_crate_reroll(&cfg,"UNIT",&chance) == 0 && !chance.chanceBits,
        "a zero CrateGoodie.RerollChance override disables rerolling");
    data.chanceMap = "bad";
    Verify(api.configure_crate_reroll(&cfg,"UNIT",&chance) == PH_CRATE_REROLL &&
        chance.chanceBits == bitsOf(0.25f), "unparseable CrateGoodie.RerollChance retains rules");
    data.chanceRules = "0.5";
    data.chanceMap = "25%";
    Verify(api.configure_crate_reroll(&cfg,"UNIT",&chance) == PH_CRATE_REROLL &&
        chance.chanceBits == bitsOf(0.25f), "percent CrateGoodie.RerollChance multiplies by binary32 0.01f");
    data.chanceMap = "2";
    Verify(api.configure_crate_reroll(&cfg,"UNIT",&chance) == PH_CRATE_REROLL &&
        chance.chanceBits == bitsOf(1.0f), "CrateGoodie.RerollChance clamps values above one");
    const char* disabled[] = {"0","-0.5","nan"};
    for (const char* value : disabled) {
        data.chanceRules = value;
        data.chanceMap = "";
        Verify(api.configure_crate_reroll(&cfg,"UNIT",&chance) == 0 && !chance.chanceBits,
            "non-positive or NaN CrateGoodie.RerollChance disables rerolling");
    }
    Verify(api.configure_crate_reroll(nullptr,"UNIT",&chance) == 0 &&
        api.configure_crate_reroll(&cfg,nullptr,&chance) == 0 &&
        api.configure_crate_reroll(&cfg,"",&chance) == 0 &&
        api.configure_crate_reroll(&cfg,"UNIT",nullptr) == 0,
        "CrateGoodie.RerollChance validates its inputs");
    PhobosWallDamageV1 wall{};
    Verify(api.configure_wall_damage(&cfg,&wall) == PH_ADJACENT_WALL_DAMAGE &&
        wall.adjacentWallDamage == 200, "AdjacentWallDamage defaults to 200");
    data.wallRules = "300";
    Verify(api.configure_wall_damage(&cfg,&wall) == PH_ADJACENT_WALL_DAMAGE &&
        wall.adjacentWallDamage == 300, "AdjacentWallDamage reads a rules value");
    data.wallMap = "0";
    Verify(api.configure_wall_damage(&cfg,&wall) == PH_ADJACENT_WALL_DAMAGE &&
        wall.adjacentWallDamage == 0, "map AdjacentWallDamage overrides rules");
    data.wallMap = "bad";
    Verify(api.configure_wall_damage(&cfg,&wall) == PH_ADJACENT_WALL_DAMAGE &&
        wall.adjacentWallDamage == 300, "unparseable AdjacentWallDamage retains rules");
    data.wallMap = "";
    data.wallRules = "-1";
    Verify(api.configure_wall_damage(&cfg,&wall) == PH_ADJACENT_WALL_DAMAGE &&
        wall.adjacentWallDamage == -1, "AdjacentWallDamage accepts negative values");
    data.wallRules = "1F4h";
    Verify(api.configure_wall_damage(&cfg,&wall) == PH_ADJACENT_WALL_DAMAGE &&
        wall.adjacentWallDamage == 500, "AdjacentWallDamage accepts hexadecimal values");
    data.wallRules = "$200";
    Verify(api.configure_wall_damage(&cfg,&wall) == PH_ADJACENT_WALL_DAMAGE &&
        wall.adjacentWallDamage == 200, "AdjacentWallDamage accepts dollar-prefixed decimal values");
    data.wallRules = "99999999999";
    Verify(api.configure_wall_damage(&cfg,&wall) == PH_ADJACENT_WALL_DAMAGE &&
        wall.adjacentWallDamage == 200, "out-of-range AdjacentWallDamage retains the default");
    Verify(api.configure_wall_damage(nullptr,&wall) == 0 &&
        api.configure_wall_damage(&cfg,nullptr) == 0,
        "AdjacentWallDamage validates its inputs");
    const auto findSound = [](const char* name) -> int32_t {
        if (!strcmp(name,"RepairA")) return 17;
        if (!strcmp(name,"RepairB")) return 23;
        return -1;
    };
    PhobosEngineerRepairV1 repair{};
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_INFANTRY,"ENGINF",findSound,&repair) == 0 &&
        repair.amount == 0 && repair.repairedSound == -2 && repair.flags == 0,
        "EngineerRepairAmount and building sound default to the original behavior");
    data.engineerInfRules = "-25";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_INFANTRY,"ENGINF",findSound,&repair) ==
        PH_ENGINEER_REPAIR && repair.amount == -25 && repair.repairedSound == -2 && repair.flags == 0,
        "negative EngineerRepairAmount limits repair to a percentage of maximum health");
    data.engineerInfMap = "bad";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_INFANTRY,"ENGINF",findSound,&repair) ==
        PH_ENGINEER_REPAIR && repair.amount == -25, "invalid EngineerRepairAmount map overlay retains rules");
    data.engineerInfMap = "120";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_INFANTRY,"ENGINF",findSound,&repair) ==
        PH_ENGINEER_REPAIR && repair.amount == 120, "map EngineerRepairAmount overrides rules");
    data.engineerInfMap = "0";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_INFANTRY,"ENGINF",findSound,&repair) == 0 &&
        repair.amount == 0, "zero EngineerRepairAmount disables a lower-layer limit");
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_INFANTRY,"ENGINF",findSound,&repair) == 0 &&
        repair.amount == 0, "zero EngineerRepairAmount uses full repair");
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_UNIT,"ENGINF",findSound,&repair) == 0 &&
        api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) == 0 &&
        api.configure_engineer_repair(nullptr,YR_TECHNO_INFANTRY,"ENGINF",findSound,&repair) == 0 &&
        api.configure_engineer_repair(&cfg,YR_TECHNO_INFANTRY,nullptr,findSound,&repair) == 0 &&
        api.configure_engineer_repair(&cfg,YR_TECHNO_INFANTRY,"",findSound,&repair) == 0 &&
        api.configure_engineer_repair(&cfg,YR_TECHNO_INFANTRY,"ENGINF",findSound,nullptr) == 0 &&
        !data.wrongSource, "EngineerRepairAmount validates its inputs and category");
    data.engineerBldRules = "100";
    data.engineerBldMap = "";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) ==
        PH_ENGINEER_REPAIR && repair.amount == 100 && repair.repairedSound == -2,
        "building EngineerRepairAmount is independent of the infantry value");
    data.soundRules = "RepairA";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) ==
        (PH_ENGINEER_REPAIR | PH_REPAIRED_SOUND_SET) && repair.amount == 100 &&
        repair.repairedSound == 17 && repair.flags == PH_REPAIRED_SOUND_SET,
        "building BuildingRepairedSound selects an override sound");
    data.soundMap = "Bogus";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) ==
        (PH_ENGINEER_REPAIR | PH_REPAIRED_SOUND_SET) && repair.repairedSound == 17,
        "unknown map BuildingRepairedSound retains the rules sound");
    data.soundMap = "";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) ==
        (PH_ENGINEER_REPAIR | PH_REPAIRED_SOUND_SET) && repair.repairedSound == 17,
        "empty map BuildingRepairedSound retains the rules sound");
    data.soundMap = "RepairB";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) ==
        (PH_ENGINEER_REPAIR | PH_REPAIRED_SOUND_SET) && repair.repairedSound == 23,
        "map BuildingRepairedSound overrides the rules sound");
    data.soundMap = "none";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) ==
        (PH_ENGINEER_REPAIR | PH_REPAIRED_SOUND_SET) && repair.repairedSound == -1,
        "explicit none silences a building repair sound");
    data.soundMap = "<NONE>";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) ==
        (PH_ENGINEER_REPAIR | PH_REPAIRED_SOUND_SET) && repair.repairedSound == -1,
        "explicit <none> silences a building repair sound case-insensitively");
    data.soundMap = "  RepairB\t";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) ==
        (PH_ENGINEER_REPAIR | PH_REPAIRED_SOUND_SET) && repair.repairedSound == 23,
        "BuildingRepairedSound ignores surrounding whitespace");
    data.soundMap = "RepairB";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",nullptr,&repair) ==
        PH_ENGINEER_REPAIR && repair.amount == 100 && repair.repairedSound == -2 && repair.flags == 0,
        "a host without a sound resolver keeps EngineerRepairAmount only");
    data.engineerBldRules = "0";
    data.soundRules = "none";
    data.soundMap = "";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) ==
        PH_REPAIRED_SOUND_SET && repair.amount == 0 && repair.repairedSound == -1,
        "BuildingRepairedSound can be configured without an EngineerRepairAmount");
    data.engineerBldMap = "-99999999999";
    Verify(api.configure_engineer_repair(&cfg,YR_TECHNO_BUILDING,"ENGBLD",findSound,&repair) ==
        PH_REPAIRED_SOUND_SET && repair.amount == 0,
        "out-of-range EngineerRepairAmount retains the lower layer");
    data.delayRules = "no";
    data.delayMap = "";
    data.canRules = "yes";
    data.canMap = "";
    Verify(api.configure_warhead(&cfg,"WH") == 0, "AllowDamageOnSelf defaults to false");
    data.selfRules = "yes";
    Verify(api.configure_warhead(&cfg,"WH") == PH_ALLOW_DAMAGE_ON_SELF,
        "AllowDamageOnSelf accepts a rules value");
    data.selfMap = "false";
    Verify(api.configure_warhead(&cfg,"WH") == 0, "map AllowDamageOnSelf overrides rules");
    data.selfMap = "bad";
    Verify(api.configure_warhead(&cfg,"WH") == PH_ALLOW_DAMAGE_ON_SELF,
        "unparseable AllowDamageOnSelf overlay retains rules");
    data.selfMap = "<default>";
    Verify(api.configure_warhead(&cfg,"WH") == 0,
        "default AllowDamageOnSelf overlay falls back to the General setting");
    data.selfRules = "no";
    data.selfMap = "1";
    Verify(api.configure_warhead(&cfg,"WH") == PH_ALLOW_DAMAGE_ON_SELF,
        "map AllowDamageOnSelf enables a disabled rules value");
    data.selfRules = "";
    data.selfMap = "";
    Verify(api.configure_weapon(&cfg,"WEAPON") == 0, "KickOutPassengers defaults to true");
    data.kickRules = "no";
    Verify(api.configure_weapon(&cfg,"WEAPON") == PH_NO_KICK_OUT_PASSENGERS,
        "KickOutPassengers false suppresses passenger ejection");
    data.kickMap = "yes";
    Verify(api.configure_weapon(&cfg,"WEAPON") == 0, "map KickOutPassengers overrides rules");
    data.kickMap = "<default>";
    Verify(api.configure_weapon(&cfg,"WEAPON") == 0,
        "default KickOutPassengers overlay falls back to the inherited General default");
    data.kickMap = "bad";
    Verify(api.configure_weapon(&cfg,"WEAPON") == PH_NO_KICK_OUT_PASSENGERS,
        "unparseable KickOutPassengers overlay retains rules");
    data.kickRules = "";
    data.kickMap = "";
    data.kickGlobalRules = "no";
    Verify(api.configure_weapon(&cfg,"WEAPON") == PH_NO_KICK_OUT_PASSENGERS,
        "KickOutPassengers inherits the General setting");
    data.kickRules = "yes";
    data.kickGlobalMap = "no";
    Verify(api.configure_weapon(&cfg,"WEAPON") == 0,
        "an explicit type setting overrides the General setting");
    data.kickMap = "false";
    data.kickRules = "";
    Verify(api.configure_weapon(&cfg,"WEAPON") == PH_NO_KICK_OUT_PASSENGERS,
        "an explicit map setting overrides the General setting");
    data.kickMap = "<default>";
    Verify(api.configure_weapon(&cfg,"WEAPON") == PH_NO_KICK_OUT_PASSENGERS,
        "default KickOutPassengers overlay falls back to the General setting");
    data.kickMap = "";
    data.kickGlobalRules = "";
    data.kickGlobalMap = "";
    data.ignoreRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_INFANTRY,"BASE") == PH_IGNORE_FOR_BASE_CENTER &&
        api.configure_type(&cfg,YR_TECHNO_UNIT,"BASE") == PH_IGNORE_FOR_BASE_CENTER &&
        api.configure_type(&cfg,YR_TECHNO_BUILDING,"BASE") == PH_IGNORE_FOR_BASE_CENTER,
        "IgnoreForBaseCenter applies to every techno category");
    data.ignoreMap = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_INFANTRY,"BASE") == 0,
        "map IgnoreForBaseCenter overrides rules");
    data.ignoreRules = "no";
    data.ignoreMap = "true";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"BASE") == PH_IGNORE_FOR_BASE_CENTER,
        "map IgnoreForBaseCenter enables a disabled rules value");
    data.ignoreRules = "";
    data.ignoreMap = "";
    Verify(!(api.configure_global(&cfg) & PH_DISABLE_OVEROPTIMIZATION),
        "DisableOveroptimizationInTargeting defaults to false");
    data.disableOptimizationRules = "yes";
    Verify(api.configure_global(&cfg) & PH_DISABLE_OVEROPTIMIZATION,
        "DisableOveroptimizationInTargeting accepts a rules value");
    data.disableOptimizationMap = "false";
    Verify(!(api.configure_global(&cfg) & PH_DISABLE_OVEROPTIMIZATION),
        "map DisableOveroptimizationInTargeting overrides rules");
    data.disableOptimizationMap = "bad";
    Verify(api.configure_global(&cfg) & PH_DISABLE_OVEROPTIMIZATION,
        "unparseable DisableOveroptimizationInTargeting retains rules");
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == 0,
        "AutoTargetOwnPosition and RateDown.Reset default to off");
    data.autoTargetRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == PH_AUTO_TARGET_OWN_POSITION,
        "AutoTargetOwnPosition enables targeting from the base cell");
    data.autoTargetMap = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == 0,
        "map AutoTargetOwnPosition overrides rules");
    data.autoTargetMap = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == PH_AUTO_TARGET_OWN_POSITION,
        "unparseable AutoTargetOwnPosition overlay retains rules");
    data.autoTargetRules = "no";
    data.autoTargetMap = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == PH_AUTO_TARGET_OWN_POSITION,
        "map AutoTargetOwnPosition overrides a false rules value");
    data.autoTargetSelfRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") ==
        (PH_AUTO_TARGET_OWN_POSITION | PH_AUTO_TARGET_OWN_POSITION_SELF),
        "AutoTargetOwnPosition.Self selects the object itself");
    data.autoTargetSelfMap = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == PH_AUTO_TARGET_OWN_POSITION,
        "map AutoTargetOwnPosition.Self overrides rules");
    data.autoTargetSelfMap = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") ==
        (PH_AUTO_TARGET_OWN_POSITION | PH_AUTO_TARGET_OWN_POSITION_SELF),
        "unparseable AutoTargetOwnPosition.Self overlay retains rules");
    data.autoTargetMap = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == 0,
        "AutoTargetOwnPosition.Self does not enable targeting by itself");
    data.autoTargetRules = "";
    data.autoTargetMap = "";
    data.autoTargetSelfRules = "";
    data.autoTargetSelfMap = "";
    data.autoFireAliasRules = "yes";
    data.autoFireSelfAliasRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") ==
        (PH_AUTO_TARGET_OWN_POSITION | PH_AUTO_TARGET_OWN_POSITION_SELF),
        "AutoFire aliases remain supported");
    data.autoTargetRules = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == 0,
        "AutoTargetOwnPosition overrides AutoFire");
    data.autoFireAliasRules = "no";
    data.autoTargetRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") ==
        (PH_AUTO_TARGET_OWN_POSITION | PH_AUTO_TARGET_OWN_POSITION_SELF),
        "a false AutoFire alias does not clear AutoTargetOwnPosition");
    data.autoTargetSelfRules = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == PH_AUTO_TARGET_OWN_POSITION,
        "AutoTargetOwnPosition.Self overrides AutoFire.TargetSelf");
    data.autoFireSelfAliasRules = "yes";
    data.autoTargetSelfMap = "yes";
    data.autoTargetMap = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") ==
        (PH_AUTO_TARGET_OWN_POSITION | PH_AUTO_TARGET_OWN_POSITION_SELF),
        "map AutoTargetOwnPosition.Self overrides the legacy alias");
    data.autoFireAliasRules = "";
    data.autoFireAliasMap = "";
    data.autoFireSelfAliasRules = "";
    data.autoFireSelfAliasMap = "";
    data.autoTargetRules = "";
    data.autoTargetMap = "";
    data.autoTargetSelfRules = "";
    data.autoTargetSelfMap = "";
    data.rateDownResetRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == PH_RATE_DOWN_RESET &&
        api.configure_type(&cfg,YR_TECHNO_UNIT,"AIR") == PH_RATE_DOWN_RESET &&
        api.configure_type(&cfg,YR_TECHNO_BUILDING,"AIR") == PH_RATE_DOWN_RESET,
        "RateDown.Reset applies to every techno category");
    data.rateDownResetMap = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == 0,
        "map RateDown.Reset overrides rules");
    data.rateDownResetMap = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == PH_RATE_DOWN_RESET,
        "unparseable RateDown.Reset overlay retains rules");
    data.rateDownResetRules = "no";
    data.rateDownResetMap = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == PH_RATE_DOWN_RESET,
        "map RateDown.Reset overrides a false rules value");
    data.rateDownResetRules = "";
    data.rateDownResetMap = "";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"PLANT") == 0 &&
        api.configure_type(&cfg,YR_TECHNO_BUILDING,"REFINERY") == 0,
        "powered-only facility bonuses default to off");
    data.factoryPowerRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"PLANT") == PH_FACTORY_PLANT_POWERED &&
        api.configure_type(&cfg,YR_TECHNO_UNIT,"PLANT") == 0 &&
        api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"PLANT") == 0,
        "FactoryPlant.Powered applies only to building types");
    data.factoryPowerMap = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"PLANT") == 0,
        "map FactoryPlant.Powered overrides rules");
    data.factoryPowerMap = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"PLANT") == PH_FACTORY_PLANT_POWERED,
        "unparseable FactoryPlant.Powered overlay retains rules");
    data.purifierPowerRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"REFINERY") == PH_ORE_PURIFIER_POWERED &&
        api.configure_type(&cfg,YR_TECHNO_UNIT,"REFINERY") == 0 &&
        api.configure_type(&cfg,YR_TECHNO_BUILDING,"PLANT") == PH_FACTORY_PLANT_POWERED,
        "OrePurifier.Powered applies independently to building types");
    data.purifierPowerMap = "false";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"REFINERY") == 0,
        "map OrePurifier.Powered overrides rules");
    data.purifierPowerMap = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"REFINERY") == PH_ORE_PURIFIER_POWERED,
        "unparseable OrePurifier.Powered overlay retains rules");
    data.factoryPowerRules = "";
    data.factoryPowerMap = "";
    data.purifierPowerRules = "";
    data.purifierPowerMap = "";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"CLONE") == 0 &&
        api.configure_type(&cfg,YR_TECHNO_UNIT,"CLONE") == 0,
        "Cloning.Powered defaults to requiring power on building types");
    data.cloningPowerRules = "no";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"CLONE") == PH_CLONING_POWERED_OFF &&
        api.configure_type(&cfg,YR_TECHNO_UNIT,"CLONE") == 0,
        "Cloning.Powered=false applies only to building types");
    data.cloningPowerRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"CLONE") == 0,
        "Cloning.Powered=true retains the power requirement");
    data.cloningPowerRules = "no";
    data.cloningPowerMap = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"CLONE") == 0,
        "map Cloning.Powered overrides rules");
    data.cloningPowerMap = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"CLONE") == PH_CLONING_POWERED_OFF,
        "unparseable Cloning.Powered overlay retains rules");
    data.cloningPowerRules = "";
    data.cloningPowerMap = "";
    PhobosPowerPlantDamageV1 powerPlant{};
    Verify(api.configure_power_plant_damage(&cfg,"POWER",&powerPlant) == 0 &&
        powerPlant.factorBits == bitsOf(1.0f),
        "PowerPlant.DamageFactor defaults to full power output");
    data.powerPlantRules = "0.25";
    Verify(api.configure_power_plant_damage(&cfg,"POWER",&powerPlant) == PH_POWER_PLANT_DAMAGE_FACTOR &&
        powerPlant.factorBits == bitsOf(0.25f),
        "PowerPlant.DamageFactor reads a rules value");
    data.powerPlantMap = "0";
    Verify(api.configure_power_plant_damage(&cfg,"POWER",&powerPlant) == PH_POWER_PLANT_DAMAGE_FACTOR &&
        powerPlant.factorBits == 0,
        "a zero PowerPlant.DamageFactor override is stored as positive zero");
    data.powerPlantMap = "1";
    Verify(api.configure_power_plant_damage(&cfg,"POWER",&powerPlant) == 0 &&
        powerPlant.factorBits == bitsOf(1.0f),
        "a map value of one overrides and disables rules PowerPlant.DamageFactor");
    data.powerPlantMap = "bad";
    Verify(api.configure_power_plant_damage(&cfg,"POWER",&powerPlant) == PH_POWER_PLANT_DAMAGE_FACTOR &&
        powerPlant.factorBits == bitsOf(0.25f),
        "unparseable PowerPlant.DamageFactor overlay retains rules");
    data.powerPlantMap = "25%";
    Verify(api.configure_power_plant_damage(&cfg,"POWER",&powerPlant) == PH_POWER_PLANT_DAMAGE_FACTOR &&
        powerPlant.factorBits == bitsOf(0.25f),
        "percent PowerPlant.DamageFactor multiplies by binary32 0.01f");
    data.powerPlantMap = "-0";
    Verify(api.configure_power_plant_damage(&cfg,"POWER",&powerPlant) == PH_POWER_PLANT_DAMAGE_FACTOR &&
        powerPlant.factorBits == 0,
        "negative zero PowerPlant.DamageFactor is normalized");
    data.powerPlantMap = "-1.5";
    Verify(api.configure_power_plant_damage(&cfg,"POWER",&powerPlant) == PH_POWER_PLANT_DAMAGE_FACTOR &&
        powerPlant.factorBits == bitsOf(-1.5f),
        "PowerPlant.DamageFactor accepts negative values");
    const char* invalidPowerPlant[] = {"nan","inf","-inf","1e999","maybe",""};
    for (const char* value : invalidPowerPlant) {
        data.powerPlantRules = "0.5";
        data.powerPlantMap = value;
        Verify(api.configure_power_plant_damage(&cfg,"POWER",&powerPlant) ==
            PH_POWER_PLANT_DAMAGE_FACTOR && powerPlant.factorBits == bitsOf(0.5f),
            "invalid or non-finite PowerPlant.DamageFactor retains rules");
    }
    data.powerPlantRules = "100%";
    data.powerPlantMap = "";
    Verify(api.configure_power_plant_damage(&cfg,"POWER",&powerPlant) == 0 &&
        powerPlant.factorBits == bitsOf(1.0f),
        "an explicit full PowerPlant.DamageFactor is normalized to default");
    Verify(api.configure_power_plant_damage(nullptr,"POWER",&powerPlant) == 0 &&
        api.configure_power_plant_damage(&cfg,nullptr,&powerPlant) == 0 &&
        api.configure_power_plant_damage(&cfg,"",&powerPlant) == 0 &&
        api.configure_power_plant_damage(&cfg,"POWER",nullptr) == 0,
        "PowerPlant.DamageFactor validates its inputs");
    data.powerPlantRules = "";
    data.powerPlantMap = "";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == 0,
        "IsALoaner leaves the original aircraft rule unchanged by default");
    data.aircraftLoanerRules = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") ==
        (PH_AIRCRAFT_IS_A_LOANER_SET | PH_AIRCRAFT_IS_A_LOANER),
        "IsALoaner accepts an explicit true value");
    data.aircraftLoanerMap = "false";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") == PH_AIRCRAFT_IS_A_LOANER_SET,
        "map IsALoaner overrides rules");
    data.aircraftLoanerMap = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") ==
        (PH_AIRCRAFT_IS_A_LOANER_SET | PH_AIRCRAFT_IS_A_LOANER),
        "unparseable IsALoaner retains rules");
    data.aircraftLoanerRules = "no";
    data.aircraftLoanerMap = "yes";
    Verify(api.configure_type(&cfg,YR_TECHNO_AIRCRAFT,"AIR") ==
        (PH_AIRCRAFT_IS_A_LOANER_SET | PH_AIRCRAFT_IS_A_LOANER),
        "map IsALoaner overrides a false rules value");
    Verify(api.configure_type(&cfg,YR_TECHNO_UNIT,"AIR") == 0 &&
        api.configure_type(&cfg,YR_TECHNO_BUILDING,"AIR") == 0,
        "IsALoaner only applies to aircraft types");
    Verify(!data.wrongSource, "global parsing uses only simulation configuration layers");
}
