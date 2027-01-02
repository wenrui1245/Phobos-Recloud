// SPDX-License-Identifier: GPL-3.0-or-later
namespace Shots {
// Reuse the existing weapon catalog walk. Resolve runtime IDs with the
// host's generation-checked asset index only when actually needed.
void Weapon(State& s,const Rules& w,int index) {
    State::ShotActions::Weapon r;
    if (s.hitOrders.handler) {
        r.reset=w.flag("ResetGattlingValue",0)!=0;
        if (w.text("FeedbackWeapon",r.feedback)==Result::Applied &&
            _stricmp(r.feedback,"none") && _stricmp(r.feedback,"<none>")) {
            const Rules feedback{w.ini,r.feedback};
            r.transport=feedback.flag("FireInTransport",1)!=0;
            r.damage=feedback.number("Damage",0,-INT_MAX,INT_MAX);
        } else *r.feedback=0;
    }
    if (s.shots.damage && w.flag("AddtionalDamage.GattlingValue",0)) {
        r.extra=true;
        r.factor=w.real("AddtionalDamage.GattlingValue.Mult",1.,-DBL_MAX,DBL_MAX);
    }
    if (r.extra || r.reset || *r.feedback) s.shots.weapons.emplace(index,r);
}
const State::ShotActions::Weapon* Lookup(const State& s,const YR_BEventV1& e,int id) noexcept {
    if (!s.runs.ready || s.shots.weapons.empty() || id<0 || !e.actor.registration || e.actor.id<=0 ||
        !e.actor.generation || e.actor.generation!=e.owner.generation || unsigned(e.actor.kind)>YR_TECHNO_BUILDING ||
        e.owner.slot<0 || e.owner.id<0) return nullptr;
    const auto it=s.shots.weapons.find(CombatOrdinal(s,e,YR_TYPE_WEAPON,id));
    return it==s.shots.weapons.end() ? nullptr:&it->second;
}
int32_t __cdecl Damage(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_SHOT_DAMAGE || e->instance<0 || e->current==INT_MIN ||
        e->data.shot_damage.gattling!=1 || e->data.shot_damage.charge<=0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto* r=Lookup(s,*e,e->type_index);
    if (!s.shots.damage || !r || !r->extra) return YR_B_PASS;
    // Truncate the bonus before addition, never produce INT_MIN.
    const double extra=double(e->data.shot_damage.charge)*r->factor;
    if (!std::isfinite(extra)) return YR_B_PASS;
    const double value=e->current+std::trunc(extra);
    if (value>INT_MAX || value< -INT_MAX || value==e->current) return YR_B_PASS;
    out->value=int(value);
    return YR_B_SET;
}
bool Carrier(const State& s,const YR_BEventV1& e,YR_BPayloadV1& action) noexcept {
    if (!s.reader || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_link)+sizeof(s.reader->read_link) ||
        !s.reader->read_link || !s.ops->actor) return false;
    YR_ActorLinkV1 link{};
    if (s.reader->read_link(&e.actor,YR_LINK_TRANSPORTER,&link)!=YR_TECHNO_OK || link.present!=1 ||
        !link.ref.registration || link.ref.generation!=e.actor.generation || link.ref.id==e.actor.id ||
        link.ref.id<=0 || unsigned(link.ref.kind)>YR_TECHNO_BUILDING) return false;
    YR_BActorV1 carrier{sizeof(carrier)};
    if (s.ops->actor(&link.ref,-1,&carrier)!=1 || carrier.strength<=0) return false;
    action.target=link.ref;
    action.position=carrier.position;
    return true;
}
int After(State& s,const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
    if (!s.hitOrders.handler) return YR_B_PASS;
    const auto& p=e.data.trigger_plan;
    const auto* r=Lookup(s,e,p.weapon);
    if (!r) return YR_B_PASS;
    unsigned count=0;
    auto* actions=s.hitOrders.actions.data();
    if (r->reset) {
        auto& a=actions[count++];
        a={sizeof(a),YR_B_RESET_GATTLING};
        a.source=e.actor;a.owner=e.owner;
    }
    const bool seated=(p.flags&YR_B_FROM_TRANSPORT)!=0;
    if (*r->feedback && (!seated || r->transport)) {
        const int id=s.ops->asset(e.actor.generation,YR_TYPE_WEAPON,r->feedback,-1);
        if (id>=0) {
            auto& a=actions[count];
            a={sizeof(a),YR_B_FULL_WEAPON};
            a.source=e.actor;a.owner=e.owner;a.target=e.actor;a.position=e.position;
            a.index=id;a.damage=r->damage;
            if (!seated || Carrier(s,e,a)) ++count;
        }
    }
    if (!count) return YR_B_PASS;
    out.actions=actions;out.count=count;
    return YR_B_SET;
}
}
