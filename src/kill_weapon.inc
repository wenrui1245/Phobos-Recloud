// SPDX-License-Identifier: GPL-3.0-or-later
// Death credit precedes the after-kill trigger. A dead object is not a
// readable Techno. Keep its copied facts until the matching dispatch only.
void BindKillWeapons(HitOrders& h,const Rules& c,int id) {
    if (!h.killed) return;
    auto bind=[&](const char* key,const char* targets,const char* houses,
                  const char* oldTargets,const char* oldHouses,HitOrders::Shot& shot) {
        // WarheadTypeExt reads deprecated aliases first, then the current spelling.
        char current[96]{};
        if (c.text(targets,current)==Result::Missing) targets=oldTargets;
        if (c.text(houses,current)==Result::Missing) houses=oldHouses;
        char name[96]{};
        if (c.text(key,name)!=Result::Applied || !_stricmp(name,"none") || !_stricmp(name,"<none>") ||
            !PhobosCargo::Houses(c,houses,shot.houses)) return;
        const auto result=ImpactOverride(c,targets,shot.kinds,[](unsigned& bits,std::string_view text,unsigned) {
            const auto token=Fold(text);
            if (token=="ALL") bits=15;
            else if (token=="UNITS") bits|=1<<YR_TECHNO_UNIT;
            else if (token=="AIRCRAFT") bits|=1<<YR_TECHNO_AIRCRAFT;
            else if (token=="INFANTRY") bits|=1<<YR_TECHNO_INFANTRY;
            else if (token=="BUILDINGS") bits|=1<<YR_TECHNO_BUILDING;
            else if (token!="NONE") return false;
            return true;
        });
        if (result==Result::Invalid) return;
        if (result==Result::Missing) shot.kinds=15;
        const int damage=Rules{c.ini,name}.number("Damage",INT_MIN,INT_MIN+1,INT_MAX);
        if (damage==INT_MIN) return;
        shot.name=Fold(name);shot.damage=damage;
    };
    HitOrders::Pair pair;
    bind("KillWeapon","KillWeapon.AffectsTarget","KillWeapon.AffectsHouse",
         "KillWeapon.Affects","KillWeapon.AffectsHouses",pair.atVictim);
    bind("KillWeapon.OnFirer","KillWeapon.OnFirer.AffectsTarget","KillWeapon.OnFirer.AffectsHouse",
         "KillWeapon.OnFirer.Affects","KillWeapon.OnFirer.AffectsHouses",pair.atSource);
    if (!pair.atVictim.name.empty() || !pair.atSource.name.empty()) h.pairs.emplace(id,std::move(pair));
}
void BindSuppression(HitOrders& h,const Rules& c,int kind,int index) {
    if (h.pairs.empty()) return;
    const auto key=uint64_t(index)*4+kind;
    h.suppression.erase(key);
    if (!c.flag("SuppressKillWeapons",0)) return;
    auto& blocked=h.suppression[key];
    if (ImpactOverride(c,"SuppressKillWeapons.Types",blocked,[](auto& names,std::string_view token,unsigned) {
        names.insert(Fold(token));return true;
    })!=Result::Applied) blocked.clear();
}
int32_t __cdecl RecordKill(void* user,const YR_BEventV1* event,YR_BReplyV1*) noexcept try {
    if (!user || !event || event->struct_size<sizeof(*event) || event->stage!=YR_B_KILL) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (s.revenge.enabled) Revenge::Observe(user,event,nullptr);
    auto& h=s.hitOrders;
    const auto& e=*event;
    const auto& k=e.data.kill;
    if (h.pairs.empty() || !e.target.generation || !e.target.registration || e.target.id<=0 ||
        unsigned(e.target.kind)>YR_TECHNO_BUILDING || k.capture || k.victim_type<0 ||
        k.victim.generation!=e.target.generation || k.victim.id<0 || k.victim.slot<0 || e.tick<0 ||
        (e.owner.generation && e.owner.generation!=e.target.generation)) return YR_B_PASS;
    if (h.frame!=e.tick || h.generation!=e.target.generation) {
        h.pending.clear();h.frame=e.tick;h.generation=e.target.generation;
    }
    h.pending.insert_or_assign(e.target.registration,HitOrders::Death{e.target.id,e.target.kind,k,e.owner});
    return YR_B_PASS;
} catch (...) {return YR_B_PASS;}
int KillOrders(State& s,const YR_BEventV1& e,YR_BReplyV1& reply,int id) {
    auto& h=s.hitOrders;
    if (h.pending.empty() || e.tick!=h.frame || h.generation!=e.target.generation || !e.target.registration ||
        (e.actor.registration && e.actor.generation!=h.generation) || !StraightPath::valid(e.position)) return YR_B_PASS;
    const auto found=h.pending.find(e.target.registration);
    if (found==h.pending.end()) return YR_B_PASS;
    const auto row=found->second;
    const auto& k=row.kill;
    const auto victim=e.data.trigger_plan.victim_owner;
    if (row.id!=e.target.id || row.kind!=e.target.kind || victim.id!=k.victim.id ||
        victim.slot!=k.victim.slot || victim.generation!=h.generation) return YR_B_PASS;
    h.pending.erase(found);
    auto plan=h.pairs.find(id);
    if (plan==h.pairs.end()) return YR_B_PASS;
    const auto blocked=h.suppression.find(uint64_t(k.victim_type)*4+row.kind);
    const bool owned=e.owner.generation!=0;
    if (owned && (e.owner.generation!=h.generation || e.owner.id<0 || e.owner.slot<0)) return YR_B_PASS;
    YR_BActorStateV1 actor{};
    auto& source=actor.launcher.base;
    source.struct_size=sizeof(actor);
    if (e.actor.registration && (!owned || !s.ops->actor || s.ops->actor(&e.actor,-1,&source)!=1 ||
        source.struct_size<sizeof(actor) || !actor.active || actor.limbo || actor.sinking || source.strength<=0 ||
        source.owner.id!=e.owner.id || source.owner.slot!=e.owner.slot || source.owner.generation!=h.generation ||
        !StraightPath::valid(source.position))) return YR_B_PASS;
    unsigned n=0;
    auto add=[&](const HitOrders::Shot& shot,bool onSource) {
        if (shot.name.empty() || (onSource && !e.actor.registration) || !(shot.kinds&(1u<<row.kind)) ||
            (blocked!=h.suppression.end() && (blocked->second.empty() || blocked->second.contains(shot.name)))) return;
        if (owned && shot.houses!=15) {
            const bool self=e.owner.id==victim.id;
            if (self) {
                if (!(shot.houses&1)) return;
            } else if (!(k.neutral && (shot.houses&8))) {
                if (row.owner.generation!=h.generation || row.owner.id!=e.owner.id || row.owner.slot!=e.owner.slot ||
                    unsigned(victim.slot)>=32 || !(shot.houses&((k.killer_allies&(1u<<victim.slot)) ? 2u:4u))) return;
            }
        }
        const int weapon=s.ops->asset(h.generation,YR_TYPE_WEAPON,shot.name.c_str(),-1);
        if (weapon<0) return;
        auto& a=h.actions[n++];
        a={sizeof(a),YR_B_FULL_WEAPON};a.index=weapon;a.damage=shot.damage;
        a.owner=owned ? e.owner : YR_BHouseV1{-2,-1,h.generation};
        if (e.actor.registration) a.source=e.actor;
        // Keep a dying recipient out of the host's live-target validator.
        if (onSource) a.target=e.actor;
        a.position=onSource ? source.position : e.position;
    };
    add(plan->second.atVictim,false);
    add(plan->second.atSource,true);
    if (!n) return YR_B_PASS;
    reply.count=n;reply.actions=h.actions.data();return YR_B_SET;
}
