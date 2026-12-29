// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/Hooks.Firing and Utilities/EnumFunctions. Use the resolved
// weapon ID from SPECIAL_RULE for both Can_Fire and the actual shot.
namespace WeaponFilter {
using Policy=State::WeaponFilter;
using Rule=Policy::Rule;

enum { Land=1,Water=2,Empty=4,Infantry=8,Unit=16,Building=32,Aircraft=64,Contents=124,
       Owner=1,Ally=2,Enemy=4,Neutral=8 };
enum class List { Targets,Houses,Ranks };
int Mask(const Rules& w,const char* key,List list,int fallback) {
    const int all=fallback;
    YRpp::Ini::Read<1024>(w.ini,w.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view text) {
        int bits=0;
        for(;;) {
            const size_t end=text.find(',');
            const auto word=YRpp::Ini::Trim(text.substr(0,end));
            const auto is=[&](const char* name){return Text::detail::EqualIgnoreCase(word,name);};
            if(is("all")) bits|=all;
            else if(!is("none")) {
                if(list==List::Targets) {
                    if(is("land")) bits|=Land;
                    else if(is("water")) bits|=Water;
                    else if(is("empty")) bits|=Empty;
                    else if(is("infantry")) bits|=Infantry;
                    else if(is("units")) bits|=Unit;
                    else if(is("buildings")) bits|=Building;
                    else if(is("aircraft")) bits|=Aircraft;
                    else return false;
                } else if(list==List::Houses) {
                    if(is("owner") || is("self")) bits|=Owner;
                    else if(is("ally") || is("allies")) bits|=Ally;
                    else if(is("team")) bits|=Owner|Ally;
                    else if(is("enemy") || is("enemies")) bits|=Enemy;
                    else if(is("neutral")) bits|=Neutral;
                    else return false;
                } else if(is("rookie")) bits|=1;
                else if(is("veteran")) bits|=2;
                else if(is("elite")) bits|=4;
                else return false;
            }
            if(end==text.npos) break;
            text.remove_prefix(end+1);
        }
        fallback=bits;
        return true;
    });
    return fallback;
}

void Defaults(Policy& p,const Rules& c) {
    p.rules.clear();
    p.human=c.flag("CanTarget.IronCurtained",1)!=0;
    p.computer=c.flag("CanTargetAI.IronCurtained",0)!=0;
    p.automatic=c.flag("AutoTarget.IronCurtained",1)!=0;
    p.checkAuto=!p.automatic;
    p.checkTarget=p.checkSelf=false;
}
void Bind(Policy& p,const Rules& w,int index) {
    Rule r;
    r.curtain=w.flag("CanTarget.IronCurtained",-1);
    r.automatic=w.flag("AutoTarget.IronCurtained",p.automatic)!=0;
    r.targets=Mask(w,"CanTarget",List::Targets,63);
    r.houses=Mask(w,"CanTargetHouses",List::Houses,15);
    r.ranks=Mask(w,"CanTargetVeterancy",List::Ranks,7);
    r.minimum=w.real("CanTarget.MinHealth",0.,0.,1.);
    r.maximum=w.real("CanTarget.MaxHealth",1.,0.,1.);
    r.driver=w.flag("CanTarget.DriverKilled",1)!=0;
    r.filter=r.targets!=63 || r.houses!=15 || r.ranks!=7 || r.minimum>0. || r.maximum<1. || !r.driver;
    p.checkTarget|=r.filter;
    p.checkAuto|=!r.automatic;
    char point[24]{};
    r.self=p.area && w.text("AreaFire.Target",point)==Result::Applied && !_stricmp(point,"self");
    p.checkSelf|=r.self;
    if(r.self || r.filter || r.curtain>=0 || r.automatic!=p.automatic) p.rules.emplace(index,r);
}

