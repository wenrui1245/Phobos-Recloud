// SPDX-License-Identifier: GPL-3.0-or-later
// VISUAL_ENDPOINT has no actor generation or live projectile. Use the
// borrowed weapon name only for this lookup, including in slot zero.
int32_t __cdecl ScatterEndpoint(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_VISUAL_ENDPOINT || e->kind<YR_B_END_LASER || e->kind>YR_B_END_BEAM ||
        e->type_index<0 || e->data.flight.weapon!=e->type_index || !e->data.flight.weapon_name) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& scatter=s.visualScatter;
    if (!s.runs.ready || scatter.weapons.empty() || !scatter.weapons.contains(e->data.flight.weapon_name))
        return YR_B_PASS;
    const int radius=scatter.low+int(scatter.next()%uint32_t(scatter.high-scatter.low+1));
    const double angle=double(scatter.next())*(6.283185307179586/4294967296.);
    out->value=1;
    out->dx=int(std::lround(std::cos(angle)*radius));
    out->dy=int(std::lround(std::sin(angle)*radius));
    return YR_B_SET;
}

// Included after CombatOrdinal. Scene() lacks an owner, so resolve the
// live projectile first. Heap IDs must not be treated as catalog indices.
int32_t __cdecl ProjectileDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->type_index<0 || e->instance<0 || (!e->instance && e->stage!=YR_B_AIM)) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    const auto& r=s.projectiles;
    if (!s.chutesReady || !s.ops || !s.ops->asset) return YR_B_PASS;
    // Mixing generations must not suppress a native detonation.
    if (e->stage==YR_B_TERMINAL) {
        if (e->kind!=YR_B_PROJECTILE || r.silent.empty() ||
            (e->owner.generation && e->actor.registration && e->owner.generation!=e->actor.generation) ||
            (e->target.registration && e->target.generation!=(e->owner.generation ? e->owner.generation : e->actor.generation)) ||
            !r.silent.contains(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index))) return YR_B_PASS;
        // TERMINAL uses its own skip code. EndFlight checks the live
        // registration before deletion; the DLL must not delete the shot.
        out->value=2;return YR_B_STOP;
    }
    // AIM uses a zero-based weapon slot. All projectile events use a live ID.
    const bool aiming=e->stage==YR_B_AIM;
    if (aiming || e->stage==YR_B_RAY || e->stage==YR_B_OBSTACLE) {
        if ((aiming && !r.needAim) || (e->stage==YR_B_RAY && !r.needRay)) return YR_B_PASS;
        const auto it=r.profiles.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        if (it==r.profiles.end()) return YR_B_PASS;
        const auto& p=it->second;
        constexpr int water=2, beach=6;
        if (e->stage==YR_B_OBSTACLE) {
            if (e->kind==YR_B_LEVEL_GROUND) {
                const int land=e->data.path.impact;
                if (!p.overrideLevel || e->original!=1 || e->current!=1 ||
                    unsigned(land)>=12 || e->target.registration) return YR_B_PASS;
                // A matching detonation keeps the native true result.
                // Veto only this ground check, never walls, cliffs or AA.
                if ((land==water || land==beach) ? p.water : p.land) return YR_B_PASS;
                out->value=0;return YR_B_STOP;
            }
            if (!p.invisible || e->kind!=YR_B_PROJECTILE) return YR_B_PASS;
            out->value=2;return YR_B_SET;
        }
        const bool blockLand=aiming ? p.aimLand : p.land;
        const bool blockWater=aiming ? p.aimWater : p.water;
        if ((!blockLand && !blockWater) || (e->kind!=0 && e->kind!=1) ||
            s.ops->struct_size<offsetof(YR_BOperationsV1,surface)+sizeof(s.ops->surface) || !s.ops->surface) return YR_B_PASS;
        const auto gen=e->owner.generation ? e->owner.generation : e->actor.generation;
        const auto a=e->position,b=e->data.flight.destination;
        if (a.x<0 || a.y<0 || b.x<0 || b.y<0) return YR_B_PASS;
        // Mix checks the moving round's current cell. Inviso spans the
        // whole path once, sampling the source but excluding the target.
        // AIM includes the exact destination, even for a same-cell check.
        // Its kind is check_range, independent of the projectile's speed.
        const int n=(aiming || e->kind) ? (std::max)(std::abs(a.x/256-b.x/256),std::abs(a.y/256-b.y/256)) : 1;
        if (n>32767) return YR_B_PASS;
        const int samples=n+int(aiming);
        for (int i=0;i<samples;++i) {
            const int fraction=i==n ? 1000000 : int((int64_t(i)*1000000+n-1)/n);
            // Use the same integer interpolation as ClipRay, including
            // reverse travel. Never hand back an untested adjacent cell.
            auto at=[fraction](int x,int y){return int(x+(int64_t(y)-x)*fraction/1000000);};
            YR_BPointV1 point{at(a.x,b.x),at(a.y,b.y),at(a.z,b.z)};
            YR_BSurfaceV1 tile{sizeof(tile)};
            if (s.ops->surface(gen,point,&tile)!=1 || tile.struct_size<sizeof(tile) || tile.land<0) return YR_B_PASS;
            // The host reports LandName ordinals. Rock (3) stays on land.
            // Use the same water/beach classification for RAY and AIM.
            if ((tile.water || tile.land==water || tile.land==beach) ? blockWater : blockLand) {
                if (aiming) {out->value=0;return YR_B_STOP;}
                out->value=fraction;return YR_B_SET;
            }
        }
        return YR_B_PASS;
    }
    if (e->stage==YR_B_INSTANT) {
        // Eligibility (including NUKE, impact flashes and PreAnim) belongs to the host.
        if (!r.immediate || e->data.combat.warhead<0) return YR_B_PASS;
        out->value=1;return YR_B_SET;
    }
    if (e->stage==YR_B_DISPERSION) {
        if (r.spreads.empty()) return YR_B_PASS;
        const auto it=r.spreads.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        return it!=r.spreads.end() && it->second.decide(*e,*out) ? YR_B_STOP : YR_B_PASS;
    }
    if (e->stage==YR_B_AIRBURST_FX) {
        if (e->kind<0 || e->data.flight.weapon<0 || e->data.flight.warhead<0) return YR_B_PASS;
        const int parent=CombatOrdinal(s,*e,YR_TYPE_BULLET,e->kind);
        if (parent<0) return YR_B_PASS;
        out->value=YR_B_FX_LASER|YR_B_FX_BOLT|YR_B_FX_RAD|YR_B_FX_SYSTEM;
        if (r.firingFx.contains(parent)) out->value|=YR_B_FX_MUZZLE|YR_B_FX_REPORT;
        return YR_B_STOP;
    }
    if (e->stage==YR_B_SECONDARY) {
        if (e->kind!=YR_B_AIRBURST_CHILD && e->kind!=YR_B_FRAGMENT_CHILD &&
            e->kind!=YR_B_DISPERSE_CHILD) return YR_B_PASS;
        const auto& f=e->data.flight;
        if (f.weapon<0 || f.warhead<0) return YR_B_PASS;
        int mask=YR_B_FX_LASER|YR_B_FX_BOLT|YR_B_FX_RAD|YR_B_FX_SYSTEM;
        // Mix fires both sets for DisperseWeapons, regardless of the
        // AirburstWeapon.UseFiringEffects setting on any other parent.
        if (e->kind==YR_B_DISPERSE_CHILD) mask|=YR_B_FX_MUZZLE|YR_B_FX_REPORT;
        if (e->kind==YR_B_AIRBURST_CHILD && f.weapon_name) {
            // A child can be shared. Without a parent key only unanimous
            // settings are safe. Never use the last launched parent.
            const auto it=s.childEffects.find(f.weapon_name);
            if (it!=s.childEffects.end() && it->second==1) mask|=YR_B_FX_MUZZLE|YR_B_FX_REPORT;
        }
        out->value=mask;return YR_B_SET;
    }
    if (e->stage==YR_B_SPLIT_TARGETS || e->stage==YR_B_FRAGMENT) {
        const auto it=r.profiles.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        if (e->stage==YR_B_SPLIT_TARGETS) {
            if (e->data.flight.weapon<0 || e->data.flight.warhead<0) return YR_B_PASS;
            if (e->kind==YR_B_SPLIT_CELLS) {
                if (it==r.profiles.end() || !it->second.airCells) return YR_B_PASS;
                out->count=YR_B_SPLIT_OPTIONS;
                out->value=it->second.airCells;
                return YR_B_SET;
            }
            if (e->kind==YR_B_SPLIT_FILTER) {
                if (!s.runs.ready || !s.weaponFilter.checkTarget || !WeaponFilter::Pair(*e)) return YR_B_PASS;
                const int weapon=CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->data.flight.weapon);
                const auto rule=s.weaponFilter.rules.find(weapon);
                if (rule==s.weaponFilter.rules.end() || !rule->second.filter ||
                    !WeaponFilter::Denied(s,*e,rule->second)) return YR_B_PASS;
                out->value=0;
                return YR_B_SET;
            }
            if (e->kind!=-1) return YR_B_PASS;
            out->value=it!=r.profiles.end() && it->second.weaponSplit ? 2 : 1;
            if (it!=r.profiles.end() && it->second.splitRadius>=0) {
                const auto& p=it->second;
                out->count=YR_B_SPLIT_OPTIONS | (p.cylindrical ? YR_B_SPLIT_CYLINDRICAL : 0) |
                    (p.repeat ? YR_B_SPLIT_REPEAT : 0);
                out->dx=p.splitRadius;
                out->dy=p.cellRange;
                out->vx=p.acceptSelf;
            }
            return YR_B_SET;
        }
        const auto& f=e->data.fragment;
        if (f.weapon<0 || f.warhead<0 || f.ordinal<0 || f.ordinal>=f.limit) return YR_B_PASS;
        const bool first=f.building && e->target.registration && e->target.registration==f.initial.registration &&
            e->target.generation==f.initial.generation && e->target.id==f.initial.id && e->target.kind==f.initial.kind;
        const bool invalid=it!=r.profiles.end() && it->second.weaponFragment &&
            (!f.legal || !std::isfinite(f.versus) || f.versus==0.);
        if (!first && !invalid) return YR_B_PASS;
        out->value=0;return YR_B_SET;
    }
    if (r.profiles.empty()) return YR_B_PASS;
    uint64_t generation=e->owner.generation;
    if (e->stage==YR_B_GRAVITY || e->stage==YR_B_RESOURCE || e->stage==YR_B_CLUSTER_RANGE ||
        e->stage==YR_B_SHRAPNEL || e->stage==YR_B_BEAM || e->stage==YR_B_VOXEL_PALETTE ||
        e->stage==YR_B_PROJECTILE_PALETTE) {
        if (e->kind!=YR_B_PROJECTILE) return YR_B_PASS;
        if (!generation) {
            YR_ObjectRefV1 ref{};
            if (!s.refs || !s.refs->find || s.refs->find(YR_REF_BULLET,e->instance,&ref)!=1 ||
                ref.kind!=YR_REF_BULLET || !ref.registration || ref.id!=e->instance) return YR_B_PASS;
            generation=ref.generation;
        }
    }
    if (!generation) return YR_B_PASS;
    const auto it=r.profiles.find(s.ops->asset(generation,YR_TYPE_BULLET,nullptr,e->type_index));
    if (it==r.profiles.end()) return YR_B_PASS;
    const auto& p=it->second;
    if (e->stage==YR_B_SHRAPNEL) {
        const bool spawn=e->current || (e->data.scene.layer<0 ? p.ground : p.building);
        out->value=(spawn ? YR_B_SHRAPNEL_EMIT : 0) |
            (p.ignoreHitBuildings ? YR_B_SHRAPNEL_UNIQUE : 0) |
            (p.weaponFragment ? YR_B_SHRAPNEL_WEAPON : 0);
        return YR_B_SET;
    }
    if (e->stage==YR_B_CLUSTER_RANGE && e->data.scene.frame>=0 && p.cluster>=0) {
        out->value=p.cluster;return YR_B_STOP;
    }
    if (e->stage==YR_B_BEAM && p.depth) out->value=p.depth;
    else if (e->stage==YR_B_PROJECTILE_PALETTE && p.anim) out->value=1;
    else if (e->stage==YR_B_VOXEL_PALETTE && p.firer && e->data.scene.palette>=0) out->value=e->data.scene.palette;
    else if (e->stage==YR_B_HOME && p.remember) out->value=1;
    else if (e->stage==YR_B_RESOURCE && p.altitude>=0) out->value=p.altitude;
    else if (e->stage==YR_B_GRAVITY && p.gravity!=INT_MIN) out->value=p.gravity;
    else if (e->stage==YR_B_PITCH && p.correctPitch && s.runs.ready) {
        const int weapon=CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->data.flight.weapon);
        const auto from=e->position,to=e->data.flight.destination;
        if (weapon<0 || !StraightPath::valid(from) || !StraightPath::valid(to)) return YR_B_PASS;
        const double x=to.x-from.x,y=to.y-from.y,z=to.z-from.z;
        const double flat=std::sqrt(x*x+y*y);
        const double k=r.lobbers.contains(weapon) || std::trunc(flat)<z ? .45 : z>0. ? .68 : 1.;
        const double speed=k*std::sqrt(flat*p.pitchGravity*1.2);
        if (flat<1.e-10 || speed<1.e-10) {
            out->vx=e->data.flight.vx;out->vy=e->data.flight.vy;out->vz=speed;
        } else {
            const double m=speed/flat;
            out->vx=x*m;out->vy=y*m;out->vz=z*m+p.pitchGravity*flat/(2.*speed);
        }
        if (!(std::abs(out->vx)<=32767. && std::abs(out->vy)<=32767. && std::abs(out->vz)<=32767.)) return YR_B_PASS;
        out->value=YR_B_VELOCITY;return YR_B_STOP;
    } else return YR_B_PASS;
    return YR_B_SET;
}
