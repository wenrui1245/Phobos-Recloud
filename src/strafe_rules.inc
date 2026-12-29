// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Aircraft/Hooks.cpp and WeaponType/Body.cpp. The host performs each
// burst, charges ammunition and changes target only after a successful shot.
constexpr uint32_t runFormat=0x314E5552; // RUN1
constexpr uint32_t cargoBytes=PhobosCargo::Runtime::bytes;
constexpr uint32_t scaleOffset=cargoBytes+Runs::bytes;
constexpr uint32_t tauntOffset=scaleOffset+PhobosScale::Runtime::bytes;
constexpr uint32_t returnOffset=tauntOffset+PhobosTaunt::Runtime::bytes;
constexpr uint32_t missileOffset=returnOffset+ReturnState::bytes;
constexpr uint32_t controlOffset=missileOffset+MissileBook::bytes;
constexpr uint32_t cadenceOffset=controlOffset+ControlBook::bytes;
constexpr uint32_t grindOffset=cadenceOffset+SuperCadence::bytes;
constexpr uint32_t jamOffset=grindOffset+GrindBook::bytes;
constexpr uint32_t weaponOffset=jamOffset+PhobosRadar::Clock::bytes;
constexpr uint32_t radiationOffset=weaponOffset+WeaponHistory::bytes;
constexpr uint32_t mealOffset=radiationOffset+Radiation::bytes;
constexpr uint32_t repairOffset=mealOffset+PhobosOre::Cooldowns::bytes;
constexpr uint32_t motionOffset=repairOffset+Repair::bytes;
constexpr uint32_t delayOffset=motionOffset+PhobosTrails::Animated::bytes;
constexpr uint32_t postHitOffset=delayOffset+DelayedFire::bytes;
constexpr uint32_t descentOffset=postHitOffset+PostHit::bytes;
constexpr uint32_t intervalOffset=descentOffset+State::Descent::bytes;
constexpr uint32_t freeTrailOffset=intervalOffset+ImpactInterval::bytes;
constexpr uint32_t blockBytes=freeTrailOffset+PhobosTrails::Animated::FreeBook::bytes;
static_assert(weaponOffset==1177296 && radiationOffset==1390296 && mealOffset==1406696);
static_assert(repairOffset==1472240 && motionOffset==1472376 && delayOffset==1668992);
static_assert(postHitOffset==1881992 && descentOffset==2013096);
static_assert(intervalOffset==2045872 && freeTrailOffset==2062264 && blockBytes==2090944);
static_assert(blockBytes<=YR_MODULE_STATE);

uint64_t RunWord(const Runs::Cursor& c) {
    uint64_t x=(uint64_t(c.actor.id)<<32)|uint32_t(c.weapon);
    x=(x^uint32_t(c.completed))*0x9e3779b185ebca87ull+uint32_t(c.mode);
    x=(x^(x>>29))*0x94d049bb133111ebull;
    return x^(x>>31);
}
void Forget(Runs& r,int id) {
    if (auto it=r.active.find(id);it!=r.active.end()) {
        r.digest^=RunWord(it->second);
        r.active.erase(it);
    }
}
void Remember(Runs& r,const Runs::Cursor& c) {
    auto [it,added]=r.active.try_emplace(c.actor.id,c);
    if (!added) {
        r.digest^=RunWord(it->second);
        it->second=c;
    }
    r.digest^=RunWord(c);
}
int SaveRuns(const State& s,uint8_t* data) {
    const auto& r=s.runs;
    const uint32_t count=uint32_t(r.active.size());
    std::memset(data,0,Runs::bytes);
    std::memcpy(data,&runFormat,4);
    std::memcpy(data+4,&count,4);
    data+=8;
    // Save only active aircraft in canonical ID order. Live handles never
    // enter the save, the digest or ordering comparisons.
    for (const auto& [id,c]:r.active) {
        Runs::Row row{{},c.weapon,c.mode,c.completed};
        if (s.cargo.modules->persist(&c.actor,&row.ref)!=1 || row.ref.id!=id ||
            row.ref.kind!=YR_TECHNO_AIRCRAFT) return 0;
        std::memcpy(data,&row,sizeof(row));data+=sizeof(row);
    }
    return 1;
}
int ReadRuns(const uint8_t* data,Runs* dst=nullptr,YR_RebindActorV1 bind=nullptr) noexcept try {
    uint32_t magic,count;
    std::memcpy(&magic,data,4);std::memcpy(&count,data+4,4);
    if (magic!=runFormat || count>Runs::limit) return 0;
    const auto end=data+Runs::bytes;
    data+=8;
    int previous=0;
    // Validate every saved row, including stale ordinals and duplicate IDs.
    // Restore uses the same checks and binds each saved identity once.
    for (uint32_t i=0;i<count;++i) {
        Runs::Row row{};
        std::memcpy(&row,data,sizeof(row));data+=sizeof(row);
        if (row.ref.kind!=YR_TECHNO_AIRCRAFT || row.ref.id<=previous || row.weapon<0 ||
            unsigned(row.mode)>2 || row.completed<=0 || row.completed>INT_MAX/2) return 0;
        previous=row.ref.id;
        if (!dst) continue;
        Runs::Cursor c{{},row.weapon,row.mode,row.completed};
        if (!bind || bind(row.ref,&c.actor)!=1 || c.actor.kind!=row.ref.kind ||
            c.actor.id!=previous || !c.actor.registration || !c.actor.generation) return 0;
        Remember(*dst,c);
    }
    while (data<end) if (*data++) return 0;
    return 1;
} catch (...) {return 0;}