bool Pair(const YR_BEventV1& e) {
    return e.actor.registration && e.actor.generation && e.actor.id>0 &&
        e.owner.generation==e.actor.generation && e.owner.slot>=0 && e.owner.id>0 &&
        e.target.registration && e.target.generation==e.actor.generation && e.target.id>0 &&
        unsigned(e.actor.kind)<=YR_TECHNO_BUILDING && unsigned(e.target.kind)<=YR_TECHNO_BUILDING;
}
int Human(const State& s,const YR_BEventV1& e) {
    const auto* reader=s.reader;
    YR_OwnerInfoV1 h{};
    if(!reader || reader->struct_size<offsetof(YR_TechnoReaderV1,read_owner)+sizeof(reader->read_owner) ||
        !reader->read_owner || reader->read_owner(&e.actor,&h)!=YR_TECHNO_OK ||
        h.id!=e.owner.id || h.slot!=e.owner.slot) return -1;
    return (h.flags&YR_OWNER_HUMAN_CONTROL)!=0;
}
bool Snapshot(const State& s,const YR_TechnoRefV1& ref,YR_BActorStateV1& a) {
    auto& base=a.launcher.base;
    base.struct_size=sizeof(a);
    return s.ops && s.ops->actor && s.ops->actor(&ref,-1,&base)==1 && base.struct_size>=sizeof(a) &&
        a.active==1 && !a.limbo && base.strength>0;
}
bool PermittedHouse(int mask,unsigned flags) {
    if(flags&YR_HOUSE_SELF) return (mask&Owner)!=0;
    if((flags&YR_HOUSE_PASSIVE) && (mask&Neutral)) return true;
    return (mask&(flags&YR_HOUSE_ALLY ? Ally : Enemy))!=0;
}
bool Denied(const State& s,const YR_BEventV1& e,const Rule& r) {
    if(!r.targets || !r.houses || !r.ranks) return true;
    // Only read the active union member. A contents-only mask allows both surfaces.
    const int flags=e.stage==YR_B_SPLIT_TARGETS ? e.data.flight.damage :
        e.stage==YR_B_SPECIAL_RULE && e.kind==7 ? e.data.scene.flags : 0;
    if ((flags&YR_B_TARGET_EMPTY) && !(r.targets&Empty)) return true;
    if ((flags&YR_B_TARGET_SURFACE_FACTS) && (r.targets&(Land|Water)) &&
        !(r.targets&((flags&YR_B_TARGET_WATER) ? Water : Land))) return true;
    if(r.targets&Contents) {
        // Older hosts omit the strange-building fact. Accept either kind then.
        const int mask=e.target.kind==YR_TECHNO_INFANTRY ? Infantry :
            e.target.kind==YR_TECHNO_BUILDING ?
                ((flags&YR_B_TARGET_BUILDING_FACTS) ?
                 ((flags&YR_B_TARGET_STRANGE) ? Unit : Building) : Building|Unit) : Unit;
        if(!(r.targets&mask)) return true;
    }
    if(r.houses!=15) {
        const auto* reader=s.reader;
        YR_HouseRelationV1 rel{};
        if(reader && reader->struct_size>=offsetof(YR_TechnoReaderV1,read_relation)+sizeof(reader->read_relation) &&
            reader->read_relation && reader->read_relation(&e.actor,&e.target,&rel)==YR_TECHNO_OK &&
            (rel.flags&YR_HOUSE_KNOWN) && rel.observer_id==e.owner.id && !PermittedHouse(r.houses,rel.flags))
            return true;
    }
    if(r.ranks==7 && r.driver && r.minimum==0. && r.maximum==1.) return false;
    YR_BActorStateV1 t{};
    if(!Snapshot(s,e.target,t)) return false;
    if(!r.driver && t.launcher.base.driver_killed) return true;
    if(unsigned(t.rank)<3 && !(r.ranks&(1<<t.rank))) return true;
    if(t.maximum<=0) return false;
    const double health=double(t.launcher.base.strength)/t.maximum;
    return health<=r.minimum || health>r.maximum;
}

int Special(const State& s,const YR_BEventV1& e,YR_BReplyV1& out) {
    const auto& p=s.weaponFilter;
    const auto& scene=e.data.scene;
    if(e.kind==7 && !e.target.registration && s.runs.ready && p.checkTarget && (scene.flags&YR_B_TARGET_EMPTY) &&
        e.actor.registration && e.instance==e.actor.id && scene.frame>=0 && e.original==1 && e.current==1) {
        const int id=CombatOrdinal(s,e,YR_TYPE_WEAPON,scene.resource);
        const auto it=p.rules.find(id);
        if(it==p.rules.end() || !it->second.filter) return YR_B_PASS;
        const int surface=(scene.flags&YR_B_TARGET_WATER) ? Water : Land;
        const int mask=it->second.targets;
        if((mask&Empty) && (!(mask&(Land|Water)) || (mask&surface))) return YR_B_PASS;
        out.value=0;return YR_B_SET;
    }
    if(!s.runs.ready || (e.kind==7 && !p.checkTarget) || e.instance!=e.actor.id ||
        scene.frame<0 || !Pair(e) || unsigned(e.original)>1 || e.current!=e.original) return YR_B_PASS;
    const int id=CombatOrdinal(s,e,YR_TYPE_WEAPON,scene.resource);
    if(id<0) return YR_B_PASS;
    const auto it=p.rules.find(id);
    if(e.kind==4) {
        int value=it==p.rules.end() ? -1 : it->second.curtain;
        if(value<0) {
            const int human=Human(s,e);
            if(human<0 && p.human!=p.computer) return YR_B_PASS;
            value=human ? p.human : p.computer;
        }
        if(value==e.current) return YR_B_PASS;
        out.value=value;
    } else {
        if(!e.current || it==p.rules.end() || !it->second.filter || !Denied(s,e,it->second)) return YR_B_PASS;
        out.value=0;
    }
    return YR_B_SET;
}

int32_t __cdecl Acquire(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if(!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_ELIGIBLE || e->current!=1 || e->original!=1) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& p=s.weaponFilter;
    if(!s.runs.ready || !p.eligible || !p.checkAuto || !Pair(*e)) return YR_B_PASS;
    bool allow=p.automatic;
    if(e->data.combat.weapon>=0) {
        const int id=CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->data.combat.weapon);
        if(id<0) return YR_B_PASS;
        if(const auto it=p.rules.find(id);it!=p.rules.end()) allow=it->second.automatic;
    } else if(e->data.combat.weapon!=-1) return YR_B_PASS;
    YR_BActorStateV1 t{};
    if(allow || !Snapshot(s,e->target,t) || t.curtain!=1 || Human(s,*e)!=1) return YR_B_PASS;
    out->value=0;
    return YR_B_SET;
}
}
