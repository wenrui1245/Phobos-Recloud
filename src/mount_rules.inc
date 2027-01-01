// SPDX-License-Identifier: GPL-3.0-or-later
namespace Mounts {
using Layout=State::Mounts::Layout;
bool Offset(int n) noexcept {return n>=-32767 && n<=32767;}
bool Geometry(const State& s,int index,const PhobosVisual::Art& art,Layout& r) {
    const auto& c=art.r;
    const auto integer=[&](const char* name,int& n) {
        return YRpp::Ini::Read<64>(c.ini,c.section,name,YR_INI_ART,YR_INI_ART,
            [&](auto v){return YRpp::Ini::Integer(v,n);})!=Result::Invalid;
    };
    int towers=0,barrels=0,main=0,over=-1;
    if (!integer("ExtraTurretCount",towers) || !integer("ExtraBarrelCount",barrels) ||
        !integer("BarrelOffset",main) || !Offset(main) || unsigned(towers)>254 ||
        unsigned(barrels)>254 || (towers+1)*(barrels+2)>256) return false;
    YRpp::Ini::Read<48>(c.ini,c.section,"BarrelOverTurret",YR_INI_ART,YR_INI_ART,
        [&](auto v){return Text::ParseBool(v,over);});
    if (!towers && !barrels && !main && over<0) return false;
    if (!art.flag("Voxel",false)) return false;
    YR_BPointV1 pivot{};
    if (towers) {
        const auto it=s.models.rows.find(uint64_t(index)*4+YR_TECHNO_UNIT);
        if (s.pivot && it!=s.models.rows.end() && it->second.offsetSet) pivot=it->second.offset;
        else if (!integer("TurretOffset",pivot.x) || !Offset(pivot.x)) return false;
    }
    // Rig::Draw and Rig::Muzzle already apply the main pivot. Translate
    // absolute additional turret positions to deltas exactly once at bind.
    r.offsets.resize(towers+1);
    r.lateral.resize(barrels+1);
    r.lateral[0]=main;
    char key[48]{};
    // Only the declared art keys, once per bind. Every entry can differ.
    for (int i=0;i<towers;++i) {
        std::snprintf(key,sizeof(key),"ExtraTurretOffset%d",i);
        std::array<int32_t,3> xyz{};
        const auto status=YRpp::Ini::Read<128>(c.ini,c.section,key,YR_INI_ART,YR_INI_ART,
            [&](auto v){return YRpp::Ini::Integers(v,xyz);});
        if (status==Result::Invalid || !Offset(xyz[0]) || !Offset(xyz[1]) || !Offset(xyz[2])) return false;
        YR_BPointV1 p{xyz[0]-pivot.x,xyz[1]-pivot.y,xyz[2]-pivot.z};
        if (!Offset(p.x) || !Offset(p.y) || !Offset(p.z)) return false;
        r.offsets[i+1]=p;
    }
    for (int i=0;i<barrels;++i) {
        std::snprintf(key,sizeof(key),"ExtraBarrelOffset%d",i);
        if (!integer(key,r.lateral[i+1]) || !Offset(r.lateral[i+1])) return false;
    }
    r.per=towers ? art.number("BurstPerTurret",0,INT_MAX) : 0;
    r.ahead=over;
    return true;
}
void Bind(State& s,const Rules& c,const Rules& general,int index) noexcept {
    auto& m=s.mounts;
    m.types.erase(index);
    try {
        if (!m.bound) {
            m.expand=general.flag("ExpandTurretRotation",0)!=0;
            if (m.expand) {
                const Rules av{c.ini,"AudioVisual"};
                m.foundation=av.flag("Turret.BodyFoundation",0)!=0;
                m.idle=av.flag("Turret.IdleRotate",0)!=0;
                m.mouse=av.flag("Turret.PointToMouse",0)!=0;
                m.restartMin=av.number("Turret.IdleRestartMin",150,0,INT_MAX);
                m.restartMax=av.number("Turret.IdleRestartMax",300,0,INT_MAX);
                m.intervalMin=av.number("Turret.IdleIntervalMin",150,0,INT_MAX);
                m.intervalMax=av.number("Turret.IdleIntervalMax",450,0,INT_MAX);
                if (m.restartMax<m.restartMin) std::swap(m.restartMax,m.restartMin);
                if (m.intervalMax<m.intervalMin) std::swap(m.intervalMax,m.intervalMin);
            }
            m.bound=true;
        }
        Layout r;
        r.response=c.flag("TurretResponse",-1);
        if (r.response<0 && c.number("Speed",-1,0,INT_MAX)==0) r.response=0;
        if (m.expand) {
            constexpr double scale=65536./360.;
            r.extra=int(std::lround(c.real("Turret.ExtraAngle",0,-360,360)*scale))&65535;
            r.arc=int(std::lround(c.real("Turret.Restriction",180,0,180)*scale));
            r.foundation=c.flag("Turret.BodyFoundation",m.foundation)!=0;
            r.orient=c.flag("Turret.BodyOrientation",0)!=0;
            r.symmetric=c.flag("Turret.BodyOrientationSymmetric",1)!=0;
            r.bodyAngle=int(std::lround(c.real("Turret.BodyOrientationAngle",0,-360,360)*scale));
            r.idle=c.flag("Turret.IdleRotate",m.idle)!=0;
            r.mouse=c.flag("Turret.PointToMouse",m.mouse)!=0;
        }
        char image[128]{};
        const PhobosVisual::Art art{{c.ini,c.text("Image",image)==Result::Applied ? image:c.section}};
        if (!Geometry(s,index,art,r)) {
            if (r.response<0 && !r.extra && r.arc==32768 && !r.foundation && !r.orient && !r.idle && !r.mouse) return;
            r.offsets.clear();r.lateral.clear();
        }
        m.types.emplace(index,std::move(r));
    } catch (...) {m.types.erase(index);}
}
int Turn(int raw) noexcept {return ((raw+32768)&65535)-32768;}
// Idle movement is part of simulation. Derive each draw from synchronized
// inputs only, without advancing unrelated combat RNG or adding save state.
uint32_t IdleDraw(const YR_BEventV1& e) noexcept {
    uint32_t u=uint32_t(e.actor.id)*0x9e3779b9u ^ uint32_t(e.tick) ^ uint32_t(e.kind)*0x85ebca6bu;
    u^=u>>16;u*=0x7feb352du;u^=u>>15;u*=0x846ca68bu;
    return u^(u>>16);
}
int32_t __cdecl Event(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        !e->actor.registration || !e->actor.generation || e->actor.id<=0 || e->actor.kind!=YR_TECHNO_UNIT ||
        e->type_index<0 || (e->owner.generation && e->owner.generation!=e->actor.generation)) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    const bool draw=e->stage==YR_B_MOUNT_DRAW;
    if (!(draw ? s.mountDraw!=0:e->stage==YR_B_ROTATION && s.rotation)) return YR_B_PASS;
    if (!draw && e->kind==3) return TurnTarget::Rearm(s,*e,*out);
    const auto it=s.mounts.types.find(e->type_index);
    if (it==s.mounts.types.end()) return YR_B_PASS;
    const auto& r=it->second;
    const auto& d=e->data.scene;
    if (!draw && e->kind==2) {
        if (r.response<0 || (d.flags&7)!=2) return YR_B_PASS;
        out->value=r.response;
    } else if (!draw && e->kind==17 && unsigned(d.palette-1u)<=65535 &&
               unsigned(d.facing)<=65535 && !d.observer) {
        // The actor may present either broadside. Match Mix's left side on
        // ties, the 45 degree dead zone and forced turns outside the arc.
        const int aim=d.palette-1;
        const bool outside=std::abs(Turn(aim-d.facing))>r.arc;
        if (!r.orient && !outside) return YR_B_PASS;
        const int offset=r.orient ? std::clamp(Turn(r.bodyAngle),-r.arc,r.arc):0;
        const int right=(aim+offset)&65535,left=(aim-offset)&65535;
        const int body=r.symmetric && std::abs(Turn(left-d.facing))<=std::abs(Turn(right-d.facing)) ?
            left:right;
        if (!outside && std::abs(Turn(body-d.facing))<8192) return YR_B_PASS;
        out->value=body;
    } else if (!draw && e->kind==20 && unsigned(d.facing)<=65535 && unsigned(d.brightness)<=65535) {
        if (d.palette< -32768 || d.palette>32768) return YR_B_PASS;
        const int center=(d.facing+r.extra)&65535;
        const int shifted=d.brightness+(r.foundation ? d.palette:0);
        out->value=(center+std::clamp(Turn(shifted-center),-r.arc,r.arc))&65535;
        if (out->value==e->original) return YR_B_PASS;
    } else if (!draw && e->kind==21 && r.idle) {
        const bool restart=d.palette==1;
        const int lo=restart ? s.mounts.restartMin:s.mounts.intervalMin;
        const int hi=restart ? s.mounts.restartMax:s.mounts.intervalMax;
        out->value=(std::max)(1,lo+int(IdleDraw(*e)%(uint32_t(hi-lo)+1)));
    } else if (!draw && e->kind==22 && r.idle && unsigned(d.facing)<=65535) {
        const int raw=int(IdleDraw(*e)&65535)-32768;
        const int offset=d.palette ? raw:raw/4;
        out->value=(d.facing+r.extra+std::clamp(offset,-r.arc,r.arc))&65535;
    } else if (!draw && e->kind==23 && r.idle) {
        out->value=1+int(IdleDraw(*e)%3==2);
    } else if (!draw && e->kind==24 && r.mouse) {
        out->value=1;
    } else if (!draw && (e->kind==1 || e->kind==18 || e->kind==19)) {
        if ((!r.extra && r.arc==32768) || unsigned(e->original)>65535 ||
            unsigned(d.facing)>65535 || unsigned(d.brightness)>65535) return YR_B_PASS;
        const int center=(d.facing+r.extra)&65535;
        int delta=Turn(e->original-d.facing);
        // Current kind 1 is also queried for fire eligibility. Never
        // authorize a shot by projecting its target onto an arc endpoint.
        if ((e->kind==18 || (e->kind==1 && d.palette==1)) && r.arc<32768) {
            const int now=Turn(d.brightness-center);
            delta=(now<0 && delta>0) || (now>0 && delta<0) ? 0 : std::clamp(delta,-r.arc,r.arc);
        }
        const int heading=(center+delta)&65535;
        if (heading==e->original) return YR_B_PASS;
        out->value=heading;
    } else if (r.offsets.empty()) return YR_B_PASS;
    else if (draw && e->kind==1 && r.ahead>=0) out->value=r.ahead;
    else if (e->kind==10) out->value=int(r.offsets.size()|(r.lateral.size()<<8));
    else if (!draw && e->kind==11 && d.frame>=0) {
        const int turret=r.per ? (d.frame/r.per)%int(r.offsets.size()) : 0;
        out->value=turret|((d.frame%int(r.lateral.size()))<<8);
    } else if (unsigned(d.layer)>=r.offsets.size()) return YR_B_PASS;
    else if (e->kind>=12 && e->kind<=14) {
        const auto& p=r.offsets[d.layer];
        out->value=e->kind==12 ? p.x : e->kind==13 ? p.y : p.z;
    } else if (e->kind==15 && unsigned(d.observer)<r.lateral.size()) out->value=r.lateral[d.observer];
    else return YR_B_PASS;
    return YR_B_SET;
}
}
