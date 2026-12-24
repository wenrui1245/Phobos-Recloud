// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/Hooks.WeaponRange.cpp and WeaponType/Body.cpp.
// DISTANCE 1 is shared with ordinary scans. Only 2 carries attack-only facts.
namespace AttackRange {
using Policy=State::AttackRange;
using Weapon=Policy::Weapon;

void BindType(Policy& p,const Rules& c,const Rules& g,uint64_t key) {
    const auto hasRange=[&](const char* name) {
        bool found=false;
        // One bounded parse per configured list, with map replacing rules.
        // RANGE can be last. No token storage or per-shot list walk.
        YRpp::Ini::Read<4096>(c.ini,c.section,name,YR_INI_RULES,YR_INI_MAP,[&](std::string_view list) {
            bool hit=false;
            for(;;) {
                const auto end=list.find(',');
                const auto v=YRpp::Ini::Trim(list.substr(0,end));
                if(v.empty()) return false;
                if(v.size()==5 && !_strnicmp(v.data(),"RANGE",5)) hit=true;
                if(end==list.npos) break;
                list.remove_prefix(end+1);
            }
            found=hit;
            return true;
        });
        return found;
    };
    const int rank=hasRange("VeteranAbilities") ? 1 : hasRange("EliteAbilities") ? 2 : 0;
    p.ranks.erase(key);
    if(!rank) return;
    const double factor=(std::max)(0.,c.real("VeteranRange",g.real("VeteranRange",1.,-INT_MAX,INT_MAX),-INT_MAX,INT_MAX));
    if(factor!=1.) p.ranks.emplace(key,Policy::Promotion{factor,rank});
}

void ReadWeapon(Weapon& w,const Rules& r,bool global,bool lock) {
    auto cells=[&](const char* name,int fallback) {
        const double d=r.real(name,DBL_MAX,-256.,256.);
        return d==DBL_MAX ? fallback : int(std::round(d*256.));
    };
    if(global) w.closeOnly=r.flag("ExtraRange.TargetMoving.CloseRangeOnly",0)!=0;
    const int target=cells("ExtraRange.TargetMoving",INT_MIN);
    if(target!=INT_MIN) {
        w.target=target;
        if(!global) w.closeOnly=false;
    }
    w.firer=cells("ExtraRange.FirerMoving",w.firer);
    w.pre=cells("ExtraRange.Prefiring",w.pre);
    w.burst=r.flag("ExtraRange.Prefiring.IncludeBurst",w.burst)!=0;
    w.flat=r.flag("CylinderRangefinding",w.flat)!=0;
    if(!global) w.keep=cells("KeepRange",0);
    if(global || (!lock && w.keep)) {
        w.human=r.flag("KeepRange.AllowPlayer",w.human)!=0;
        w.ai=r.flag("KeepRange.AllowAI",w.ai)!=0;
        w.stop=r.number("KeepRange.EarlyStopFrame",w.stop,0,INT_MAX);
    }
}
void Defaults(Policy& p,const Rules& g) {
    p.defaults={};
    p.weapons.clear();
    p.lock=g.flag("KeepRange.GlobalOverride",0)!=0;
    ReadWeapon(p.defaults,g,true,false);
}
void BindWeapon(Policy& p,const Rules& r) {
    auto w=p.defaults;
    ReadWeapon(w,r,false,p.lock);
    if(w!=p.defaults) p.weapons.insert_or_assign(r.section,w);
}
const Weapon& Find(const Policy& p,const char* name) {
    auto it=p.weapons.find(name);
    return it==p.weapons.end() ? p.defaults : it->second;
}
int32_t __cdecl Decide(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if(!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_DISTANCE || e->original<0 || e->current<0 || e->type_index<0 ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING || !e->actor.registration || !e->actor.generation ||
        e->actor.id<=0 || e->instance!=e->actor.id ||
        (e->owner.generation && e->owner.generation!=e->actor.generation) ||
        (e->target.registration && e->target.generation!=e->actor.generation)) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    const auto& p=s.attackRange;
    const auto& q=e->data.scene;
    if(!p.handle || !q.type_name || !*q.type_name) return YR_B_PASS;
    const auto set=[&](int value) {
        if(value==e->current) return YR_B_PASS;
        out->value=value;return YR_B_SET;
    };
    if(e->kind==1) {
        if(p.ranks.empty() || q.palette<1 || q.palette>2 || !s.reader || !s.reader->read) return YR_B_PASS;
        YR_TechnoSnapshotV1 a{};
        if(s.reader->read(&e->actor,YR_TECHNO_ANY_TYPE,&a)!=YR_TECHNO_OK || a.type_index<0 ||
            a.strength<=0 || (a.flags&YR_TECHNO_IN_LIMBO)) return YR_B_PASS;
        const auto it=p.ranks.find(uint64_t(a.type_index)*4+e->actor.kind);
        if(it==p.ranks.end() || q.palette<it->second.rank) return YR_B_PASS;
        return set(int((std::min)(double(INT_MAX/2),e->current*it->second.factor)));
    }
    if(!s.runs.ready) return YR_B_PASS;
    const auto& w=Find(p,q.type_name);
    if(e->kind==3) {
        if(e->original || e->current) return YR_B_PASS;
        return w.flat || e->actor.kind==YR_TECHNO_AIRCRAFT ? set(1) : YR_B_PASS;
    }
    if(e->kind!=2 || !(q.flags&1) || (q.flags&~127)) return YR_B_PASS;
    int64_t total=e->current;
    if((q.flags&4) && (!w.closeOnly || (q.flags&16))) total+=w.target;
    if(q.flags&2) total+=w.firer;
    if((q.flags&64) || (w.burst && (q.flags&32))) total+=w.pre;
    return set(int(std::clamp<int64_t>(total,0,INT_MAX/2)));
}

// Transport and spawn cooldown are checked by the native RearmRange caller.
// A negative KeepRange uses the current lock, not the candidate being scanned.
int Keep(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) {
    const auto& q=e.data.order_policy;
    if(!q.weapon_name || !*q.weapon_name || e.instance<0 || e.current<0 ||
        unsigned(q.human)>1 || unsigned(q.context)>1 || (!q.context && q.rearm<=0) ||
        (e.owner.generation && e.owner.generation!=e.actor.generation) ||
        (e.actor.kind!=YR_TECHNO_INFANTRY && e.actor.kind!=YR_TECHNO_UNIT)) return YR_B_PASS;
    const auto& w=Find(s.attackRange,q.weapon_name);
    if(!w.keep || (w.keep>0)!=(e.kind==YR_B_POLICY_MIN_RANGE) ||
        !(q.human ? w.human : w.ai) || q.rearm<w.stop) return YR_B_PASS;
    int value=std::abs(w.keep);
    if(w.keep<0) {
        if(!s.ops || !s.ops->actor) return YR_B_PASS;
        YR_BActorStateV1 a{};
        auto& base=a.launcher.base;
        base.struct_size=sizeof(a);
        if(s.ops->actor(&e.actor,-1,&base)!=1 || base.struct_size<sizeof(a) || !a.active ||
            a.limbo || a.transported || base.strength<=0) return YR_B_PASS;
        if(a.target.registration) {
            YR_BActorV1 t{sizeof(t)};
            if(a.target.generation!=e.actor.generation || a.target.id<=0 ||
                s.ops->actor(&a.target,-1,&t)!=1 || t.struct_size<sizeof(t) || t.strength<=0) return YR_B_PASS;
            const int edge=value-128;
            const double x=double(t.position.x)-base.position.x,y=double(t.position.y)-base.position.y,
                         z=double(t.position.z)-base.position.z;
            if(edge<=0 || x*x+y*y+z*z>=double(edge)*edge) value=(std::max)(443,edge);
        }
    }
    if(value==e.current) return YR_B_PASS;
    out.value=value;return YR_B_SET;
}
} // namespace AttackRange