void ConfigureRuns(State& s,const Rules& g) {
    auto& r=s.runs;
    if (r.ready || !s.api->catalog) return;
    const int count=s.api->catalog(YR_TYPE_WEAPON,-1,nullptr,0);
    if (count<0) return;
    if (s.radiation.emit) BindRadiation(s,g);
    if (s.icons || !s.returns.empty()) s.weapons.resize(count);
    const int update=Rules{g.ini,"AudioVisual"}.flag("FiringAnim.Update",0);
    if (s.endpoint) {
        const Rules av{g.ini,"AudioVisual"};
        auto& visual=s.visualScatter;
        visual.weapons.clear();
        const double low=av.real("VisualScatter.Min",-1.,0.,16.);
        const double high=av.real("VisualScatter.Max",-1.,0.,16.);
        visual.low=low<0. ? 8 : int(low*256.);
        visual.high=high<0. ? 32 : int(high*256.);
        if (visual.low>visual.high) {
            if (low<0.) visual.low=visual.high;
            else if (high<0.) visual.high=visual.low;
            else std::swap(visual.low,visual.high);
        }
    }
    s.followFire.clear();s.warpWeapons.clear();s.hitOrders.extras.clear();
    s.flights.virtualWeapons.clear();
    s.clocks.clear();s.defaultJitter={};
    s.shots.weapons.clear();s.delay.rules.clear();
    s.targeting={};
    if (r.policy) {
        s.targeting.player=g.flag("PlayerDestroyWalls",0)!=0;
        s.targeting.first=g.flag("EndAutoTargetingIfFindWalls",1)!=0;
        s.targeting.wallMode=g.number("AutoTargetWalls",1,INT_MIN,INT_MAX);
    }
    TurnTarget::Defaults(s.turnTarget,g);
    AttackRange::Defaults(s.attackRange,g);
    WeaponFilter::Defaults(s.weaponFilter,{g.ini,"CombatDamage"});
    if (s.timer) ReadJitter({g.ini,"CombatDamage"},s.defaultJitter);
    const auto generalBurst=g.flag("Strafing.SimulateBurst",0);
    const auto generalAmmo=g.flag("Strafing.UseAmmoPerShot",0);
    const auto generalCell=g.flag("Strafing.TargetCell",0);
    // One forward pass per binding generation. The ABI has no reverse
    // index for weapons declared outside a techno's own equipment.
    for (int i=0;i<count;++i) {
        char id[128]{};
        if (s.api->catalog(YR_TYPE_WEAPON,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
        if (!s.weapons.empty()) s.weapons[i]=id;
        if (s.warpBound) {
            auto [entry,added]=s.warpWeapons.try_emplace(id,i);
            if (!added) entry->second=-1;
        }
        if (auto p=s.returnNames.find(id);p!=s.returnNames.end()) p->second=p->second==-1 ? i : -2;
        const Rules w{g.ini,id};
        if (!s.virtualShots.empty()) {
            // Reuse this existing catalogue pass. Flight callbacks only index.
            s.flights.virtualWeapons.emplace(i,MissileBook::VirtualWeapon{
                int(w.real("Range",10.,0.,32767.)*256.),(std::max)(1,w.number("ROF",0,0,INT_MAX)-10)});
        }
        if (s.endpoint && s.visualScatter.high && w.flag("VisualScatter",0)) s.visualScatter.weapons.emplace(id);
        if (s.radiation.emit) FieldRules::bindWeapon(s.radiation,w,i);
        if (!s.postHit.weapons.empty()) {
            auto it=s.postHit.weapons.find(Fold(id));
            if (it!=s.postHit.weapons.end()) it->second=it->second==-1 ? i:-2;
        }
        WeaponEffect(s,w,i);
        ConfigureClock(s,w,i);
        TurnTarget::Weapon(s.turnTarget,w,i);
        AttackRange::BindWeapon(s.attackRange,w);
        Shots::Weapon(s,w,i);
        PreShot::Bind(s,w,i);
        WeaponFilter::Bind(s.weaponFilter,w,i);
        if (r.policy) BindTargetOptions(s.targeting,w,i);
        BindExtraWeapon(s.extras,w,i);
        BindExtraWarheads(s,w,i);
        if (s.projectiles.needPitch && w.flag("Lobber",0)) s.projectiles.lobbers.insert(i);
        if (w.flag("Anim.Update",update)) s.followFire.insert(i);
        if (s.structure) {
            int value=w.flag("AttackNoThreatBuildings",-1);
            if (value>=0) s.structures.weapon.emplace(i,value);
        }
        const int reset=w.flag("Abductor.ChangeOwner.ResetDriverKilled",-1);
        const int ignore=w.flag("Abductor.ChangeOwner.IgnoreDriverKilled",-1);
        if (reset>=0 || ignore>=0) s.abduct.insert_or_assign(i,(reset!=0 ? 1 : 0)|(ignore>0 ? 2 : 0));
        StrafePlan p;
        p.enabled=w.flag("Strafing",-1);
        p.shots=w.number("Strafing.Shots",-1,1,INT_MAX/2);
        p.delay=w.number("Strafing.EndDelay",-1,0,INT_MAX/2);
        if (w.flag("Strafing.SimulateBurst",generalBurst)) p.flags|=YR_B_RUN_ALTERNATE;
        if (w.flag("Strafing.UseAmmoPerShot",generalAmmo)) p.flags|=YR_B_RUN_SPEND;
        if (w.flag("Strafing.TargetCell",generalCell)) p.flags|=YR_B_RUN_CELL;
        if (p.enabled>=0 || p.custom()) r.plans.emplace(i,p);
        r.custom|=p.custom();
    }
    for (auto& [key,item]:s.returns) {
        const int i=s.returnNames.at(item.weapon);
        if (i>=0) ResolveReturn(item,Rules{g.ini,s.weapons[i].c_str()},i);
    }
    r.ready=true;
}
// WarheadType/Body.cpp:112. An explicit false can block healing,
// while an absent key must leave the native healing rule untouched.
int32_t __cdecl Protection(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_PROTECTION || (e->kind!=YR_B_IRON && e->kind!=YR_B_FORCE) ||
        unsigned(e->instance)>1 || !ValidHitTarget(*e) || e->type_index<0)
        return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.protection || !s.strikeReady || s.penetrate.empty() || !s.ops || !s.ops->asset) return YR_B_PASS;
    const auto it=s.penetrate.find(s.ops->asset(e->target.generation,YR_TYPE_WARHEAD,nullptr,e->type_index));
    if (it==s.penetrate.end()) return YR_B_PASS;
    const int mode=e->kind==YR_B_FORCE ? it->second.force : it->second.iron;
    if (mode<0 || (!mode && e->data.hit_policy.amount>=0)) return YR_B_PASS;
    out->value=mode ? 1:-1;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}

