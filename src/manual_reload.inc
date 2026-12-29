// SPDX-License-Identifier: GPL-3.0-or-later
namespace Manual {
using Input=ModuleInput;
void Bind(State& s,const Rules& c,const Rules& general,int kind,int index) noexcept {
    auto& m=s.manual;
    if (kind==YR_TECHNO_INFANTRY) {
        if (m.fix<0) m.fix=general.flag("InTransportInfantryAmmoFix",0);
        if (m.fix && !c.flag("ReloadInTransport",general.flag("ReloadInTransport",0))) try {m.seated.insert(index);} catch (...) {}
        else m.seated.erase(index);
    }
    const auto key=uint64_t(index)*4+kind;
    m.types.erase(key);
    if (!(s.commands.routes.enabled&Input::Bit(Input::ManualReload)) || !c.flag("CanManualReload",0)) return;
    State::ManualAmmo::Rule rule{};
    rule.full=c.flag("CanManualReload.WhenFull",0)!=0;
    rule.reset=c.flag("CanManualReload.ResetROF",1)!=0;
    rule.threshold=c.number("CanManualReload.DetonateConsume",0,INT_MIN,INT_MAX);
    const auto status=c.text("CanManualReload.DetonateWarhead",rule.warhead);
    if (status==Result::Invalid) return;
    if (!_stricmp(rule.warhead,"<none>") || !_stricmp(rule.warhead,"none")) rule.warhead[0]=0;
    try {m.types.emplace(key,rule);} catch (...) {}
}
Input::Command Key(void* user,const YR_SyncInputV1& in) noexcept {
    if (!user || !in.key || (in.key&in.modifiers) || !local.reload ||
        (in.key|in.modifiers)!=local.reload || local.reload==local.one ||
        local.reload==local.five || local.reload==local.idle || local.reload==local.captured ||
        static_cast<State*>(user)->manual.types.empty()) return Input::None;
    return Input::ManualReload;
}
void Execute(void* user,uint64_t token,Input::Command command,const YR_SyncNoticeV1& n) noexcept {
    if (!user || !token || command!=Input::ManualReload || n.base.struct_size<sizeof(n) ||
        n.base.event!=command || n.base.size || unsigned(n.source_slot)>=32 || n.source_id<=0 ||
        !n.selected.registration || !n.selected.generation || n.selected.id<=0 ||
        unsigned(n.selected.kind)>YR_TECHNO_BUILDING) return;
    const auto& m=static_cast<const State*>(user)->manual;
    const auto* ops=m.ops;
    if (m.types.empty() || !ops || ops->struct_size<offsetof(YR_BOperationsV1,set_ammo)+sizeof(ops->set_ammo) ||
        !ops->magazine || !ops->set_ammo) return;
    const auto sample=[&](YR_BMagazineV1& a) {
        return ops->magazine(token,&n.selected,&a)==YR_SIM_SAMPLED && a.struct_size>=sizeof(a) &&
            a.actor.id==n.selected.id && a.actor.kind==n.selected.kind &&
            a.actor.registration==n.selected.registration && a.actor.generation==n.selected.generation &&
            a.owner.generation==n.selected.generation && a.owner.id==n.source_id && a.owner.slot==n.source_slot &&
            a.tick==n.base.frame && a.type_index>=0 && a.rounds>0 && a.rounds<=a.capacity && !a.disabled && !a.berserk;
    };
    YR_BMagazineV1 now{sizeof(now)};
    if (!sample(now)) return;
    const auto it=m.types.find(uint64_t(now.type_index)*4+now.actor.kind);
    if (it==m.types.end() || (!it->second.full && now.rounds==now.capacity)) return;
    const auto rule=it->second;
    if (*rule.warhead && now.rounds>=rule.threshold) {
        if (ops->struct_size<offsetof(YR_BOperationsV1,detonate)+sizeof(ops->detonate) ||
            !m.explosion || !ops->detonate || !ops->asset) return;
        const auto g=now.actor.generation;
        const int wh=ops->asset(g,YR_TYPE_WARHEAD,rule.warhead,-1);
        const int bullet=ops->asset(g,YR_TYPE_BULLET,"<none>",-1);
        if (wh<0 || bullet<0) return;
        YR_BPayloadV1 p{sizeof(p),YR_B_SPLASH};
        p.source=now.actor;p.owner=now.owner;p.position=now.position;
        p.index=wh;p.damage=now.rounds;
        if (ops->detonate(token,&p,bullet,1)!=YR_SIM_SAMPLED) return;
        // A nested detonation may retire, convert, capture or rearm the actor.
        YR_BMagazineV1 after{sizeof(after)};
        if (!sample(after) || after.type_index!=now.type_index || after.capacity!=now.capacity ||
            after.rounds!=now.rounds || after.rearm!=now.rearm || after.reload!=now.reload) return;
        now=after;
    }
    const uint32_t flags=(rule.reset ? YR_B_RESET_REARM:0) |
        (now.actor.kind==YR_TECHNO_AIRCRAFT ? 0:YR_B_START_RELOAD);
    ops->set_ammo(token,&now,0,flags);
}
Input::Routes Routes(State& s,const YR_ServicesV1* registry) noexcept {
    constexpr auto prefix=offsetof(YR_BOperationsV1,set_ammo)+sizeof(YR_BOperationsV1::set_ammo);
    const auto* api=YRpp::FindV1<YR_BOperationsV1>(registry,YR_B_OPERATIONS_SERVICE,prefix);
    if (!api || !api->magazine || !api->set_ammo) return {};
    s.manual.ops=api;
    s.manual.explosion=YRpp::FindV1<YR_BOperationsV1>(registry,YR_B_OPERATIONS_SERVICE,
        offsetof(YR_BOperationsV1,detonate)+sizeof(api->detonate))==api && api->detonate && api->asset;
    return {Input::Bit(Input::ManualReload),Key,Execute};
}
}
