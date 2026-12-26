// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Anim/Body.cpp SetAnimOwnerHouseKind, New-or-Enhanced-Logics: Anim to unit.
// The V1 expiry hook supplies an already assigned house, a floor/deck and
// offsets. Never substitute a local roll, a captured firer or a new owner.
namespace AnimPlacement {
void Bind(State& s,const Rules& art,int index,decltype(s.placement.rows)& rows) {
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
    const auto off=[&](const char* key) {
        uint32_t value{};
        return flag(key,value) && !value;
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
    const auto guard=[](auto v){return Text::detail::EqualIgnoreCase(v,"guard");};
    if (read("CreateUnit.Mission",guard)==Result::Invalid || read("CreateUnit.AIMission",guard)==Result::Invalid ||
        !off("CreateUnit.InheritTurretFacings") ||
        !off("CreateUnit.ConsiderPathfinding") ||
        read("CreateUnit.SpawnAnim",[](auto v){return Text::detail::EqualIgnoreCase(v,"<none>");})==Result::Invalid)
        return;
    uint32_t ground{};
    if (read("CreateUnit.AlwaysSpawnOnGround",[&](auto v){return Boolean(v,ground);})==Result::Invalid ||
        (!ground && (!off("CreateUnit.SpawnParachutedInAir") ||
            read("CreateUnit.SpawnHeight",[](auto v){int32_t n{};return Integer(v,n) && n<=0;})==Result::Invalid)))
        return;
    if (!IndexTypes(s)) return;
    const auto it=s.byName.find(Fold(name));
    if (it==s.byName.end() || it->second<0 || it->second%4>YR_TECHNO_AIRCRAFT) return;
    rows.emplace(index,State::Placement::Row{it->second,
        uint16_t(random ? YR_ANIM_RANDOM_FACING : facing),owner,bool(ground),bool(required),bool(inherit)});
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
    const auto row=found->second;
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
    if (!row.ground) {
        YR_BSurfaceV1 surface{sizeof(surface)};
        if (!s.ops || s.ops->struct_size<offsetof(YR_BOperationsV1,surface)+sizeof(s.ops->surface) ||
            !s.ops->surface || s.ops->surface(e->owner.generation,{e->x,e->y,e->z},&surface)!=1 ||
            surface.struct_size<sizeof(surface) ||
            (out->cell.layer ? surface.bridge!=1 || e->z!=surface.deck : e->z!=surface.height)) return 0;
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