#include "warhead_policy.inc"

int32_t __cdecl Strafe(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        !e->actor.registration || !e->actor.generation ||
        e->actor.id<=0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& r=s.runs;
    if (e->stage==YR_B_ORDER_POLICY && r.policy &&
        (e->kind==YR_B_POLICY_FRIENDLY || e->kind==YR_B_POLICY_CURSOR)) {
        // FriendlyWeapon validated the actor -> target alliance and selected
        // this weapon. Do not choose it again or infer reciprocal allegiance.
        if (!r.ready || s.clocks.empty() || !s.ops || !s.ops->asset ||
            !e->target.registration || e->target.id<=0 || e->target.generation!=e->actor.generation ||
            (e->owner.generation && e->owner.generation!=e->actor.generation)) return YR_B_PASS;
        const auto it=s.clocks.find(CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->instance));
        if (it==s.clocks.end()) return YR_B_PASS;
        const int n=e->kind==YR_B_POLICY_CURSOR ? it->second.cursor : it->second.friendly;
        if (n<0) return YR_B_PASS;
        out->value=n;
        return YR_B_SET;
    }
    if (e->stage==YR_B_ORDER_POLICY && r.policy && r.ready &&
        (e->kind==YR_B_POLICY_WALL || e->kind==YR_B_POLICY_BELOW || e->kind==YR_B_POLICY_SCAN_BELOW))
        return TargetOption(s,*e,*out);
    if (e->stage==YR_B_ORDER_POLICY && r.policy && r.ready &&
        (e->kind==YR_B_POLICY_MIN_RANGE || e->kind==YR_B_POLICY_MAX_RANGE))
        return AttackRange::Keep(s,*e,*out);
    if(e->stage==YR_B_ORDER_POLICY && r.policy && s.guardScan.enhanced &&
        (e->kind==YR_B_POLICY_ESTIMATE || e->kind==YR_B_POLICY_DEPLETED || e->kind==YR_B_POLICY_SCORE ||
         e->kind==YR_B_POLICY_DROP || (e->kind==YR_B_POLICY_RESCAN && e->data.order_policy.context==YR_B_SCAN_PREDICTED)))
        return GuardScan::Estimate(s,*e,*out);
    if (e->stage==YR_B_ORDER_POLICY && r.policy && SearchDecision(s.search,*e,*out)) return YR_B_SET;
    if (e->stage==YR_B_ORDER_POLICY && r.policy && e->kind==YR_B_POLICY_HARVEST &&
        e->actor.kind==YR_TECHNO_UNIT && e->type_index>=0) {
        const auto it=s.mining.find(e->type_index);
        if (it==s.mining.end() || !it->second.guard) return YR_B_PASS;
        out->value=it->second.guard;
        return YR_B_SET;
    }
    if (e->stage==YR_B_ORDER_POLICY &&
        (e->kind==YR_B_POLICY_KEEP_LOCK || e->kind==YR_B_POLICY_CONTROLLED) &&
        (e->target.id<=0 || unsigned(e->target.kind)>YR_TECHNO_BUILDING ||
         e->target.id==e->actor.id)) return YR_B_PASS;
    if (e->stage==YR_B_ORDER_POLICY && r.policy && e->kind==YR_B_POLICY_KEEP_LOCK &&
        e->type_index>=0 && unsigned(e->actor.kind)<=YR_TECHNO_BUILDING &&
        e->target.registration && e->target.generation==e->actor.generation) {
        const auto it=s.warps.find(uint64_t(e->type_index)*4+e->actor.kind);
        if (it==s.warps.end() || !it->second.lock) return YR_B_PASS;
        out->value=1;return YR_B_SET;
    }
    if (e->stage==YR_B_ORDER_POLICY && r.policy && e->kind==YR_B_POLICY_PSYCHIC &&
        e->type_index>=0 && unsigned(e->actor.kind)<=YR_TECHNO_BUILDING &&
        s.undetectable.contains(uint64_t(e->type_index)*4+e->actor.kind)) {
        out->value=0;
        return YR_B_SET;
    }
    if (e->stage==YR_B_ORDER_POLICY && s.strikeReady && r.policy) {
        if (e->kind==YR_B_POLICY_CONTROLLED && s.controlled>=0 && e->target.registration &&
            e->target.generation==e->actor.generation && e->data.order_policy.controlled) {
            out->value=s.controlled;
            return YR_B_SET;
        }
        if (e->kind==YR_B_POLICY_BERZERK && s.fallSpeed && s.frenzyMission>=0) {
            out->value=s.frenzyMission;
            return YR_B_SET;
        }
    }
    if (e->actor.kind!=YR_TECHNO_AIRCRAFT) return YR_B_PASS;
    if (e->stage==YR_B_ORDER_POLICY && e->kind==YR_B_POLICY_STRAFE && r.policy) {
        const int ordinal=CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->instance);
        if (ordinal<0) return YR_B_PASS;
        const auto it=r.plans.find(ordinal);
        if (it!=r.plans.end() && it->second.enabled>=0) out->value=it->second.enabled;
        else if (const auto name=e->data.order_policy.projectile_name;
            name && r.trajectories.contains(name)) out->value=0;
        else return YR_B_PASS;
        return YR_B_SET;
    }
    if ((e->stage!=YR_B_AIR_RUN && e->stage!=YR_B_AIR_RUN_RESULT) ||
        !r.prepare || !r.result || !s.carrier || !s.ops || !s.ops->actor ||
        e->kind<YR_B_RUN_FIRST || e->kind>YR_B_RUN_DIRECTIONAL) return YR_B_PASS;
    if (!r.custom || (e->owner.generation && e->owner.generation!=e->actor.generation)) return YR_B_PASS;
    const int weapon=CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->type_index);
    const auto plan=r.plans.find(weapon);
    if (plan==r.plans.end() || !plan->second.custom()) return YR_B_PASS;
    const auto& p=plan->second;
    const auto& input=e->data.run;
    const bool spy=e->kind==YR_B_RUN_SPY_ENTER || e->kind==YR_B_RUN_SPY_EXIT;
    if (spy && p.shots<1) return YR_B_PASS;
    const int mode=spy ? 1 : e->kind==YR_B_RUN_DIRECTIONAL ? 2 : 0;
    const int total=p.shots<0 ? 5 : p.shots;
    const auto it=r.active.find(e->actor.id);
    int completed=0;
    if (it!=r.active.end()) {
        const auto& c=it->second;
        if (c.actor.registration!=e->actor.registration || c.actor.generation!=e->actor.generation)
            return YR_B_PASS;
        if (e->kind!=YR_B_RUN_FIRST && c.mode==mode && c.weapon==weapon)
            completed=c.completed;
    } else if (r.active.size()>=Runs::limit) return YR_B_PASS;
    if (e->kind==YR_B_RUN_NEXT && !completed) return YR_B_PASS;
    const auto flags=spy ? 0u : input.burst>1 ? p.flags&~uint32_t(YR_B_RUN_ALTERNATE) : p.flags;
    if (e->stage==YR_B_AIR_RUN) {
        if (!input.type_name || !r.watched.contains(input.type_name)) return YR_B_PASS;
        if (completed>=total) {
            if (!spy) return YR_B_PASS;
            out->value=2;
        } else {
            out->value=1;out->dx=completed+1;out->dy=total;out->count=flags;
            out->air_delay=spy ? -1 : p.delay;
        }
        return YR_B_SET;
    }
    // RESULT no longer carries borrowed names. Revalidate the aircraft
    // after firing, which may have synchronously destroyed the shooter.
    if (e->original!=1 || input.ordinal!=completed+1 || input.total!=total ||
        input.ordinal>total || input.flags!=flags) return YR_B_PASS;
    YR_BActorV1 facts{sizeof(facts)};
    if ((!spy && input.ordinal==total) || s.ops->actor(&e->actor,-1,&facts)!=1 ||
        facts.strength<=0 || facts.mission!=input.mission) Forget(r,e->actor.id);
    else Remember(r,{e->actor,weapon,mode,input.ordinal});
    return YR_B_PASS;
} catch (...) {return YR_B_PASS;}
