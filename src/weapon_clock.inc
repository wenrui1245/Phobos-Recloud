// SPDX-License-Identifier: GPL-3.0-or-later
void ReadJitter(const Rules& w,State::Delay& result) {
    YRpp::Ini::Read(w.ini,w.section,"ROF.RandomDelay",YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
        const auto pos=v.find(',');
        int lo{},hi{};
        if (!YRpp::Ini::Integer(v.substr(0,pos),lo) ||
            (pos!=v.npos && !YRpp::Ini::Integer(v.substr(pos+1),hi))) return false;
        if (pos==v.npos || hi<lo) hi=lo;
        // The reducer cannot express signed or oversized bounds. An explicit
        // unsupported weapon setting must not activate the global override.
        result=lo<0 || hi>1000000 ? State::Delay{-2,-2} : State::Delay{lo,hi};
        return true;
    });
}
void ConfigureClock(State& s,const Rules& w,int index) {
    State::Clock c;
    if (s.runs.policy) {
        c.friendly=w.flag("AttackFriendlies",-1);
        c.cursor=w.flag("AttackCursorOnFriendlies",-1);
    }
    c.suppress=s.recoil && w.flag("TurretRecoil.Suppress",0);
    c.keep=s.sequence && !w.flag("FireOnce.ResetSequence",1);
    if (s.timer) {
        ReadJitter(w,c.jitter);
        // Only during the existing weapon binding pass. Each position of the
        // bounded ordered list matters, including negative native fallbacks.
        const auto delays=[&](const char* key,std::vector<int>& list) {
            YRpp::Ini::Read<4096>(w.ini,w.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
            std::vector<int> staged;
            for (;;) {
                const auto pos=v.find(',');
                int n{};
                if (!YRpp::Ini::Integer(v.substr(0,pos),n)) return false;
                staged.push_back(n);
                if (pos==v.npos) break;
                v.remove_prefix(pos+1);
            }
            list.swap(staged);
            return true;
            });
        };
        delays("Burst.Delays",c.waits);
        if (s.history.enabled) {
            delays("ChargeTurret.Delays",c.charge);
            c.within=w.flag("Burst.FireWithinSequence",0)!=0 && !w.flag("Burst.NoDelay",0);
        }
    }
    if (c.friendly>=0 || c.cursor>=0 || c.suppress || c.keep || c.jitter.low!=-1 || !c.waits.empty() ||
        !c.charge.empty() || c.within) s.clocks.emplace(index,std::move(c));
}
int32_t __cdecl WeaponClock(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        !e->actor.registration || !e->actor.generation || e->actor.id<=0 ||
        (e->owner.generation && e->owner.generation!=e->actor.generation)) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    const bool timing=e->stage==YR_B_WEAPON_TIME;
    if (timing && s.timer && e->kind>=YR_B_CHARGED && e->kind<=YR_B_SEQUENCE_SHOT) {
        const auto result=Rhythm::Timeline(s,*e,*out);
        if (result!=YR_B_PASS || e->kind!=YR_B_FIRE_SEQUENCE) return result;
    }
    if (timing && s.timer && (e->kind==YR_B_FIRE_SEQUENCE || e->kind==YR_B_RETARGET_SEQUENCE))
        return Rhythm::Windup(s,*e,*out);
    const bool sequence=e->stage==YR_B_SEQUENCE;
    if (!s.runs.ready || !s.ops || !s.ops->asset || (s.clocks.empty() && s.defaultJitter.low<0) ||
        !(timing ? s.timer && (e->kind==YR_B_JITTER || e->kind==YR_B_BURST_WAIT) :
          sequence ? s.sequence && e->actor.kind==YR_TECHNO_INFANTRY :
          e->stage==YR_B_RECOIL && s.recoil && e->actor.kind==YR_TECHNO_UNIT && e->kind>=0)) return YR_B_PASS;
    const int ordinal=CombatOrdinal(s,*e,YR_TYPE_WEAPON,sequence ? e->data.combat.weapon : e->type_index);
    if (ordinal<0) return YR_B_PASS;
    const auto it=s.clocks.find(ordinal);
    const auto c=it==s.clocks.end() ? nullptr : &it->second;
    if (!timing) {
        if (!c || !(sequence ? c->keep : c->suppress)) return YR_B_PASS;
        out->value=0;
        return YR_B_SET;
    }
    const auto& scene=e->data.scene;
    if (scene.frame<0 || scene.layer<=0 || scene.facing<0) return YR_B_PASS;
    if (e->kind==YR_B_BURST_WAIT) {
        if (scene.frame>=scene.layer-1 || !c || c->waits.empty()) return YR_B_PASS;
        const int n=size_t(scene.frame)<c->waits.size() ? c->waits[scene.frame] : c->waits.back();
        if (n<0 || n>1000000) return YR_B_PASS;
        out->dx=out->dy=n;
    } else {
        const auto jitter=c && c->jitter.low!=-1 ? c->jitter : s.defaultJitter;
        if (jitter.low<0) return YR_B_PASS;
        out->dx=jitter.low;out->dy=jitter.high;
    }
    out->value=1;
    return YR_B_SET;
}
