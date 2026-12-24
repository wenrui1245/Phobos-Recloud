// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Hooks.Misc and Hooks.Jumpjet. Host owns locomotion, turret locks,
// deployment restrictions and the distinction between fire and rearm.
namespace TurnTarget {
using Policy=State::TurnTarget;
void Defaults(Policy& p,const Rules& g) {
    p.omni.clear();p.overrides.clear();
    p.body=g.flag("OmniFire.TurnToTarget",0)!=0;
    p.tracking=g.flag("NoTurret.TrackTarget",0)!=0;
    p.expand=g.flag("ExpandTurretRotation",0)!=0;
}
void Weapon(Policy& p,const Rules& w,int index) {
    if(!w.flag("OmniFire",0)) return;
    p.omni.insert(index);
    const bool body=w.flag("OmniFire.TurnToTarget",p.body)!=0;
    if(body!=p.body) p.overrides.emplace_back(index,body);
}
void Bind(State& s,const Rules& c,int index) noexcept {
    auto& p=s.turnTarget;
    p.units.erase(index);
    if(!s.runs.ready) return;
    const bool track=c.flag("NoTurret.TrackTarget",p.tracking)!=0;
    if(track && s.rotation) {
        try {p.units.insert(index);} catch(...) {return;}
    }
    if(p.omni.empty() || !s.api || s.api->struct_size<offsetof(YR_ActionsV1,omni_aim)+sizeof(s.api->omni_aim) ||
        !s.api->omni_aim) return;
    const uint32_t flags=YR_OMNI_BODY|(track ? YR_OMNI_REARM : 0)|(p.expand ? YR_OMNI_TURRET : 0);
    // The API binds one unit type at a time. Write only exceptions in
    // catalog order, then the default. Never walk weapons in the fire loop.
    for(const auto& [weapon,on]:p.overrides)
        if(s.api->omni_aim(weapon,on ? flags : 0)!=1) return;
    if(p.body) s.api->omni_aim(-1,flags);
}
int Rearm(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) {
    const auto& p=s.turnTarget;
    const auto& d=e.data.scene;
    if(!s.runs.ready || e.current || e.original || e.instance!=e.actor.id ||
        (d.flags&7)!=1 || d.layer<0 || !p.units.contains(e.type_index)) return YR_B_PASS;
    // For OmniFire the host uses omni_aim, including per-weapon opt-out.
    // Query the selected slot, not CurrentWeaponNumber, after promotion.
    if(!p.omni.empty()) {
        YR_BActorV1 a{sizeof(a)};
        if(!s.ops || !s.ops->actor || s.ops->actor(&e.actor,d.layer,&a)!=1 ||
            a.struct_size<sizeof(a) || a.strength<=0 || a.weapon<0) return YR_B_PASS;
        const int id=CombatOrdinal(s,e,YR_TYPE_WEAPON,a.weapon);
        if(id<0 || p.omni.contains(id)) return YR_B_PASS;
    }
    out.value=1;
    return YR_B_SET;
}
}
