// SPDX-License-Identifier: GPL-3.0-or-later
namespace Revenge {
void Bind(State& s,const Rules& c,int kind,int index) noexcept try {
    auto& b=s.revenge;
    if (!b.enabled) return;
    const auto key=uint64_t(index)*4+kind;
    b.types.erase(key);
    char name[96]{};
    if (c.text("RevengeWeapon",name)!=Result::Applied || !_stricmp(name,"none") || !_stricmp(name,"<none>")) return;
    State::Revenge::Rule rule;
    if (YRpp::Ini::Read<256>(c.ini,c.section,"RevengeWeapon.AffectsHouse",YR_INI_RULES,YR_INI_MAP,
        [&](auto text) {
            const int mask=Conversion::house(text);
            if (mask<0) return false;
            rule.mask=mask;
            return true;
        })==Result::Invalid || !rule.mask) return;
    rule.name=Fold(name);
    rule.damage=Rules{c.ini,name}.number("Damage",0,-INT_MAX,INT_MAX);
    b.types.emplace(key,std::move(rule));
} catch (...) {}
void Suppress(State& s,const Rules& wh,int index) {
    auto& b=s.revenge;
    if (!b.enabled) return;
    b.suppress.erase(index);
    if (!wh.flag("SuppressRevengeWeapons",0)) return;
    auto& blocked=b.suppress[index];
    // An empty mask means suppress all. Preserve a valid earlier list if
    // a malformed override follows it, never publish a partially parsed set.
    YRpp::Ini::Read<4096>(wh.ini,wh.section,"SuppressRevengeWeapons.Types",YR_INI_RULES,YR_INI_MAP,
        [&](auto text) {
            std::unordered_set<std::string> layer;
            for (;;) {
                char token[96]{};
                const auto split=text.find(',');
                if (!Text::ParseName(text.substr(0,split),token)) return false;
                layer.insert(Fold(token));
                if (split==text.npos) break;
                text.remove_prefix(split+1);
            }
            blocked.swap(layer);
            return true;
        });
}
bool Same(const YR_TechnoRefV1& a,const YR_TechnoRefV1& b) noexcept {
    return a.id==b.id && a.kind==b.kind && a.generation==b.generation && a.registration==b.registration;
}
bool Same(YR_BHouseV1 a,YR_BHouseV1 b) noexcept {
    return a.id==b.id && a.slot==b.slot && a.generation==b.generation;
}
// CreditDeath calls RegisterDestruction before CombatTrigger(AFTER_KILL).
// The native reader already rejects the defeated object. Pair these two
// notifications by complete identity, including nested deaths, for this
// synchronous settlement only. No active-object enumeration or saved refs.
int32_t __cdecl Observe(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e) || e->stage!=YR_B_KILL || e->instance<=0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& b=s.revenge;
    if (!b.enabled || b.types.empty()) return YR_B_PASS;
    b.pending.erase(e->instance);
    const auto& k=e->data.kill;
    if (k.capture || !e->actor.registration || e->actor.id<=0 || e->actor.id==e->instance ||
        !e->target.registration || e->target.id!=e->instance || !e->target.generation ||
        e->actor.generation!=e->target.generation || k.victim.generation!=e->target.generation ||
        e->owner.generation!=e->actor.generation || unsigned(e->target.kind)>YR_TECHNO_BUILDING ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING || unsigned(e->owner.slot)>=32 || e->owner.id<0 ||
        unsigned(k.victim.slot)>=32 || k.victim.id<0 || k.victim_type<0 || k.victim_type!=e->type_index) return YR_B_PASS;
    const auto it=b.types.find(uint64_t(k.victim_type)*4+e->target.kind);
    if (it==b.types.end()) return YR_B_PASS;
    const int relation=Same(k.victim,e->owner) ? 1:(k.victim_allies&(1u<<e->owner.slot)) ? 2:4;
    const int mask=it->second.mask;
    if (!(mask&relation)) {
        YR_OwnerInfoV1 owner{};
        if (!(mask&8) || !s.reader || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_owner)+sizeof(s.reader->read_owner) ||
            !s.reader->read_owner || s.reader->read_owner(&e->actor,&owner)!=YR_TECHNO_OK ||
            owner.slot!=e->owner.slot || owner.id!=e->owner.id || !(owner.flags&YR_OWNER_NEUTRAL_ID)) return YR_B_PASS;
    }
    b.pending.emplace(e->instance,State::Revenge::Pending{e->target,e->actor,k.victim,e->owner,k.victim_type,e->tick});
    return YR_B_PASS;
} catch (...) {return YR_B_PASS;}
int Fire(State& s,const YR_BEventV1& e,int wh,YR_BPayloadV1& action) noexcept {
    auto& b=s.revenge;
    if (!b.enabled || b.pending.empty() || !e.target.registration) return YR_B_PASS;
    const auto entry=b.pending.find(e.target.id);
    if (entry==b.pending.end() || !Same(entry->second.victim,e.target)) return YR_B_PASS;
    const auto row=entry->second;
    b.pending.erase(entry);
    const auto& p=e.data.trigger_plan;
    if (!s.strikeReady || e.tick!=row.tick || !Same(e.actor,row.killer) || !Same(e.owner,row.opponent) ||
        !Same(p.victim_owner,row.house) || !s.ops || !s.ops->actor || !s.ops->asset) return YR_B_PASS;
    const auto rule=b.types.find(uint64_t(row.type)*4+e.target.kind);
    if (rule==b.types.end()) return YR_B_PASS;
    const auto& r=rule->second;
    if (!b.suppress.empty() && p.warhead>=0) {
        if (wh<0) return YR_B_PASS;
        const auto blocked=b.suppress.find(wh);
        if (blocked!=b.suppress.end() && (blocked->second.empty() || blocked->second.contains(r.name))) return YR_B_PASS;
    }
    const int weapon=s.ops->asset(e.actor.generation,YR_TYPE_WEAPON,r.name.c_str(),-1);
    YR_BActorV1 a{sizeof(a)};
    if (weapon<0 || s.ops->actor(&e.actor,-1,&a)!=1 || a.strength<=0 || !Same(a.owner,e.owner)) return YR_B_PASS;
    // FULL_WEAPON explicitly allows a house without a live source.
    action={sizeof(action),YR_B_FULL_WEAPON};
    action.owner=row.house;action.target=e.actor;action.position=a.position;
    action.index=weapon;action.damage=r.damage;
    return YR_B_SET;
}
}
