// SPDX-License-Identifier: GPL-3.0-or-later
void BindCarrierDefense(CarrierHit& a,const Rules& c,int kind,int index) {
    const auto key=uint64_t(index)*4+kind;
    a.standard=Rules{c.ini,"CombatDamage"}.number("PenetratesTransport.Level",10,0,INT_MAX);
    CarrierHit::Protection p;
    p.level=c.number("PenetratesTransport.Level",a.standard,0,INT_MAX);
    p.pass=c.real("PenetratesTransport.PassThroughMultiplier",1.,0.,1.e6);
    p.fatal=c.real("PenetratesTransport.FatalRateMultiplier",1.,0.,1.e6);
    p.damage=c.real("PenetratesTransport.DamageMultiplier",1.,0.,1.e6);
    if (p.level!=a.standard || p.pass!=1. || p.fatal!=1. || p.damage!=1.) a.defense.insert_or_assign(key,p);
    else a.defense.erase(key);
}
void BindCarrierHit(State& s,const Rules& c,int id) {
    auto& h=s.carrierHit;
    if (h.jet) {
        YR_BJetV1 j{sizeof(j)};
        j.turn=c.number("JumpjetTurnRate",-1,0,255);
        j.speed=c.number("JumpjetSpeed",-1,0,32767);
        j.height=c.number("JumpjetHeight",-1,0,32767);
        j.deviation=c.number("JumpjetDeviation",-1,0,32767);
        j.no_wobbles=c.flag("JumpjetNoWobbles",-1);
        j.climb=float(c.real("JumpjetClimb",-1.,0.,32767.));
        j.crash=float(c.real("JumpjetCrash",-1.,0.,32767.));
        j.accel=float(c.real("JumpjetAccel",-1.,0.,32767.));
        j.wobbles=float(c.real("JumpjetWobbles",-1.,0.,32767.));
        if (j.turn>=0 || j.speed>=0 || j.height>=0 || j.deviation>=0 || j.no_wobbles>=0 ||
            j.climb>0 || j.crash>0 || j.accel>0 || j.wobbles>=0) h.jets.emplace(id,j);
    }
    CarrierHit::Attack a;
    auto& p=a.profile;
    p.level=c.number("PenetratesTransport.Level",0,1,INT_MAX);
    if (!h.seat || !p.level || !c.flag("ApplyPerTargetEffectsOnDetonate",
        Rules{c.ini,"CombatDamage"}.flag("ApplyPerTargetEffectsOnDetonate",1)) || !ReadAffect(c,a.filter)) return;
    p.pass=c.real("PenetratesTransport.PassThrough",1.,0.,1.e6);
    p.fatal=c.real("PenetratesTransport.FatalRate",0.,0.,1.e6);
    p.damage=c.real("PenetratesTransport.DamageMultiplier",1.,0.,1.e6);
    a.all=c.flag("PenetratesTransport.DamageAll",0)!=0;
    h.attacks.emplace(id,a);
}
int32_t __cdecl CarrierDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out)) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (!s.strikeReady || !s.ops || !s.ops->asset) return YR_B_PASS;
    auto& h=s.carrierHit;
    if (e->stage==YR_B_JET_PROFILE) {
        const auto& jet=e->data.jet;
        if (!e->actor.registration || !e->target.registration || !jet.defaults ||
            jet.defaults->struct_size<sizeof(YR_BJetV1) || h.jets.empty()) return YR_B_PASS;
        const auto it=h.jets.find(WarheadOrdinal(s,*e,jet.warhead_name));
        if (it==h.jets.end()) return YR_B_PASS;
        const auto& j=it->second;
        auto& r=h.reply;r=*jet.defaults;r.struct_size=sizeof(r);
        if (j.turn>=0) r.turn=j.turn;
        if (j.speed>=0) r.speed=j.speed;
        if (j.height>=0) r.height=j.height;
        if (j.deviation>=0) r.deviation=j.deviation;
        if (j.no_wobbles>=0) r.no_wobbles=j.no_wobbles;
        if (j.climb>0) r.climb=j.climb;
        if (j.crash>0) r.crash=j.crash;
        if (j.accel>0) r.accel=j.accel;
        if (j.wobbles>=0) r.wobbles=j.wobbles;
        out->jet=&r;out->value=1;return YR_B_SET;
    }
    if (e->stage!=YR_B_SEAT_HIT || e->kind!=YR_B_BEFORE_HIT || h.attacks.empty() ||
        e->instance<=0 || e->instance>65536 || !s.reader || !s.reader->read || !s.api ||
        s.api->struct_size<offsetof(YR_ActionsV1,read_seats)+sizeof(s.api->read_seats) || !s.api->read_seats) return YR_B_PASS;
    const auto& p=e->data.trigger_plan;
    if (!p.damage || p.warhead<0 || !e->target.registration) return YR_B_PASS;
    const int id=s.ops->asset(e->target.generation,YR_TYPE_WARHEAD,nullptr,p.warhead);
    const auto it=h.attacks.find(id);
    if (it==h.attacks.end()) return YR_B_PASS;
    const auto& attack=it->second.profile;
    YR_TechnoSnapshotV1 carrier{};
    if (s.reader->read(&e->target,YR_TECHNO_ANY_TYPE,&carrier)!=YR_TECHNO_OK || carrier.type_index<0) return YR_B_PASS;
    const auto defense=h.get(e->target,carrier.type_index);
    if (attack.level<=defense.level) return YR_B_PASS;
    const double chance=attack.pass*defense.pass,death=attack.fatal*defense.fatal;

    YR_BActorStateV1 live{};
    if (!AcceptEffect(s,*e,id,it->second.filter,p.victim_owner,live)) return YR_B_PASS;
    const bool all=it->second.all;
    if (e->current!=YR_B_SEAT_READY) {
        if (p.count || p.samples || e->current==YR_B_ROLLS_READY) return YR_B_PASS;
        out->value=YR_B_REQUEST_SEAT;out->selection=nullptr;out->count=0;
        out->vx=chance;out->vy=death;out->dx=all;return YR_B_STOP;
    }
    if (!p.samples || p.count!=2 || (p.samples[0]!=0. && p.samples[0]!=1.)) return YR_B_PASS;
    const bool fatal=p.samples[0]==1.;
    const double seat=p.samples[1];
    if ((fatal && !death) || (all ? seat!=-1. : !(seat>=0. && seat<e->instance && seat==int(seat)))) return YR_B_PASS;
    const double amount=fatal ? 0. : std::ceil(p.damage*attack.damage*defense.damage);
    if (!(amount>INT_MIN && amount<=INT_MAX)) return YR_B_PASS;
    const unsigned count=unsigned(e->instance);
    h.manifest.resize(count);h.selection.resize(count);
    uint32_t n=0;
    if (s.api->read_seats(&e->target,h.manifest.data(),count,&n)!=1 || n!=count) return YR_B_PASS;
    // The ABI requires one aligned entry for each seat, even protected ones.
    for (unsigned i=0;i<count;++i) {
        const auto& row=h.manifest[i];
        if (!row.member.registration || row.member.generation!=e->target.generation || row.type_index<0) return YR_B_PASS;
        h.selection[i]=(all || i==seat) && attack.level>h.get(row.member,row.type_index).level ? row.member : YR_TechnoRefV1{};
    }
    out->selection=h.selection.data();out->count=n;out->dx=int(amount);out->dy=all ? 0 : int(seat)+1;
    out->value=fatal ? YR_B_SEAT_FATAL : YR_B_SEAT_DAMAGE;return YR_B_SET;
} catch (...) {return YR_B_PASS;}
