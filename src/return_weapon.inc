// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Bullet/Hooks.DetonateLogics.cpp 624, Bullet/Body.cpp 714.
// Resolve only explicit, direct, terminal return weapons. A chained shot
// needs the parent multiplier persisted on the child, which SPAWN_SHOT
// cannot express. Decline those graphs including self and mutual loops.
void BindReturn(State& s,const Rules& bullet,int ordinal) {
    char name[128]{};
    if (!s.ordnance || bullet.text("ReturnWeapon",name)!=Result::Applied ||
        !_stricmp(name,"none") || !_stricmp(name,"<none>")) return;
    const Rules global{bullet.ini,"CombatDamage"};
    const bool apply=bullet.flag("ReturnWeapon.ApplyFirepowerMult",
        global.flag("ReturnWeapon.ApplyFirepowerMult",0))!=0;
    s.returns.emplace(ordinal,State::Return{name,bullet.section,0,0,apply});
}
// Always read the actual catalog spelling, even if the INI section
// lookup implementation is case-sensitive.
void ResolveReturn(State::Return& rule,const Rules& weapon,int index) {
    char child[128]{},next[128]{};
    if (weapon.text("Projectile",child)!=Result::Applied || !_stricmp(child,rule.parent.c_str())) return;
    const Rules projectile{weapon.ini,child};
    const auto link=projectile.text("ReturnWeapon",next);
    if (link==Result::Invalid || (link==Result::Applied &&
        _stricmp(next,"none") && _stricmp(next,"<none>"))) return;
    if (projectile.flag("Arcing",0)) {
        double gravity=3.;
        auto readGravity=[&](const char* section) {
            return YRpp::Ini::Read<80>(weapon.ini,section,"Gravity",YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view v) {return Text::ParseReal(v,gravity) &&
                    gravity>0. && gravity<=32767.;})!=Result::Invalid;
        };
        if (!readGravity("AudioVisual") || !readGravity(child)) return;
        rule.gravity=projectile.flag("Floater",0) ? gravity*.5 : gravity;
        rule.lobber=weapon.flag("Lobber",0)!=0;
    }
    int damage=weapon.number("Damage",INT_MIN,INT_MIN+1,INT_MAX);
    int speed=weapon.number("Speed",-1,0,32767);
    if (damage==INT_MIN || speed<0) return;
    rule.damage=damage;rule.speed=speed;rule.index=index;
}
// Mix Bullet/Hooks.cpp InitializeState. Snapshot at launch, before
// veterancy or buffs change. The native DamageMultiplier is independent.
int32_t __cdecl ReturnLife(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e) || e->kind!=YR_B_PROJECTILE ||
        e->instance<=0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (e->stage==YR_B_LOST) {
        // LoseTarget still supplies the old Techno. An empty FLIGHT ref is
        // ambiguous (cell, source-only, detaching), so never infer loss there.
        const auto& rules=s.projectiles;
        const auto gen=e->owner.generation;
        if (!s.chutesReady || !s.refs || !s.checkFlight || rules.endOnLoss.empty() ||
            !gen || !e->target.registration || e->target.id<=0 || e->target.generation!=gen ||
            unsigned(e->target.kind)>YR_TECHNO_BUILDING ||
            (e->actor.registration && e->actor.generation!=gen)) return YR_B_PASS;
        const int type=CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index);
        if (!rules.endOnLoss.contains(type)) return YR_B_PASS;
        YR_ObjectRefV1 ref{};
        if (s.refs->find(YR_REF_BULLET,e->instance,&ref)!=1 || ref.kind!=YR_REF_BULLET ||
            ref.id!=e->instance || !ref.registration || ref.generation!=gen) return YR_B_PASS;
        // Reuse the exact pending blast/delete actions. Never replace an
        // earlier interception or execute inside a native detach callback.
        const auto it=s.flights.shots.find(ref.id);
        if (it!=s.flights.shots.end() && (it->second.stamp==1 || it->second.stamp==2)) return YR_B_PASS;
        s.flights.intercept(ref,rules.silent.contains(type));
        return YR_B_PASS;
    }
    if (e->stage==YR_B_RETIRE) {
        if (s.launchRoll.id==e->instance) s.launchRoll={};
        if (!s.trails.active.empty()) s.trails.active.erase(PhobosTrails::Runtime::bullet|uint32_t(e->instance));
        s.motionArt.free.retire(e->instance);
        if (!s.flights.shots.empty()) s.flights.retire(e->instance);
        if (!s.returnState.shots.empty()) s.returnState.retire(e->instance);
        return YR_B_PASS;
    }
    if (e->stage==YR_B_CREATE && s.launchRoll.ticket.accepted && s.launchRoll.id==e->instance) {
        const auto p=s.launchRoll;
        s.launchRoll={};
        const auto& f=e->data.flight;
        YR_ObjectRefV1 ref{};
        if (s.refs && s.chutesReady && p.generation==e->owner.generation &&
            p.type==e->type_index && p.tick==e->tick &&
            p.vx==f.vx && p.vy==f.vy && p.vz==f.vz &&
            !StraightPath::squared(e->position,p.origin) &&
            !StraightPath::squared(f.destination,p.ticket.target) &&
            s.refs->find(YR_REF_BULLET,e->instance,&ref)==1 &&
            ref.id==e->instance && ref.generation==p.generation && s.ops) {
            const auto plan=s.straight.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
            if (plan!=s.straight.end()) StraightLead::startTurn(plan->second,*e,*s.ops,s.flights,ref,&p.ticket.middle);
        }
    }
    if (e->stage==YR_B_CREATE && s.refs && s.chutesReady && s.trailPath && s.ops && s.ops->actor &&
        !s.straight.empty()) {
        const auto it=s.straight.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        if (it!=s.straight.end() && it->second.turnLead && !it->second.scatter.needed() && StraightLead::mobile(*e)) {
            YR_ObjectRefV1 ref{};
            if (StraightLead::find(*e,*s.refs,ref)) StraightLead::startTurn(it->second,*e,*s.ops,s.flights,ref);
        }
        if (it!=s.straight.end() && (it->second.geometry() || it->second.confine ||
            (it->second.lead && StraightLead::mobile(*e))))
            StraightLead::start(*e,*s.refs,s.flights,&it->second,s.ops);
    }
    if (e->stage==YR_B_CREATE && s.refs && s.chutesReady && !s.virtualShots.empty()) {
        auto it=s.virtualShots.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        if (it!=s.virtualShots.end()) {
            YR_BReplyV1 ignored{sizeof(ignored)};
            it->second.begin(*e,ignored,*s.ops,s.flights,*s.refs,
                CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->data.flight.weapon),s.reader);
        }
    }
    if (e->stage==YR_B_CREATE && s.refs && s.chutesReady && !s.missiles.empty()) {
        auto it=s.missiles.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        if (it!=s.missiles.end()) {
            YR_BReplyV1 ignored{sizeof(ignored)};
            it->second.birth(*e,ignored,s.flights,*s.refs,*s.ops,s.bounce);
        }
    }
    if (e->stage==YR_B_CREATE && s.refs && s.chutesReady && !s.arcs.empty()) {
        auto it=s.arcs.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        if (it!=s.arcs.end()) {
            YR_BReplyV1 ignored{sizeof(ignored)};
            it->second.decide(*e,ignored,*s.ops,s.flights,s.refs,s.bounce);
        }
    }
    if (e->stage==YR_B_CREATE && s.refs && s.checkFlight && s.chutesReady && !s.projectiles.lifetimes.empty()) {
        const int type=CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index);
        YR_ObjectRefV1 ref{};
        if (s.projectiles.lifetimes.contains(type) && !s.virtualShots.contains(type) &&
            s.refs->find(YR_REF_BULLET,e->instance,&ref)==1 && ref.id==e->instance &&
            ref.generation==e->owner.generation && ref.kind==YR_REF_BULLET && ref.registration)
            s.flights.start(ref,e->tick);
    }
    if (e->stage!=YR_B_CREATE || !s.refs || !s.chutesReady || !s.runs.ready ||
        s.returns.empty() || !e->actor.registration || e->actor.generation!=e->owner.generation) return YR_B_PASS;
    auto rule=s.returns.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
    if (rule==s.returns.end() || !rule->second.apply || rule->second.index<0) return YR_B_PASS;
    YR_ObjectRefV1 ref{};
    if (s.refs->find(YR_REF_BULLET,e->instance,&ref)!=1 || ref.kind!=YR_REF_BULLET ||
        ref.id!=e->instance || !ref.registration || ref.generation!=e->actor.generation) return YR_B_PASS;
    YR_BLauncherV1 launcher{{sizeof(launcher)}};
    auto& base=launcher.base;
    if (s.ops && s.ops->actor && e->actor.id>0 &&
        s.ops->actor(&e->actor,-1,&base)==1 && base.struct_size>=sizeof(launcher) &&
        launcher.firepower>=0. && launcher.veteran>=0. &&
        base.owner.id==e->owner.id && base.owner.slot==e->owner.slot &&
        base.owner.generation==ref.generation && base.strength>0)
        s.returnState.put(ref,launcher.firepower*launcher.veteran);
    return YR_B_PASS;
} catch (...) {return YR_B_PASS;}
int32_t __cdecl ReturnShot(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_ORDNANCE || e->kind!=YR_B_IMPACT || e->instance<=0 ||
        !e->actor.registration || !e->actor.generation || e->owner.generation!=e->actor.generation)
        return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (!s.refs || !s.ops || !s.chutesReady || s.returns.empty()) return YR_B_PASS;
    const auto i=s.returns.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
    if (i==s.returns.end() || i->second.index<0 || !s.runs.ready) return YR_B_PASS;
    const auto& rule=i->second;
    YR_ObjectRefV1 ref{};
    if (s.refs->find(YR_REF_BULLET,e->instance,&ref)!=1 || ref.kind!=YR_REF_BULLET ||
        ref.id!=e->instance || !ref.registration || ref.generation!=e->actor.generation) return YR_B_PASS;
    double factor=1.;
    if (rule.apply) {
        auto saved=s.returnState.shots.find(ref.id);
        if (saved==s.returnState.shots.end() || saved->second.ref.registration!=ref.registration ||
            saved->second.ref.generation!=ref.generation) return YR_B_PASS;
        factor=saved->second.factor;
    }
    YR_BActorV1 actor{sizeof(actor)};
    if (!s.ops->actor || e->actor.id<=0 || s.ops->actor(&e->actor,-1,&actor)!=1 ||
        actor.struct_size<sizeof(actor) || actor.strength<=0 ||
        !StraightPath::valid(actor.position) || !StraightPath::valid(e->data.ordnance.previous) ||
        actor.owner.id!=e->owner.id || actor.owner.slot!=e->owner.slot ||
        actor.owner.generation!=e->owner.generation) return YR_B_PASS;
    const double damage=rule.damage*factor;
    if (!(damage>INT_MIN && damage<=INT_MAX)) return YR_B_PASS;
    auto& shot=s.returnPayload;
    shot={sizeof(shot),YR_B_SPAWN_SHOT};
    shot.source=shot.target=e->actor;shot.owner=e->owner;
    shot.index=rule.index;shot.damage=int(damage);
    // OrdnanceEvent passes the bullet location as previous, distinct
    // from the (possibly adjusted) detonation coordinate.
    shot.position=e->data.ordnance.previous;shot.destination=actor.position;
    const double dx=double(actor.position.x)-shot.position.x;
    const double dy=double(actor.position.y)-shot.position.y;
    const double dz=double(actor.position.z)-shot.position.z;
    if (rule.gravity) {
        // Mix BulletExt::SimulatedFiringUnlimbo, including the vertical no-solution case.
        const double flat=std::sqrt(dx*dx+dy*dy);
        const double scale=(rule.lobber || std::trunc(flat)<dz) ? .45 : dz>0. ? .68 : 1.;
        const double speed=scale*std::sqrt(flat*rule.gravity*1.2);
        if (flat<1.e-10 || speed<1.e-10) shot.vz=speed;
        else {
            const double mult=speed/flat;
            shot.vx=dx*mult;shot.vy=dy*mult;shot.vz=dz*mult+rule.gravity*flat/(2.*speed);
        }
        if (std::abs(shot.vx)>32767. || std::abs(shot.vy)>32767. || std::abs(shot.vz)>32767.) return YR_B_PASS;
    } else {
        const double len=std::sqrt(dx*dx+dy*dy+dz*dz);
        if (len>0.) {
            shot.vx=dx/len*rule.speed;shot.vy=dy/len*rule.speed;shot.vz=dz/len*rule.speed;
        }
    }
    out->count=1;out->actions=&shot;
    return YR_B_SET;
}
