// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Anim/Body.cpp SetAnimOwnerHouseKind, New-or-Enhanced-Logics: Anim to unit.
// The V1 expiry hook supplies an already assigned house, a floor/deck and
// offsets. Never substitute a local roll, a captured firer or a new owner.
namespace AnimPlacement {
bool ReadOrder(char (&out)[64],std::string_view v) {
    if (v.empty() || v.size()>=sizeof(out)) return false;
    std::memcpy(out,v.data(),v.size());
    out[v.size()]=0;
    return true;
}
void Bind(State& s,const Rules& art,int index,decltype(s.placement.rows)& rows,
          std::vector<std::pair<int,std::string>>& pending) {
    using namespace YRpp::Ini;
    char name[128]{};
    if (art.text("CreateUnit",name,YR_INI_ART,YR_INI_ART)!=Result::Applied ||
        !_stricmp(name,"<none>")) return;
    const auto read=[&](const char* key,auto parse) {
        return Read<96>(art.ini,art.section,key,YR_INI_ART,YR_INI_ART,parse);
    };
    const auto flag=[&](const char* key,uint32_t& value) {
        return read(key,[&](auto v){return Boolean(v,value);})!=Result::Invalid;
    };
    int32_t facing{};
    uint32_t random=1,required{},inherit{};
    uint8_t owner=YR_ANIM_VICTIM;
    if (!flag("CreateUnit.RandomFacing",random) || !flag("CreateUnit.RequireOwner",required) ||
        !flag("CreateUnit.InheritFacings",inherit) ||
        read("CreateUnit.Facing",[&](auto v){return Integer(v,facing) && unsigned(facing)<=255;})==Result::Invalid ||
        read("CreateUnit.Owner",[&](auto v){
            using Text::detail::EqualIgnoreCase;
            if (EqualIgnoreCase(v,"default")) owner=0;
            else if (EqualIgnoreCase(v,"victim")) owner=YR_ANIM_VICTIM;
            else if (EqualIgnoreCase(v,"invoker")) owner=YR_ANIM_INVOKER;
            else if (EqualIgnoreCase(v,"killer")) owner=YR_ANIM_KILLER;
            else if (EqualIgnoreCase(v,"civilian")) owner=YR_ANIM_CIVILIAN;
            else if (EqualIgnoreCase(v,"special") || EqualIgnoreCase(v,"neutral") || EqualIgnoreCase(v,"random")) owner=64;
            else return false;
            return true;
        })==Result::Invalid) return;
    State::Placement::Row row{};
    uint32_t ground{},turret{},path{},parachute{};
    if (!flag("CreateUnit.AlwaysSpawnOnGround",ground) ||
        !flag("CreateUnit.InheritTurretFacings",turret) ||
        !flag("CreateUnit.ConsiderPathfinding",path) ||
        !flag("CreateUnit.SpawnParachutedInAir",parachute) ||
        read("CreateUnit.Mission",[&](auto v){return ReadOrder(row.mission,v);})==Result::Invalid ||
        read("CreateUnit.AIMission",[&](auto v){return ReadOrder(row.aiMission,v);})==Result::Invalid ||
        (!ground && read("CreateUnit.SpawnHeight",[&](auto v){return Integer(v,row.height);})==Result::Invalid)) return;
    if (!IndexTypes(s)) return;
    const auto it=s.byName.find(Fold(name));
    if (it==s.byName.end() || it->second<0 || it->second%4>YR_TECHNO_AIRCRAFT) return;
    row.type=it->second;
    row.facing=uint16_t(random ? YR_ANIM_RANDOM_FACING : facing);
    row.owner=owner;row.ground=ground!=0;row.require=required!=0;row.inherit=inherit!=0;
    row.turret=turret!=0;row.path=path!=0;row.parachute=parachute!=0;
    if (Read<4096>(art.ini,art.section,"CreateUnit.SpawnAnim",YR_INI_ART,YR_INI_ART,
        [&](std::string_view list) {
            if (Text::detail::EqualIgnoreCase(list,"<none>")) return true;
            while (!list.empty()) {
                const auto n=list.find(',');
                const auto item=YRpp::Ini::Trim(list.substr(0,n));
                if (!item.empty()) pending.emplace_back(index,Fold(item));
                if (n==list.npos) break;
                list.remove_prefix(n+1);
            }
            return true;
        })==Result::Invalid) return;
    rows.emplace(index,std::move(row));
}

int32_t __cdecl Plan(void* user,const YR_AnimationEndV1* e,YR_PlacementV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->type<0 || e->instance<0 || !e->owner.generation ||
        out->owner.generation!=e->owner.generation || out->owner.slot!=e->owner.slot ||
        out->owner.id!=e->owner.id || out->type.generation!=e->owner.generation ||
        unsigned(out->cell.layer)>1 || out->offset_x< -128 || out->offset_x>127 ||
        out->offset_y< -128 || out->offset_y>127) return 0;
    const auto& s=*static_cast<const State*>(user);
    if (!s.placement.bound || !s.animsReady || s.placement.rows.empty()) return 0;
    const auto found=s.placement.rows.find(e->type);
    if (found==s.placement.rows.end()) return 0;
    const auto& row=found->second;
    auto* extended=out->struct_size>=sizeof(YR_AnimationPlacementV1) ?
        reinterpret_cast<YR_AnimationPlacementV1*>(out) : nullptr;
    if (!extended && (_stricmp(row.mission,"Guard") || (*row.aiMission && _stricmp(row.aiMission,"Guard")) ||
        row.turret || row.path || !row.animations.empty() || (!row.ground && (row.parachute || row.height>0)))) return 0;
    const auto* origin=e->struct_size>=sizeof(YR_AnimationOriginV1) ?
        reinterpret_cast<const YR_AnimationOriginV1*>(e) : nullptr;
    const uint32_t flags=origin ? origin->flags : 0;
    const auto valid=[&](const YR_WorldHouseV1& h) {
        return h.generation==e->owner.generation && h.slot>=0 && h.id>=0;
    };
    YR_WorldHouseV1 house=e->owner;
    if (flags&YR_ANIM_OWNER_RESOLVED) {
        // Owner was resolved once before the firing animation's first draw.
    } else if (row.owner>=64) return 0;
    else if (flags&row.owner) {
        switch (row.owner) {
            case YR_ANIM_VICTIM: house=origin->victim;break;
            case YR_ANIM_INVOKER: house=origin->invoker_house;break;
            case YR_ANIM_KILLER: house=origin->killer;break;
            case YR_ANIM_CIVILIAN: house=origin->civilian;break;
        }
        if (!valid(house)) return 0; // malformed advertised fact
    } else if (row.owner && row.owner!=YR_ANIM_VICTIM) {
        if (!origin) return 0;
        house={};
    }
    if (!valid(house)) {
        if (row.require || !(flags&YR_ANIM_CIVILIAN) || !valid(origin->civilian)) return 0;
        house=origin->civilian;
    }
    uint32_t facing=row.facing;
    if (row.inherit && row.type%4==YR_TECHNO_UNIT && (flags&YR_ANIM_DEATH_DIR)) {
        if (unsigned(origin->body)>255 || unsigned(origin->turret)>255) return 0;
        facing=origin->body;
    }
    if (facing==YR_ANIM_RANDOM_FACING && !(flags&YR_ANIM_CAN_RANDOM)) return 0;
    // Do not silently lower airborne spawns. The host still validates
    // ownership, generation, occupancy, bridge and final placement atomically.
    if (!extended && !row.ground) {
        YR_BSurfaceV1 surface{sizeof(surface)};
        if (!s.ops || s.ops->struct_size<offsetof(YR_BOperationsV1,surface)+sizeof(s.ops->surface) ||
            !s.ops->surface || s.ops->surface(e->owner.generation,{e->x,e->y,e->z},&surface)!=1 ||
            surface.struct_size<sizeof(surface) ||
            (out->cell.layer ? surface.bridge!=1 || e->z!=surface.deck : e->z!=surface.height)) return 0;
    }
    if (extended) {
        extended->options=YR_CREATE_OPTIONS | (row.ground ? YR_CREATE_GROUND : 0) |
            (row.path ? YR_CREATE_PATH : 0) | (row.parachute ? YR_CREATE_PARACHUTE : 0) |
            (row.turret ? YR_CREATE_TURRET : 0);
        extended->height=row.height;
        strcpy_s(extended->mission,row.mission);
        strcpy_s(extended->ai_mission,row.aiMission);
        extended->animation_count=uint32_t(row.animations.size());
        extended->animations=row.animations.data();
    }
    out->type={e->owner.generation,row.type%4,row.type/4};
    out->owner=house;
    out->facing=facing;
    return 1;
}
// Terminal receipt. The host owns both successful actors and rollback.
// Never enqueue a retry or retain the transient reference.
void __cdecl Receipt(void*,const YR_AnimationEndV1*,int32_t,const YR_TechnoRefV1*) noexcept {}
}
