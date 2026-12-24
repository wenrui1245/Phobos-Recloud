// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Hooks.Misc.cpp:1522 and Hooks.Others.cpp:1610.
// Native gunner eligibility precedes GUARD_MODE. Only restrict an existing grant.
namespace GuardScan {
using Policy=State::GuardScan;

Policy::Mask Modes(const Rules& c,const char* name) {
    Policy::Mask result{};
    YRpp::Ini::Read<4096>(c.ini,c.section,name,YR_INI_RULES,YR_INI_MAP,[&](std::string_view text) {
        Policy::Mask bits{};
        int count=0,mode=-1;
        // Each listed IFV mode can change membership. Encode -1 and 0..126
        // once at binding, so repeated guard decisions need one bit test.
        for(;;) {
            const auto pos=text.find(',');
            if(!Text::ParseInt(YRpp::Ini::Trim(text.substr(0,pos)),mode) ||
                mode< -1 || mode>126) return false;
            ++count;
            const unsigned n=unsigned(mode+1);
            bits[n/64]|=uint64_t(1)<<(n%64);
            if(pos==text.npos) break;
            text.remove_prefix(pos+1);
        }
        result=count==1 && mode==-1 ? Policy::Mask{} : bits;
        return true;
    });
    return result;
}

void Bind(Policy& p,const Rules& c,const Rules& damage,int kind,int index) {
    if(!p.bound) {
        p.enhanced=damage.flag("VHPScan.Enhanced",0)==1;
        p.bound=true;
    }
    if(p.enhanced) {
        bool strong=false;
        YRpp::Ini::Read<128>(c.ini,c.section,"VHPScan",YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
            v=YRpp::Ini::Trim(v.substr(0,v.find(',')));
            const auto equal=[&](const char* id){return v.size()==strlen(id) && !_strnicmp(v.data(),id,v.size());};
            if(equal("Strong")) strong=true;
            else if(equal("None") || equal("Normal")) strong=false;
            else return false;
            return true;
        });
        const auto key=uint64_t(index)*4+kind;
        if(strong) p.strong.insert(key);
        else p.strong.erase(key);
    }
    if(!p.handle || kind!=YR_TECHNO_UNIT) return;
    p.modes.erase(index);
    if(!c.flag("Gunner",0)) return;
    Policy::Pair modes{Modes(c,"DefaultToGuardArea.AIModes"),Modes(c,"DefaultToGuardArea.Modes")};
    if(modes[0][0] || modes[0][1] || modes[1][0] || modes[1][1])
        p.modes.emplace(index,modes);
}

int32_t __cdecl Guard(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if(!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_GUARD_MODE || e->original!=1 || e->current!=1 || e->type_index<0 ||
        !e->actor.generation || !e->actor.registration || e->actor.id<=0 ||
        e->actor.kind!=YR_TECHNO_UNIT || (e->owner.generation && e->owner.generation!=e->actor.generation))
        return YR_B_PASS;
    const auto& p=static_cast<State*>(user)->guardScan;
    const auto& q=e->data.guard;
    if(!p.handle || p.modes.empty() || unsigned(q.human)>1 || q.mode< -1 || q.mode>126 ||
        q.passengers<0) return YR_B_PASS;
    const auto it=p.modes.find(e->type_index);
    if(it==p.modes.end()) return YR_B_PASS;
    const auto& mask=it->second[q.human];
    const auto n=unsigned(q.mode+1);
    if(!(mask[0]|mask[1]) || (mask[n/64]&(uint64_t(1)<<(n%64)))) return YR_B_PASS;
    out->value=0;
    return YR_B_SET;
}

int Estimate(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) {
    const auto& p=s.guardScan;
    const auto& q=e.data.order_policy;
    if(!p.enhanced || e.type_index<0 || unsigned(e.actor.kind)>YR_TECHNO_BUILDING ||
        (e.owner.generation && e.owner.generation!=e.actor.generation)) return YR_B_PASS;
    const auto key=uint64_t(e.type_index)*4+e.actor.kind;
    if(e.kind==YR_B_POLICY_RESCAN) {
        if(q.context!=YR_B_SCAN_PREDICTED || q.human!=1 || !p.strong.contains(key)) return YR_B_PASS;
        const auto it=s.search.types.find(key);
        if(it==s.search.types.end() || !it->second.rescan) return YR_B_PASS;
        out.value=1;
        return YR_B_SET;
    }
    if(!e.target.registration || e.target.generation!=e.actor.generation || e.target.id<=0 ||
        unsigned(e.target.kind)>YR_TECHNO_BUILDING || q.health<=0) return YR_B_PASS;
    if(e.kind==YR_B_POLICY_ESTIMATE) {
        // Acquisition only. The projectile creation path still charges the shot.
        out.value=0;
        return YR_B_SET;
    }
    if(q.estimated>0 || !p.strong.contains(key)) return YR_B_PASS;
    if(e.kind==YR_B_POLICY_SCORE) {
        if(e.current<0) return YR_B_PASS;
        out.value=e.current/10;
        return YR_B_SET;
    }
    if(e.kind==YR_B_POLICY_DROP) {
        if(!s.reader || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_relation)+sizeof(s.reader->read_relation) ||
            !s.reader->read_relation) return YR_B_PASS;
        YR_HouseRelationV1 rel{};
        if(s.reader->read_relation(&e.actor,&e.target,&rel)!=YR_TECHNO_OK ||
            !(rel.flags&YR_HOUSE_KNOWN) || (rel.flags&(YR_HOUSE_SELF|YR_HOUSE_ALLY))) return YR_B_PASS;
    } else if(e.kind!=YR_B_POLICY_DEPLETED) return YR_B_PASS;
    out.value=1;
    return YR_B_SET;
}
} // namespace GuardScan
