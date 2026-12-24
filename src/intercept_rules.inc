// SPDX-License-Identifier: GPL-3.0-or-later
void BindInterceptor(State& s,const Rules& c,int kind,int index) {
    const auto key=uint64_t(index)*4+kind;
    auto& units=s.intercepts.units;
    units.erase(key);
    char name[128]{};
    if (!c.flag("Interceptor",0) || c.text("Interceptor.WeaponOverride",name)!=Result::Missing) return;
    units.emplace(key,InterceptRules::Source{c.flag("Interceptor.DeleteOnIntercept",-1),
        c.flag("Interceptor.KeepIntact",0)!=0});
}
void BindIncoming(State& s,const Rules& c,int ordinal) {
    if (!c.flag("Interceptable",Rules{c.ini,"CombatDamage"}.flag("ProjectileInterceptable",0))) return;
    char name[128]{};
    // Armor needs the exact versus and cumulative strength. Never treat
    // a shielded round or a replacement weapon as an unarmored kill.
    if (c.text("Armor",name)!=Result::Missing || c.text("Interceptable.WeaponOverride",name)!=Result::Missing) return;
    s.intercepts.incoming.emplace(ordinal,c.flag("Interceptable.DeleteOnIntercept",0)!=0);
}
int32_t __cdecl InterceptDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_INTERCEPT || !e->actor.registration || e->kind<=0 || e->instance<=0 ||
        e->kind==e->instance) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    const auto& h=s.intercepts;
    const auto& v=e->data.intercept;
    if (!s.chutesReady || !s.checkFlight || !s.refs || !s.reader || !s.reader->read || !s.ops || !s.ops->asset ||
        h.units.empty() || h.incoming.empty() || !v.generation || v.generation!=e->actor.generation ||
        !v.incoming || !v.strike || v.projectile<0 || v.spread!=0.) return YR_B_PASS;
    if (!v.invisible && StraightPath::squared(e->position,v.position)>1024.) return YR_B_PASS;
    const auto type=h.incoming.find(s.ops->asset(v.generation,YR_TYPE_BULLET,nullptr,v.projectile));
    if (type==h.incoming.end()) return YR_B_PASS;
    YR_TechnoSnapshotV1 a{};
    if (s.reader->read(&e->actor,YR_TECHNO_ANY_TYPE,&a)!=YR_TECHNO_OK || a.type_index<0) return YR_B_PASS;
    const auto source=h.units.find(uint64_t(a.type_index)*4+e->actor.kind);
    if (source==h.units.end()) return YR_B_PASS;
    YR_ObjectRefV1 ref{};
    if (s.refs->find(YR_REF_BULLET,e->kind,&ref)!=1 || ref.kind!=YR_REF_BULLET || ref.id!=e->kind ||
        ref.generation!=v.generation || !ref.registration) return YR_B_PASS;
    const auto& rule=source->second;
    if (!rule.keep && !s.flights.intercept(ref,rule.erase<0 ? type->second : rule.erase!=0)) return YR_B_PASS;
    out->value=YR_B_INTERCEPT_CLAIM;return YR_B_SET;
} catch (...) {return YR_B_PASS;}
