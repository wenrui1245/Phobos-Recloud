// SPDX-License-Identifier: GPL-3.0-or-later
{
    // The manifest excludes UI_OPTION. A declined local subscription may
    // hide the button, never invalidate a remote command or a saved stop.
    noRepairHud=true;
    const auto identity=module.config;
    sync.submit=postRepair;
    sync.submit_selection=postReload;
    registrations=0;
    Verify(!hooks->connect(state,&registry) && !ui && repairInput && air[46] &&
        module.config==identity && module.event_mask==6,"no local HUD only");
    // Record the ordered arguments including misses. The host mixes these
    // into its handshake before a single remote command can be received.
    struct ReadStamp {
        uint32_t layer;
        std::string section,key;
        bool operator==(const ReadStamp&) const = default;
    };
    static std::vector<ReadStamp> reads;
    static int blinkReads{},radarReads{};
    static bool explicitArt{},testingNotices{};
    reads.clear();blinkReads=radarReads=0;
    YR_SidebarConfigV2 repairConfig{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* dest,uint32_t n)->int32_t {
        reads.push_back({layer,section,key});
        if (explicitArt) {
            if (layer==YR_INI_ART && (!strcmp(key,"LaserTrail.Types") || !strcmp(key,"LaserTrail0.Type")))
                return std::snprintf(dest,n,"ReadOrderLaser");
            if (layer==YR_INI_RULES) {
                if (testingNotices) {
                    if (!strcmp(key,"CombatAlert") || !strcmp(key,"CombatAlert.Suppress") ||
                        !strcmp(key,"AllowBeaconHotKeyInSinglePlayer") || !strcmp(key,"AutoRemoveEarliestBeacon") ||
                        !strcmp(key,"Harvester.Counted") || !strcmp(key,"MultiWeapon")) return std::snprintf(dest,n,"yes");
                    if (!strcmp(key,"WeaponCount")) return std::snprintf(dest,n,"2");
                    if (!strcmp(key,"CombatAlert.EVA") || !strcmp(key,"Overload.DeathSound")) return std::snprintf(dest,n,"Cue");
                }
                if (!strcmp(key,"RevealHouses")) return std::snprintf(dest,n,"Owner,Allies");
                if (!strcmp(key,"VoiceCreated") || !strcmp(key,"Grinding.Sound")) return std::snprintf(dest,n,"Create");
                if (!strcmp(key,"OreGathering.Anims")) return std::snprintf(dest,n,"LAND");
                if (!strcmp(key,"VoxelLightSource")) return std::snprintf(dest,n,"1,2,3");
                if (!strcmp(key,"DiskLaser.Radius")) return std::snprintf(dest,n,"521");
                if (!strcmp(key,"Bolt.Arcs")) return std::snprintf(dest,n,"4");
                if (!strcmp(key,"Tint.Color")) return std::snprintf(dest,n,"255,0,17");
                if (!strcmp(key,"Tint.VisibleToHouses")) return std::snprintf(dest,n,"Owner");
                if (!strcmp(key,"MissingCameo")) return std::snprintf(dest,n,"empty.pcx");
                if (!strcmp(key,"IngameScore.WinTheme")) return std::snprintf(dest,n,"Win");
            }
            if (layer==YR_INI_RULES && !strcmp(key,"ExtendedHealthBarDrawing"))
                return std::snprintf(dest,n,"yes");
        }
        if (!strcmp(key,"TimerBlinkColorScheme")) ++blinkReads;
        if (!strcmp(key,"RadarInvisibleToHouse")) ++radarReads;
        return layer==YR_INI_RULES && !strcmp(section,"General") && !strcmp(key,"ExtendedPlayerRepair")
            ? std::snprintf(dest,n,"yes") : 0;
    },nullptr};
    module.clear(module.user);
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&repairConfig,YR_TECHNO_BUILDING,3,"A");
    const auto withoutUI=reads;
    Verify(blinkReads && radarReads,"W104 no UI still reads timer and radar keys");
    const auto before=repairSubmits;
    YR_SyncInputV1 localKey{sizeof(localKey),YR_B_INPUT_REPAIR,0,12,31,42};
    repairInput(module.user,&localKey);
    Verify(before==repairSubmits,"unavailable local switch cannot submit");
    Verify(module.validate(module.user,pausedRepair.data(),module.state_size) &&
        module.restore(module.user,pausedRepair.data(),module.state_size,
            [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;}) && word(module.user),
        "local display registration cannot change save acceptance");
    YR_BEventV1 event{sizeof(event),YR_B_ECONOMY};
    event.owner={31,42,19};event.actor={19,300,471,YR_TECHNO_BUILDING};
    event.type_index=3;event.kind=YR_B_ECON_AUTO_REPAIR;event.current=event.original=-1;
    YR_BReplyV1 reply{sizeof(reply)};
    Verify(air[46](module.user,&event,&reply)==YR_B_SET && !reply.value,"active stop without HUD");
    YR_SyncNoticeV1 resume{{sizeof(resume),2,14,0,nullptr},31,42,2,12,{}};
    module.dispatch(module.user,17,&resume.base);
    Verify(air[46](module.user,&event,&reply)==YR_B_SET && reply.value==1 && !word(module.user),
        "remote resume without HUD");
    ++resume.sequence;
    module.dispatch(module.user,17,&resume.base);
    const auto stopped=word(module.user);
    std::vector<uint8_t> fromRemote(module.state_size);
    Verify(stopped && module.save(module.user,fromRemote.data(),module.state_size) && fromRemote==pausedRepair,
        "U043 remote stop without UI reproduces UI snapshot");
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&repairConfig,YR_TECHNO_BUILDING,3,"A");
    Verify(word(module.user)==stopped && air[46](module.user,&event,&reply)==YR_B_SET && !reply.value,
        "U043 remote stop survives type rebind without UI");
    hooks->disconnect(state);
    Verify(!air[46] && !ui,"U043 detached without local UI");
    noRepairHud=false;
    registrations=0;
    Verify(!hooks->connect(state,&registry) && ui && repairInput && air[46] &&
        module.config==identity && module.event_mask==6,"U043 reconnect with UI and identical manifest");
    reads.clear();
    module.clear(module.user);
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&repairConfig,YR_TECHNO_BUILDING,3,"A");
    Verify(!withoutUI.empty() && reads==withoutUI,"W104 identical ordered shared reads with UI and without UI");
    Verify(module.validate(module.user,fromRemote.data(),module.state_size) &&
        module.restore(module.user,fromRemote.data(),module.state_size,
            [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;}) && word(module.user)==stopped &&
        air[46](module.user,&event,&reply)==YR_B_SET && !reply.value,
        "U043 UI accepts active stop written without UI");
    event.stage=YR_B_UI_OPTION;event.kind=YR_B_UI_REPAIR_ON;
    Verify(ui(module.user,&event,&reply)==YR_B_SET && !reply.value,"U043 reconnected HUD shows restored stop");
    repairInput(module.user,&localKey);
    Verify(repairSubmits==before+1 && word(module.user)==stopped,"U043 local key restored but passive");
    ++resume.sequence;
    module.dispatch(module.user,17,&resume.base);
    Verify(!word(module.user) && ui(module.user,&event,&reply)==YR_B_SET && reply.value==1,
        "U043 synchronized resume after UI reconnect");
    hooks->disconnect(state);
    Verify(!ui && !air[46],"U043 independent UI and economy unsubscribe");

    // Cover both building and mobile paths. The marker fallback has no
    // numeric display on buildings, so it needs a unit for this check.
    bool allEqual=true;
    for (bool present : {false,true}) {
        explicitArt=present;
        std::vector<ReadStamp> baseline;
        for (unsigned denied : {0u,1u,2u,4u,8u,16u,31u,32u,64u,128u,256u,512u,1024u,1536u,2047u,
                                2048u,4096u,8192u,16384u,32768u,63488u,65535u,65536u,131072u,196608u}) {
            declineLocal=denied;
            noRepairHud=(denied&255)!=0;
            declineLighting=(denied&1536)==1536;
            registrations=0;
            Verify(!hooks->connect(state,&registry) && bool(ui)==!noRepairHud &&
                module.config==identity && module.event_mask==6 && air[46] &&
                bool(air[24])==!(denied&1) && bool(air[25])==!(denied&2) &&
                bool(badgeDraw)==!(denied&4) && bool(air[30])==!(denied&8) &&
                bool(air[31])==!(denied&8) && bool(air[21])==!(denied&16) &&
                bool(visual[YR_B_CAMEO])==!(denied&32) && bool(visual[YR_B_REMEMBER_RADAR])==!(denied&64) &&
                bool(visual[YR_B_RING])==!(denied&128) && bool(visual[YR_B_NOTICE])==!(denied&256) &&
                bool(visual[YR_B_ART_LOCAL])==!(denied&512) && bool(visual[YR_B_COLORIZE])==!(denied&1024) &&
                bool(visual[YR_B_TINT])==!declineLighting && bool(visual[YR_B_LIGHT_STYLE])==!declineLighting &&
                bool(campaign)==!(denied&2048) && bool(createdVoice)==!(denied&4096) &&
                bool(sightShare)==!(denied&8192) && bool(air[50])==!(denied&16384) &&
                bool(air[2])==!(denied&32768) &&
                bool(visual[YR_B_DISK_RADIUS])==!(denied&65536) &&
                bool(visual[YR_B_BOLT_STYLE])==!(denied&131072),
                "W107 only declined local callbacks and dependent motion absent");
            reads.clear();
            module.clear(module.user);
            module.configure(module.user,nullptr,0,-1,nullptr);
            module.configure(module.user,&repairConfig,YR_TECHNO_BUILDING,3,"A");
            module.configure(module.user,&repairConfig,YR_TECHNO_UNIT,2,"B");
            module.configure(module.user,&repairConfig,YR_TECHNO_INFANTRY,0,"C");
            module.configure(module.user,&repairConfig,YR_TECHNO_AIRCRAFT,1,"D");
            if (!denied) baseline=reads;
            const bool equal=!baseline.empty() && reads==baseline;
            allEqual&=equal;
            if (GetEnvironmentVariableW(L"YR_PHOBOS_TRACE_CHECKS",nullptr,0))
                std::printf("W107 art=%d declined=%u ordered=%zu/%zu same=%d\n",
                    present,denied,reads.size(),baseline.size(),equal);
            Verify(module.validate(module.user,pausedRepair.data(),module.state_size) &&
                module.restore(module.user,pausedRepair.data(),module.state_size,
                    [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;}) && word(module.user)==stopped,
                "W107 local callback refusal preserves active repair snapshot");
            hooks->disconnect(state);
            Verify(!ui && !air[46] && !air[24] && !air[25] && !badgeDraw && !air[30] &&
                !air[31] && !air[21] && !visualCount && !campaign && !createdVoice && !sightShare &&
                !air[50] && !air[2],"W107 local release clears all listeners");
        }
    }
    explicitArt=false;declineLocal=0;declineLighting=false;noRepairHud=false;
    Verify(allEqual,"W107 shared ordered reads identical on local callback refusal");

    // Keep the same shared animation services while removing the key
    // enumerator and both synchronized routes that could mask a missing
    // mount read. Exercise both render-only and joint HUD refusal.
    minimalArt=refuseMeal=true;
    bool sameMinimal=true;
    for (bool present : {false,true}) {
        explicitArt=present;
        std::vector<ReadStamp> baseline;
        for (unsigned denied : {0u,8u,31u}) for (bool noHud : {false,true}) {
            noRepairHud=noHud;
            declineLocal=denied;
            registrations=0;
            Verify(!hooks->connect(state,&registry) && bool(ui)==!noHud &&
                !air[32] && !mealMotion && bool(air[30])==!denied && bool(air[31])==!denied &&
                module.config==identity && module.event_mask==6 && air[46],
                "W110 no keys or synchronized trail callbacks");
            reads.clear();
            module.clear(module.user);
            module.configure(module.user,nullptr,0,-1,nullptr);
            module.configure(module.user,&repairConfig,YR_TECHNO_BUILDING,3,"A");
            module.configure(module.user,&repairConfig,YR_TECHNO_UNIT,2,"B");
            module.configure(module.user,&repairConfig,YR_TECHNO_INFANTRY,0,"C");
            module.configure(module.user,&repairConfig,YR_TECHNO_AIRCRAFT,1,"D");
            if (!denied && !noHud) baseline=reads;
            size_t mounts=0;
            for (const auto& read : reads)
                if (read.layer==YR_INI_ART && read.key=="LaserTrail0.Type") ++mounts;
            const bool equal=mounts==4 && reads==baseline;
            sameMinimal&=equal;
            if (GetEnvironmentVariableW(L"YR_PHOBOS_TRACE_CHECKS",nullptr,0))
                std::printf("W110 art=%d declined=%u noHud=%d ordered=%zu/%zu mounts=%zu same=%d\n",
                    present,denied,noHud,reads.size(),baseline.size(),mounts,equal);
            Verify(module.validate(module.user,pausedRepair.data(),module.state_size) &&
                module.restore(module.user,pausedRepair.data(),module.state_size,
                    [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;}) && word(module.user)==stopped,
                "W110 active repair without key enumeration");
            hooks->disconnect(state);
            Verify(!air[30] && !air[31] && !air[46] && !ui && !visualCount,
                "W110 disconnect without key enumeration");
        }
    }
    minimalArt=refuseMeal=explicitArt=noRepairHud=false;
    declineLocal=0;
    Verify(sameMinimal,"W110 four ordered ART mounts without key enumeration");
    // Exercise each local refusal, plus the three-way input gate. Compare
    // the exact sequence including misses and all four class bindings.
    testingNotices=true;
    bool noticesEqual=true;
    for (bool present : {false,true}) {
        explicitArt=present;
        std::vector<ReadStamp> baseline;
        for (unsigned denied : {0u,1u,2u,4u,8u,16u,15u,96u,160u,192u,224u,255u}) for (bool noHud : {false,true}) {
            noRepairHud=noHud;
            declineNotices=denied;
            registrations=0;
            Verify(!hooks->connect(state,&registry) && bool(ui)==!noHud &&
                module.config==identity && module.event_mask==6 && air[46] && repairInput &&
                bool(previewAlert)==!(denied&1) && bool(visual[YR_B_BEACON_KEY])==!(denied&2) &&
                bool(visual[YR_B_BEACON_SLOT])==!(denied&4) && overloadHooks[0] &&
                bool(overloadHooks[1])==!(denied&8) && bool(voice)==!(denied&16) &&
                bool(visual[YR_B_KEY])==!(denied&32) && bool(visual[YR_B_POINTER])==!(denied&64) &&
                bool(visual[YR_B_DEFAULT_VISUAL])==!(denied&128),
                "W115 local refusal retains simulated overload and repair");
            reads.clear();
            module.clear(module.user);
            module.configure(module.user,nullptr,0,-1,nullptr);
            module.configure(module.user,&repairConfig,YR_TECHNO_BUILDING,3,"A");
            module.configure(module.user,&repairConfig,YR_TECHNO_UNIT,2,"B");
            module.configure(module.user,&repairConfig,YR_TECHNO_INFANTRY,0,"C");
            module.configure(module.user,&repairConfig,YR_TECHNO_AIRCRAFT,1,"D");
            if (!denied && !noHud) {
                unsigned observed=0;
                for (const auto& read : reads) {
                    if (read.key=="CombatAlert") observed|=1;
                    if (read.key=="AllowBeaconHotKeyInSinglePlayer") observed|=2;
                    if (read.key=="AutoRemoveEarliestBeacon") observed|=4;
                    if (read.key=="Overload.DeathSound") observed|=8;
                    if (read.key=="Harvester.Counted") observed|=16;
                    if (read.key=="CombatAlert.EVA") observed|=32;
                }
                Verify(observed==(present?63u:31u),"W115 positive shared keys");
                baseline=reads;
            }
            const bool equal=!baseline.empty() && reads==baseline;
            noticesEqual&=equal;
            if (GetEnvironmentVariableW(L"YR_PHOBOS_TRACE_CHECKS",nullptr,0))
                std::printf("W115 explicit=%d declined=%u noHud=%d ordered=%zu/%zu same=%d\n",
                    present,denied,noHud,reads.size(),baseline.size(),equal);
            Verify(module.validate(module.user,pausedRepair.data(),module.state_size) &&
                module.restore(module.user,pausedRepair.data(),module.state_size,
                    [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;}) && word(module.user)==stopped,
                "W115 stopped repair after local refusal");
            hooks->disconnect(state);
            Verify(!previewAlert && !voice && !overloadHooks[0] && !overloadHooks[1] &&
                !ui && !air[46] && !visualCount,"W115 local and simulation disconnect");
        }
    }
    explicitArt=noRepairHud=testingNotices=false;
    declineNotices=0;
    Verify(noticesEqual,"W115 equal shared calls for local refusals");
}
