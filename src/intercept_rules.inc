// SPDX-License-Identifier: GPL-3.0-or-later
void BindInterceptor(State& s,const Rules& c,int kind,int index) {
    const auto key=uint64_t(index)*4+kind;
    auto& units=s.intercepts.units;
    units.erase(key);
    char name[128]{};
    if (!c.flag("Interceptor",0) || c.text("Interceptor.WeaponOverride",name)==Result::Invalid) return;
    units.emplace(key,InterceptRules::Source{c.flag("Interceptor.DeleteOnIntercept",-1),
        c.flag("Interceptor.KeepIntact",0)!=0,c.flag("Interceptor.WeaponReplaceProjectile",0)!=0,
        c.flag("Interceptor.WeaponCumulativeDamage",0)!=0,name});
}
void BindIncoming(State& s,const Rules& c,int ordinal) {
    if (!c.flag("Interceptable",Rules{c.ini,"CombatDamage"}.flag("ProjectileInterceptable",0))) return;
    char name[128]{},armor[96]{};
    if (c.text("Armor",armor)==Result::Invalid || c.text("Interceptable.WeaponOverride",name)==Result::Invalid) return;
    s.intercepts.incoming.emplace(ordinal,InterceptRules::Incoming{
        c.flag("Interceptable.DeleteOnIntercept",0)!=0,*armor!=0,name});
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
        !v.incoming || !v.strike || v.projectile<0 || !std::isfinite(v.spread) || v.spread<0.) return YR_B_PASS;
    const double distance=StraightPath::squared(e->position,v.position);
    if (v.spread>0. ? distance>65536.*v.spread*v.spread : !v.invisible && distance>1024.) return YR_B_PASS;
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
    const auto& incoming=type->second;
    const auto& weapon=rule.weapon.empty() ? incoming.weapon:rule.weapon;
    // Zero is the old host contract or an immune round. Do not guess an
    // armored kill or rearm the payload without an authoritative result.
    if (e->original>=0 && (incoming.armored || !weapon.empty())) return YR_B_PASS;
    const bool finish=!rule.keep && (!incoming.armored || ~e->original==0);
    if (finish && !s.flights.intercept(ref,rule.erase<0 ? incoming.erase : rule.erase!=0)) return YR_B_PASS;
    out->value=YR_B_INTERCEPT_CLAIM;
    if (e->original<0) out->count=YR_B_INTERCEPT_TRACK | (finish ? YR_B_INTERCEPT_FINISH:0);
    // A successful nonlethal hit also replaces the weapon in Mix. Resolve
    // the ID after all rule sections have been installed (forward reference).
    if (!weapon.empty()) {
        const auto index=s.ops->asset(v.generation,YR_TYPE_WEAPON,weapon.c_str(),-1);
        if (index>=0) {
            out->dx=index;
            out->value=rule.replace ? YR_B_INTERCEPT_REPLACE:YR_B_INTERCEPT_REARM;
            out->count|=YR_B_INTERCEPT_DAMAGE | (rule.cumulative ? YR_B_INTERCEPT_ADD:0);
        }
    }
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
