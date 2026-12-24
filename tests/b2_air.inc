// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_SidebarConfigV2 test{"",nullptr,[](void*,uint32_t layer,const char* section,const char* key,
                                        char* dest,uint32_t cap)->int32_t {
        const char* v="";
        if (layer==YR_INI_RULES && !strcmp(section,"Drone")) {
            if (!strcmp(key,"Missile.Tracing")) v="no";
            if (!strcmp(key,"InitialSpawnsNumber")) v="1";
            if (!strcmp(key,"Spawner.DelayFrames") || !strcmp(key,"FlightCrash")) v="0";
            if (!strcmp(key,"FlightClimb")) v="65535";
            if (!strcmp(key,"Missile.UseDeathWeaponWhenIntercepted") || !strcmp(key,"Powered.KillSpawns") ||
                !strcmp(key,"Promote.IncludeSpawns") || !strcmp(key,"Spawner.UseTurretFacing") ||
                !strcmp(key,"Spawner.AttackImmediately") || !strcmp(key,"Spawner.RecycleOnTurret") ||
                !strcmp(key,"MissileSpawnUseOtherFLHs") || !strcmp(key,"Spawner.ReturnOnRepairDone")) v="yes";
            if (!strcmp(key,"FiringForceScatter")) v="no";
        } else if (layer==YR_INI_MAP && !strcmp(section,"Drone")) {
            if (!strcmp(key,"FiringForceScatter")) v="yes";
        } else if (layer==YR_INI_RULES && !strcmp(section,"NonMissile")) {

            if (!strcmp(key,"Missile.UseDeathWeaponWhenIntercepted")) v="yes";
        } else if (layer==YR_INI_RULES && !strcmp(section,"65536")) {
            if (!strcmp(key,"FlightClimb") || !strcmp(key,"FlightCrash")) v="65536";
        } else if (layer==YR_INI_RULES && !strcmp(key,"JumpjetSpeedType")) v=section;
        return std::snprintf(dest,cap,"%s",v);
    },nullptr};
    module.configure(module.user,&test,YR_TECHNO_AIRCRAFT,41,"Drone");
    Verify(airPlans==1 && trace==0 && scatter==1 && climb==65535 && descent==0,"aircraft map override and bounds");
    trace=1;climb=descent=-1;
    module.configure(module.user,&test,YR_TECHNO_UNIT,41,"NonMissile");
    module.configure(module.user,&test,YR_TECHNO_AIRCRAFT,41,"65536");
    Verify(airPlans==1 && plans==1 && climb==-1 && descent==-1,"no missile flag on ground");
    {
        // A malformed list must not mask independent settings on the type.
        static int commits{};
        static YR_SpawnSlotsV1 saved{};
        const auto prior=actions.spawn_slots;
        actions.spawn_slots=[](const YR_SpawnSlotsV1* p)->int32_t {
            ++commits;
            saved=*p;
            Verify(!p->count && !p->aircraft,"no partial queue after invalid aircraft");
            return 1;
        };
        const YR_SidebarConfigV2 invalid{"",nullptr,
            [](void*,uint32_t layer,const char* section,const char* key,char* dest,uint32_t cap)->int32_t {
                const char* text="";
                if (layer==YR_INI_RULES && !strcmp(section,"BrokenQueue")) {
                    if (!strcmp(key,"Spawns.Queue")) text="J,<none>,T";
                    if (!strcmp(key,"InitialSpawnsNumber")) text="0";
                    if (!strcmp(key,"Powered.KillSpawns") || !strcmp(key,"Missile.UseDeathWeaponWhenIntercepted"))
                        text="yes";
                }
                return std::snprintf(dest,cap,"%s",text);
            },nullptr};
        module.configure(module.user,&invalid,YR_TECHNO_BUILDING,81,"BrokenQueue");
        Verify(commits==1 && saved.initial==0 && saved.flags==YR_SPAWN_POWER_LOSS,
            "invalid queue preserves empty hangar and power-loss rule");
        module.configure(module.user,&invalid,YR_TECHNO_AIRCRAFT,82,"BrokenQueue");
        Verify(commits==2 && saved.initial==0 && saved.flags==YR_SPAWN_INTERCEPT_DEATH,
            "invalid queue preserves missile death rule");
        actions.spawn_slots=nullptr;
        module.configure(module.user,&invalid,YR_TECHNO_AIRCRAFT,82,"BrokenQueue");
        Verify(commits==2,"absent spawn binding remains optional");
        actions.spawn_slots=prior;
    }

    {
        // Reinforcement placement is type-only. The other hooks must
        // reject stale or mismatched owners even after a rules rebind.
        YR_SidebarConfigV2 opts{"",nullptr,[](void*,uint32_t layer,const char* section,const char* key,
                                              char* dest,uint32_t cap)->int32_t {
            const char* value="";
            if (layer==YR_INI_RULES && !strcmp(section,"AudioVisual")) {
                if (!strcmp(key,"FlyNoWobbles")) value="yes";
                if (!strcmp(key,"DefaultLandingAnim.Dropship")) value="LAND";
                if (!strcmp(key,"DefaultLandingAnim.Carryall")) value="<none>";
            }
            if (layer==YR_INI_RULES && !strcmp(section,"P03Drop")) {
                if (!strcmp(key,"IsDropship") || !strcmp(key,"Missile.Cruise")) value="yes";
                if (!strcmp(key,"Missile.TakeOffSeparation")) value="0";
                if (!strcmp(key,"SpawnDistanceFromTarget")) value="-2.503";
                if (!strcmp(key,"SpawnHeight")) value="32767";
            }
            if (layer==YR_INI_MAP && !strcmp(section,"P03Drop") && !strcmp(key,"FlyNoWobbles")) value="no";
            if (layer==YR_INI_RULES && !strcmp(section,"P03Carry") && !strcmp(key,"Carryall")) value="yes";
            return std::snprintf(dest,cap,"%s",value);
        },nullptr};
        YR_BEventV1 ev{sizeof(ev)};
        ev.type_index=83;ev.instance=44;ev.kind=1;
        ev.actor={19,123,44,YR_TECHNO_AIRCRAFT};ev.owner={1,21,19};
        YR_BReplyV1 result{sizeof(result)};
        auto readAir=[&](int index,unsigned stage,int expected) {
            ev.stage=stage;
            const int code=air[index](module.user,&ev,&result);
            return expected==INT_MIN ? code==YR_B_PASS : code==YR_B_SET && result.value==expected;
        };
        module.configure(module.user,&opts,YR_TECHNO_AIRCRAFT,83,"P03Drop");
        Verify(readAir(4,YR_B_ATTACHED_ART,12),"dropship-specific landing fallback");
        Verify(readAir(3,YR_B_ROCKET,0),"zero takeoff separation remains explicit");
        ev.kind=0;
        Verify(readAir(3,YR_B_ROCKET,1),"explicit cruise on raise phase");
        Verify(readAir(1,YR_B_AIR_SPAWN,7) && result.dx==-641 && result.dy==32767,
            "signed reinforcement offset and maximum spawn height");
        ev.kind=1;
        ev.data.scene.resource=-1;ev.data.scene.frame=2;
        Verify(readAir(2,YR_B_AIR_DRAW,INT_MIN),"ordinary plane retains native wobble on explicit no");
        ev.data.scene.resource=1;
        Verify(readAir(2,YR_B_AIR_DRAW,2),"dropship restores the native wave on explicit no");
        ev.data.scene.frame=-1;
        Verify(readAir(2,YR_B_AIR_DRAW,-1),"dropship negative wave sample");
        ev.data.scene.frame=3;
        Verify(readAir(2,YR_B_AIR_DRAW,INT_MIN),"out-of-range wave rejected");
        ev.data.scene.frame=1;ev.owner.generation++;
        Verify(readAir(2,YR_B_AIR_DRAW,INT_MIN),"retired dropship owner ignored");
        --ev.owner.generation;
        module.configure(module.user,&opts,YR_TECHNO_AIRCRAFT,83,"P03Carry");
        Verify(readAir(4,YR_B_ATTACHED_ART,-1) && readAir(2,YR_B_AIR_DRAW,0),
            "carryall explicit no animation and global no wobble");
        Verify(readAir(3,YR_B_ROCKET,INT_MIN) && readAir(1,YR_B_AIR_SPAWN,INT_MIN),
            "rebind retires previous rocket and spawn settings");
        module.configure(module.user,&test,YR_TECHNO_AIRCRAFT,83,"Unbound");
        Verify(readAir(4,YR_B_ATTACHED_ART,INT_MIN) && readAir(2,YR_B_AIR_DRAW,INT_MIN),
            "retire custom landing and wobble together");
    }
    auto speed=[&](const char* type) {
        jet=-1;
        module.configure(module.user,&test,YR_TECHNO_UNIT,42,type);
        return jet;
    };
    Verify(speed("0")==0 && speed("4")==4 && speed("7")==7,"valid destination speed types");
    Verify(speed("-2")==-1 && speed("8")==-1 && speed("2147483647")==-1,"reject invalid speed type");
}
