// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(placePlan && placeReceipt && placementCalls==4,"N008 one expiry pair per connection");
    static const char* missing{};
    static const char* valueForKey{};
    static const char* unitName="e2";
    YR_SidebarConfigV2 localRules{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer!=YR_INI_ART || strcmp(section,"A")) return 0;
        const char* v="";
        if (missing && !strcmp(key,missing)) v=valueForKey;
        else if (!strcmp(key,"CreateUnit")) v=unitName;
        else if (!strcmp(key,"CreateUnit.RandomFacing")) v="no";
        else if (!strcmp(key,"CreateUnit.Facing")) v="255";
        else if (!strcmp(key,"CreateUnit.Owner")) v="Victim";
        else if (!strcmp(key,"CreateUnit.RequireOwner")) v="yes";
        return std::snprintf(buf,cap,"%s",v);
    },nullptr};
    YR_AnimationEndV1 end{sizeof(end),73,0,200,90,80,200,{19,2,60}};
    const YR_PlacementV1 pristine{sizeof(pristine),0,{19,-1,-1},end.owner,{0,0,1},-128,127};
    auto p=pristine;
    const auto rejected=[&](const char* message) {
        const auto before=p;
        Verify(!placePlan(module.user,&end,&p) && !memcmp(&before,&p,sizeof(p)),message);
    };
    const auto configure=[&](const char* key=nullptr,const char* v="") {
        module.configure(module.user,nullptr,0,-1,nullptr);
        p=pristine;
        rejected("N008 reset drops plans");
        missing=key;valueForKey=v;
        module.configure(module.user,&localRules,YR_TECHNO_UNIT,0,"T");
    };
    configure();
    const int loads=animLoads,lookups=indexed;
    Verify(placePlan(module.user,&end,&p)==1 && p.type.generation==19 && p.type.kind==YR_TECHNO_INFANTRY &&
        p.type.index==1 && p.facing==255 && p.owner.id==60 && p.owner.slot==2 && p.cell.layer==1 &&
        p.offset_x==-128 && p.offset_y==127 && !p.strength,"N008 bridge and offset endpoints");
    const YR_TechnoRefV1 empty{};
    placeReceipt(module.user,&end,YR_SIM_REJECTED,&empty);
    p=pristine;
    end.z=201;rejected("N008 no forced descent");end.z=200;
    end.type=1;rejected("N008 unrelated animation");end.type=0;
    p.owner.slot=-1;end.owner.slot=-1;rejected("N008 unowned");end.owner.slot=2;
    p=pristine;p.type.generation=18;rejected("N008 stale generation");
    p=pristine;p.offset_y=128;rejected("N008 invalid offset");
    p=pristine;--p.struct_size;rejected("N008 short output");
    p=pristine;--end.struct_size;rejected("N008 short input");++end.struct_size;
    auto surface=ops.surface;ops.surface=nullptr;
    rejected("N008 cannot establish floor");ops.surface=surface;
    const auto prefix=ops.struct_size;
    ops.struct_size=offsetof(YR_BOperationsV1,surface);
    rejected("N008 surface entry outside service prefix");
    ops.struct_size=prefix;
    ops.surface=[](uint64_t,YR_BPointV1,YR_BSurfaceV1* row)->int32_t {
        row->bridge=1;row->deck=200;row->struct_size=offsetof(YR_BSurfaceV1,deck);return 1;
    };
    rejected("N008 successful but truncated bridge sample");
    ops.surface=surface;
    Verify(loads==animLoads && lookups==indexed,"N008 no event-time catalog reads");
    unitName="T";configure("CreateUnit.Facing","0");
    p.cell.layer=0;end.z=8;
    Verify(placePlan(module.user,&end,&p)==1 && p.type.kind==YR_TECHNO_UNIT && !p.facing,"N008 vehicle on ground");
    unitName="J";configure("CreateUnit.AlwaysSpawnOnGround","true");end.z=300;
    Verify(placePlan(module.user,&end,&p)==1 && p.type.kind==YR_TECHNO_AIRCRAFT,"N008 aircraft ground policy");
    const YR_TechnoRefV1 created{19,9,23,YR_TECHNO_AIRCRAFT};
    placeReceipt(module.user,&end,1,&created);
    end.z=200;
    configure("CreateUnit.RandomFacing");rejected("N008 missing synchronized RNG");
    YR_AnimationOriginV1 origin{end,YR_ANIM_VICTIM|YR_ANIM_CAN_RANDOM};
    origin.base.struct_size=sizeof(origin);
    origin.victim={19,5,65};
    const auto claim=[&](bool ok) {
        p=pristine;p.owner=origin.base.owner;
        const auto before=p;
        Verify(placePlan(module.user,&origin.base,&p)==int(ok) && (ok || !memcmp(&p,&before,sizeof(p))),
            "N008 optional tail with atomic pass");
    };
    claim(true);
    Verify(p.owner.id==65 && p.facing==YR_ANIM_RANDOM_FACING,"N008 victim and host RNG");
    --origin.base.struct_size;claim(false);++origin.base.struct_size;
    origin.flags=YR_ANIM_VICTIM;claim(false);
    origin.flags|=YR_ANIM_CAN_RANDOM;origin.victim.generation=18;claim(false);
    origin.victim.generation=19;
    origin.flags=YR_ANIM_CIVILIAN;origin.civilian={19,8,68};
    origin.base.owner={19,-1,-1};configure();claim(false);
    configure("CreateUnit.RequireOwner","off");claim(true);
    Verify(p.owner.slot==8,"N008 first civilian when no owner");
    origin.flags|=YR_ANIM_KILLER|YR_ANIM_INVOKER;
    origin.killer={19,4,64};origin.invoker_house={19,3,63};
    configure("CreateUnit.Owner","Killer");claim(true);
    Verify(p.owner.id==64,"N008 killer identity");
    configure("CreateUnit.Owner","Invoker");claim(true);
    Verify(p.owner.id==63,"N008 original invoker");
    origin.flags=YR_ANIM_CIVILIAN;claim(false);
    unitName="T";configure("CreateUnit.InheritFacings","yes");
    origin.base.owner=end.owner;origin.flags=YR_ANIM_DEATH_DIR;origin.body=123;origin.turret=20;
    claim(true);Verify(p.facing==123,"N008 body inherits without extra draw");
    origin.body=256;claim(false);
    configure("CreateUnit.Facing","256");rejected("N008 invalid facing");
    configure("CreateUnit.Owner","Random");rejected("N008 no invented house");
    configure("CreateUnit.Mission","Hunt");rejected("N008 unsupported order");
    configure("CreateUnit.SpawnHeight","12");rejected("N008 unsupported altitude");
    // The prefix still rejects unsupported effects. The larger caller
    // accepts exactly the same settings without discarding the payload.
    const auto claimExtended=[&](const char* key,const char* v) {
        configure(key,v);
        YR_AnimationPlacementV1 full{};
        full.base=pristine;full.base.struct_size=sizeof(full);
        Verify(placePlan(module.user,&end,&full.base)==1 && (full.options&YR_CREATE_OPTIONS),
            "N008 extended request accepted");
        return full;
    };
    Verify(!strcmp(claimExtended("CreateUnit.Mission","Hunt").mission,"Hunt"),"N008 extended task");
    Verify(!strcmp(claimExtended("CreateUnit.AIMission","Move").ai_mission,"Move"),"N008 extended AI task");
    Verify(claimExtended("CreateUnit.InheritTurretFacings","yes").options&YR_CREATE_TURRET,"N008 turret");
    Verify(claimExtended("CreateUnit.ConsiderPathfinding","yes").options&YR_CREATE_PATH,"N008 path");
    Verify(claimExtended("CreateUnit.SpawnHeight","12").height==12,"N008 positive altitude");
    Verify(claimExtended("CreateUnit.SpawnHeight","0").height==0,"N008 explicit floor");
    Verify(claimExtended("CreateUnit.SpawnParachutedInAir","yes").options&YR_CREATE_PARACHUTE,"N008 parachute");
    const auto effect=claimExtended("CreateUnit.SpawnAnim","A,A");
    Verify(effect.animation_count==2 && effect.animations && effect.animations[0]==0 && effect.animations[1]==0,
        "N008 list resolved after the catalog");
    configure("CreateUnit","HQ");rejected("N008 exclude building");
    configure("CreateUnit","<none>");rejected("N008 disable on rebind");
}
