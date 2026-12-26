// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside PhobosSimulation's implementation namespace.
int Edge(const Rules& c,const char* key,int fallback) {
    YRpp::Ini::Read<64>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
        const auto eq=[&](const char* id) {
            return v.size()==std::strlen(id) && !_strnicmp(v.data(),id,v.size());
        };
        if (eq("owner")) fallback=0;
        else if (eq("closest")) fallback=YR_B_EDGE_CLOSEST;
        else if (eq("random")) fallback=YR_B_EDGE_RANDOM;
        else return false;
        return true;
    });
    return fallback;
}
void Aircraft(State& state,const Rules& c,const Rules& general,int index) {
    const int scatter=c.flag("FiringForceScatter",general.flag("AircraftFiringForceScatter",-1));
    if (scatter>=0) state.api->movement(YR_MOVE_ATTACK_SCATTER,scatter);
    const int climb=c.number("FlightClimb",-1,-1,65535);
    const int descent=c.number("FlightCrash",-1,-1,65535);
    if (climb>=0) state.api->movement(YR_MOVE_FLIGHT_CLIMB,climb);
    if (descent>=0) state.api->movement(YR_MOVE_FLIGHT_DESCENT,descent);
    const int tracking=c.flag("Missile.Tracing",c.flag("MissileSpawn",0) ? 0 : -1);
    if (tracking>=0) state.api->movement(YR_MOVE_TRACE_MISSILE,tracking);
    Air plan{};
    plan.cruise=c.flag("Missile.Cruise",0);
    plan.interval=c.number("Missile.TakeOffSeparation",-1,0,INT_MAX);
    if (c.text("LandingAnim",plan.landing)==Result::Missing) {
        const auto tag=c.flag("IsDropship",0) ? "DefaultLandingAnim.Dropship" :
            c.flag("Carryall",0) ? "DefaultLandingAnim.Carryall" : "DefaultLandingAnim";
        Rules{c.ini,"AudioVisual"}.text(tag,plan.landing);
    }
    plan.shuffle=c.flag("CurleyShuffle",-1);
    plan.noWobble=c.flag("FlyNoWobbles",Rules{c.ini,"AudioVisual"}.flag("FlyNoWobbles",-1));
    plan.spawn=Edge(c,"SpawnFromEdge",Edge(general,"AircraftSpawnFromEdge",0));
    plan.retreat=Edge(c,"RetreatToEdge",Edge(general,"AircraftRetreatToEdge",0));
    plan.altitude=c.number("SpawnHeight",-1,1,32767);
    const double distance=c.real("SpawnDistanceFromTarget",DBL_MAX,-1024,1024);
    // Same signed lepton conversion as the AirportExit distance service.
    if (distance!=DBL_MAX) plan.distance=int(std::round(distance*256.));
    if (!*plan.landing && !plan.cruise && plan.interval<0 && plan.shuffle<0 && plan.noWobble<0 && !plan.spawn && !plan.retreat &&
        plan.altitude<0 && plan.distance==INT_MIN) state.flight.erase(index);
    else state.flight.insert_or_assign(index,plan);
}
// OreGathering uses the first matching ore position, or element zero
// for every ore if the type list was omitted. Parse at most the four
// native ore slots once at binding. Draw never reads INI or advances time.
void BindGather(State& s,const Rules& c,int index) {
    s.gather.erase(index);
    std::array<int,4> ids{},frames{},animations{};
    uint32_t n=0,f=0,a=0;
    const auto names=YRpp::Ini::Read<1024>(c.ini,c.section,"OreGathering.Anims",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view text) {
            if (!IndexAnims(s,c.ini)) return false;
            return YRpp::Ini::List(text,animations,a,[&](std::string_view key,int& id) {
                if (key.size()>=128) return false;
                const auto it=s.animNames.find(Fold(key));
                if (it==s.animNames.end() || it->second<0) return false;
                id=it->second;return true;
            });
        });
    if (names!=Result::Applied || !a) return;
    const auto list=[&](const char* key,auto& values,uint32_t& count,int lo,int hi) {
        return YRpp::Ini::Read<256>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view text) {
                // List commits atomically. A numeric but unusable map entry
                // must not replace an existing rules list. With no prior
                // layer, keep the native per-slot frame fallback below.
                const bool replacing=count!=0;
                return YRpp::Ini::List(text,values,count,[&](std::string_view token,int& v) {
                    return YRpp::Ini::Integer(token,v) && (!replacing || (v>=lo && v<=hi));
                });
            });
    };
    if (list("OreGathering.Tiberiums",ids,n,0,3)==Result::Invalid ||
        list("OreGathering.FramesPerDir",frames,f,1,INT_MAX/8)==Result::Invalid ||
        (n && a<n) || (f && f<n) || !s.draw) return;
    std::array<State::GatherFrame,4> slots{};
    unsigned mask=0;
    for (unsigned i=0;i<(n ? n:4);++i) {
        const unsigned ore=n ? ids[i]:i;
        if (ore>=4) return;
        if (mask&(1u<<ore)) continue;
        mask|=1u<<ore;
        const auto at=n ? i:0;
        const int count=f ? frames[at]:15;
        // Eight facing rows must fit the signed frame index.
        if (count>0 && count<=INT_MAX/8) slots[ore]={animations[at],count};
    }
    s.gather.emplace(index,slots);
}
int32_t __cdecl AirDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (e->stage==YR_B_ATTACHED_ART && e->kind==2 && s.art && s.strikeReady &&
        !s.rings.empty() && e->actor.registration && e->actor.generation &&
        e->actor.id>0 && e->actor.id==e->instance && unsigned(e->actor.kind)<=YR_TECHNO_BUILDING &&
        e->target.registration && e->target.generation==e->actor.generation &&
        e->target.id>0 && e->target.id!=e->actor.id && unsigned(e->target.kind)<=YR_TECHNO_BUILDING &&
        (!e->owner.generation || e->owner.generation==e->actor.generation)) {
        // The scoped capture's warhead is passed in scene.frame. Never
        // remember it on the controller: capture can reenter here.
        const auto it=s.rings.find(CombatOrdinal(s,*e,YR_TYPE_WARHEAD,e->data.scene.frame));
        if (it==s.rings.end()) return YR_B_PASS;
        out->value=it->second;
        return YR_B_SET;
    }
    if (e->stage==YR_B_AIR_DRAW && e->kind==2 && s.draw && s.lighting.bound &&
        (e->data.scene.flags&2)) {
        const auto& d=e->data.scene;
        using A=PhobosClient::Altitude;
        const auto kind=e->actor.kind==YR_TECHNO_AIRCRAFT ? A::Kind::Aircraft :
            (e->actor.kind==YR_TECHNO_UNIT || e->actor.kind==YR_TECHNO_INFANTRY) ?
                A::Kind::Jumpjet : A::Kind::Unknown;
        if (s.lighting.altitude.calculate(kind,d.brightness,d.resource,d.frame,d.facing,d.palette,out->value))
            return YR_B_SET;
        return YR_B_PASS;
    }
    if (e->stage==YR_B_AIR_DRAW && (e->kind==3 || e->kind==4) && s.draw &&
        e->actor.kind==YR_TECHNO_UNIT && e->actor.registration && e->actor.generation &&
        e->instance==e->actor.id) {
        const auto& d=e->data.scene;
        const auto it=s.gather.find(e->type_index);
        if (it==s.gather.end() || unsigned(d.resource)>=4 || unsigned(d.facing)>=8 ||
            d.frame/15!=d.facing || d.frame<0) return YR_B_PASS;
        const auto& slot=it->second[d.resource];
        // Old hosts only expose the phase modulo 15. Decline the image
        // itself if the direction clock cannot be recovered exactly.
        const bool clock=(d.flags&1)!=0;
        if (slot.anim<0 || (!clock && 15%slot.frames)) return YR_B_PASS;
        if (e->kind==3) out->value=slot.anim;
        else {
            const uint32_t phase=clock ? uint32_t(e->tick)+uint32_t(d.observer) : uint32_t(d.frame);
            const int frame=d.facing*slot.frames + int(phase%uint32_t(slot.frames));
            if (frame>=d.palette) return YR_B_PASS;
            out->value=frame;
        }
        return YR_B_SET;
    }
    if (e->stage==YR_B_AIR_DRAW && e->kind==YR_B_AIR_POD_IMAGE && s.draw &&
        e->actor.kind==YR_TECHNO_INFANTRY && e->data.scene.type_name) {
        const auto it=s.pods.find(e->data.scene.type_name);
        if (it==s.pods.end() || !*it->second.image) return YR_B_PASS;
        out->value=1;
        out->shape_file=it->second.image;
        return YR_B_SET;
    }
    if (e->stage==YR_B_AIR_DRAW && e->kind==YR_B_AIR_TARGET_TINT && s.draw &&
        unsigned(e->actor.kind)<=YR_TECHNO_BUILDING) {
        const auto it=s.strikeTypes.find(uint64_t(e->type_index)*4+e->actor.kind);
        if (it==s.strikeTypes.end() || it->second.tint<0) return YR_B_PASS;
        out->value=it->second.tint;
        return YR_B_SET;
    }
    if (e->stage==YR_B_AIR_DRAW && e->kind==5 && s.draw && s.strikeReady &&
        unsigned(e->actor.kind)<=YR_TECHNO_BUILDING) {
        const auto it=s.strikeTypes.find(uint64_t(e->type_index)*4+e->actor.kind);
        const int rgb=it!=s.strikeTypes.end() && it->second.color>=0 ? it->second.color : s.lineDefault;
        if (rgb<0) return YR_B_PASS;
        out->value=rgb;
        return YR_B_SET;
    }
    // AirArt::Query and RocketPhase supply the live aircraft ID. Edge
    // and spawn queries are type-only and can precede object creation.
    if ((e->stage==YR_B_ROCKET || (e->stage==YR_B_ATTACHED_ART && e->kind==1) ||
        (e->stage==YR_B_AIR_DRAW && e->kind==1)) &&
        (!e->actor.registration || !e->actor.generation || e->actor.id<=0 ||
         e->instance!=e->actor.id || (e->owner.generation && e->owner.generation!=e->actor.generation)))
        return YR_B_PASS;
    const auto it=s.flight.find(e->type_index);
    if (it==s.flight.end()) return YR_B_PASS;
    const auto& p=it->second;
    if (e->stage==YR_B_ROCKET && s.rocket && e->actor.kind==YR_TECHNO_AIRCRAFT) {
        // Mix jumps to the raise path only for an affirmative override.
        // A native cruise missile still raises without the extension key.
        if (e->kind==0 && p.cruise) out->value=1;
        else if ((e->kind==1 || e->kind==6) && p.interval>=0) out->value=p.interval;
        else return YR_B_PASS;
        return YR_B_SET;
    }
    if (e->stage==YR_B_ATTACHED_ART && e->kind==1 && s.art && *p.landing &&
        e->actor.kind==YR_TECHNO_AIRCRAFT && e->actor.generation) {
        int id=-1;
        if (_stricmp(p.landing,"<none>") && _stricmp(p.landing,"none")) {
            if (!s.ops || !s.ops->asset) return YR_B_PASS;
            id=s.ops->asset(e->actor.generation,YR_TYPE_ANIM,p.landing,-1);
            if (id<0) return YR_B_PASS;
        }
        out->value=id;
        return YR_B_SET;
    }
    if (e->stage==YR_B_AIR_DRAW && s.draw && e->kind==1 &&
        e->actor.kind==YR_TECHNO_AIRCRAFT) {
        if (p.noWobble==1) out->value=0;
        else {
            // Dropships normally draw at zero. A supporting host supplies
            // this frame's native sample. Older hosts and normal planes pass.
            const auto& scene=e->data.scene;
            if (p.noWobble!=0 || scene.resource!=1 || scene.frame< -1 || scene.frame>2)
                return YR_B_PASS;
            out->value=scene.frame;
        }
        return YR_B_SET;
    }
    if (e->stage==YR_B_AIR_EDGE && s.edge && unsigned(e->kind)<2) {
        const int selected=e->kind ? p.retreat : p.spawn;
        if (!selected || (selected==YR_B_EDGE_CLOSEST && (e->position.x<0 || e->position.y<0)))
            return YR_B_PASS;
        // AircraftExt::PickEdgeCellForPlane. The host performs one edge
        // roll or the two independent [-5,+5] coordinate draws.
        out->value=selected;
        out->dx=selected==YR_B_EDGE_CLOSEST ? 5 : 0;
        return YR_B_SET;
    }
    if (e->stage==YR_B_AIR_SPAWN && s.spawn && (p.altitude>0 || p.distance!=INT_MIN)) {
        const int height=p.altitude>0 ? p.altitude : e->data.air_spawn.flight_level;
        if (height<1 || height>32767) return YR_B_PASS;
        out->value=YR_B_SPAWN_HEIGHT|YR_B_SPAWN_FACE;
        out->dy=height;
        if (p.distance!=INT_MIN) {out->dx=p.distance;out->value|=YR_B_SPAWN_DISTANCE;}
        return YR_B_SET;
    }
    return YR_B_PASS;
}
