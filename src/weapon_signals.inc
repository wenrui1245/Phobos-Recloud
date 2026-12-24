// SPDX-License-Identifier: GPL-3.0-or-later
int NamedSound(State&,const char*);
namespace Signals {
using Data=State::Signals;
using Cue=Data::Cue;
// Discover sparse keys only during type binding. Keys are borrowed and
// config reads may not reenter the enumerator. Deduplicate across layers.
struct Slots {
    static constexpr int maxSlots=127;
    unsigned mask[(maxSlots*2+31)/32]{};
    int ids[maxSlots*2],size{},limit;
    static void __cdecl Visit(void* user,const char* key) noexcept {
        if (!key || _strnicmp(key,"Voice",5)) return;
        const bool elite=!_strnicmp(key+5,"Elite",5);
        const char* p=key+(elite ? 10:5);
        if (_strnicmp(p,"Weapon",6)) return;
        p+=6;
        if (*p<'1' || *p>'9') return;
        int n=0;
        do {
            n=n*10+(*p++-'0');
            if (n>maxSlots) return;
        } while (*p>='0' && *p<='9');
        auto& set=*static_cast<Slots*>(user);
        if (n>set.limit || _stricmp(p,"Attack")) return;
        const int id=2*(n-1)+elite;
        auto& word=set.mask[id/32];
        const auto bit=1u<<(id%32);
        if (!(word&bit)) {word|=bit;set.ids[set.size++]=id;}
    }
};
void Voices(State& s,const Rules& c,Data::Type& t) {
    if (!s.entries || !s.entries->keys) return;
    const int count=std::min(Slots::maxSlots,c.number("WeaponCount",0,0,INT_MAX));
    // Mix only reads VoiceWeaponN when the type uses numbered weapons.
    if (!count || (!c.flag("MultiWeapon",0) && !c.number("TurretCount",0,0,INT_MAX))) return;
    Slots slots;
    slots.limit=count;
    s.entries->keys(c.ini.context,YR_INI_RULES,c.section,Slots::Visit,&slots);
    s.entries->keys(c.ini.context,YR_INI_MAP,c.section,Slots::Visit,&slots);
    for (int i=0;i<slots.size;++i) {
        const int id=slots.ids[i];
        char key[40]{};
        std::snprintf(key,sizeof(key),"Voice%sWeapon%dAttack",id%2 ? "Elite":"",id/2+1);
        Cue cue;
        if (c.text(key,cue.name)==Result::Applied && s.voice) t.attacks.emplace(id,cue);
    }
}
void Levels(const Rules& c,const char* key,std::vector<int>& dest,bool thresholds=false) {
    YRpp::Ini::Read<4096>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](auto text) {
        std::array<int,256> values;
        uint32_t count{};
        if (!YRpp::Ini::List(text,values,count,[&](auto token,int& n) {
            if (!Text::ParseInt(token,n)) return false;
            if (!thresholds && n<0) n=0;
            return true;
        })) return false;
        // Mix selects one past the LAST exceeded entry. Each suffix
        // minimum is exceeded iff some entry from that point on is.
        // Fold at bind time so an unsorted table still permits binary search.
        if (thresholds) for (uint32_t i=count;i>1;--i)
            values[i-2]=std::min(values[i-2],values[i-1]);
        dest.assign(values.data(),values.data()+count);
        return true;
    });
}
void Bind(State& s,const Rules& c,const Rules& global,int kind,int index) noexcept {
    auto& signals=s.signals;
    const auto key=uint64_t(index)*4+kind;
    signals.types.erase(key);
    if (!s.ops) return;
    try {
        if (!signals.bound) {
            signals.particles=global.number("Overload.ParticleSysCount",-1,0,256);
            signals.bound=true;
        }
        Data::Type t;
        Voices(s,c,t);
        auto& o=t.overload;
        if (signals.rule) {
            Levels(c,"Overload.Count",o.counts,true);
            Levels(c,"Overload.Frames",o.frames);
            Levels(c,"Overload.Damage",o.damage);
            c.text("Overload.ParticleSys",o.system.name);
            o.particles=c.number("Overload.ParticleSysCount",-1,0,256);
        }
        // Keep the same layered reads if the local listener was declined.
        // OVERLOAD_SOUND cannot use the VOICE-only asset lookup.
        char sound[96]{};
        if (c.text("Overload.DeathSound",sound)==Result::Applied) {
            if (!_stricmp(sound,"<none>") || !_stricmp(sound,"none")) o.sound=-1;
            else if (s.api) try {
                const int id=NamedSound(s,sound);
                if (id>=0) o.sound=id;
            } catch (...) {} // A local catalog failure must not discard the damage table.
        }
        // Catalog calls also enter the shared rules hash. Drop only the result.
        if (!signals.sound) o.sound=-2;
        if (!t.attacks.empty() || !o.counts.empty() || !o.frames.empty() || !o.damage.empty() ||
            *o.system.name || o.sound!=-2 || o.particles>=0) signals.types.emplace(key,std::move(t));
    } catch (...) { signals.types.erase(key); }
}
bool Current(const YR_BEventV1& e) noexcept {
    return e.actor.registration && e.actor.id>0 && e.actor.generation && e.actor.generation==e.owner.generation &&
        unsigned(e.actor.kind)<=YR_TECHNO_BUILDING && e.type_index>=0;
}
int Attack(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
    const int slot=e.data.combat.weapon;
    if (!Current(e) || unsigned(slot)>=Slots::maxSlots || unsigned(e.data.combat.armor)>1 || !s.ops->asset) return YR_B_PASS;
    const auto it=s.signals.types.find(uint64_t(e.type_index)*4+e.actor.kind);
    if (it==s.signals.types.end()) return YR_B_PASS;
    const auto& v=it->second.attacks;
    const bool elite=e.data.combat.armor!=0;
    auto cue=v.find(slot*2+elite);
    if (elite && cue==v.end()) cue=v.find(slot*2);
    if (cue==v.end()) return YR_B_PASS;
    const int sound=s.ops->asset(e.actor.generation,YR_B_VOC_TYPE,cue->second.name,-1);
    if (sound<0) return YR_B_PASS;
    out.value=sound;
    return YR_B_STOP;
}
int32_t __cdecl Overload(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        !Current(*e) || e->instance<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& signals=s.signals;
    const bool audio=e->stage==YR_B_OVERLOAD_SOUND;
    if (audio ? !signals.sound || e->kind!=0 :
        !signals.rule || e->stage!=YR_B_OVERLOAD || e->kind<1 || e->kind>5) return YR_B_PASS;
    const auto it=signals.types.find(uint64_t(e->type_index)*4+e->actor.kind);
    const auto* o=it==signals.types.end() ? nullptr:&it->second.overload;
    int result=-1;
    if (e->kind==5) {
        result=o && o->particles>=0 ? o->particles:signals.particles;
        if (result<0) return YR_B_PASS;
    } else if (!o) return YR_B_PASS;
    else if (e->kind==1) {
        const auto& limits=o->counts;
        if (limits.empty() || e->position.x<0) return YR_B_PASS;
        const auto first=std::lower_bound(limits.begin(),limits.end(),e->position.x);
        // Damage and frame lists clamp independently and may have an extra tier.
        result=int(first-limits.begin());
    } else if (e->kind==2 || e->kind==3) {
        const auto& v=e->kind==2 ? o->frames:o->damage;
        if (v.empty()) return YR_B_PASS;
        result=v[std::min(size_t(e->instance),v.size()-1)];
    } else if (audio) {
        if (o->sound==-2) return YR_B_PASS;
        result=o->sound;
    } else {
        const auto* name=o->system.name;
        if (!*name || !s.ops || !s.ops->asset) return YR_B_PASS;
        if (_stricmp(name,"<none>") && _stricmp(name,"none")) {
            result=s.ops->asset(e->actor.generation,YR_TYPE_SYSTEM,name,-1);
            if (result<0) return YR_B_PASS;
        }
    }
    out->value=result;
    return YR_B_SET;
}
}
