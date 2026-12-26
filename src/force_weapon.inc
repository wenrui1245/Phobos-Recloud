// SPDX-License-Identifier: GPL-3.0-or-later
// Mix TechnoType/Body.cpp SelectForceWeapon and Techno/WeaponHelpers.cpp.
// Configuration retains priority order. The host keeps the final live slot check.
namespace ForceWeapon {
using Policy=State::WeaponChoice;
using List=Policy::List;

void ReadList(List& list,const Rules& c,const Rules& g,bool aa) {
    const char* name=aa ? "ForceAAWeapon.InRange" : "ForceWeapon.InRange";
    YRpp::Ini::Read<4096>(c.ini,c.section,name,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
        std::vector<Policy::Entry> staged;
        for(;;) {
            auto end=v.find(',');
            int slot{};
            if(!Text::ParseInt(YRpp::Ini::Trim(v.substr(0,end)),slot) || slot< -1) return false;
            staged.push_back({slot,0});
            if(end==v.npos) break;
            v.remove_prefix(end+1);
        }
        list.order.swap(staged);
        return true;
    });
    if(list.order.empty()) return;
    const auto* mod=aa ? "ForceAAWeapon.InRange.ApplyRangeModifiers" : "ForceWeapon.InRange.ApplyRangeModifiers";
    list.modifiers=c.flag(mod,g.flag(mod,0))!=0;
    const auto* key=aa ? "ForceAAWeapon.InRange.Overrides" : "ForceWeapon.InRange.Overrides";
    YRpp::Ini::Read<4096>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
        std::vector<int> values;
        for(;;) {
            auto end=v.find(',');
            double d{};
            if(!Text::ParseReal(YRpp::Ini::Trim(v.substr(0,end)),d) ||
                !std::isfinite(d) || d>INT_MAX/256.) return false;
            values.push_back(d>0 ? int(d*256.) : 0);
            if(end==v.npos) break;
            v.remove_prefix(end+1);
        }
        // A shorter valid map list replaces the entire earlier override list.
        size_t i=0;
        for(auto& row:list.order) {row.reach=i<values.size() ? values[i] : 0;++i;}
        return true;
    });
    if(list.modifiers) return;
    for(const auto& row:list.order) if(!row.reach) return;
    // Positive fixed ranges: an earlier, wider threshold always wins.
    // Retain -1 fences and binary search the strictly increasing remainder.
    size_t n=0;
    for(auto row:list.order)
        if(!n || row.reach>list.order[n-1].reach) list.order[n++]=row;
    list.order.resize(n);
    list.fixed=true;
}

void Bind(Policy& p,const Rules& c,const Rules& g,int kind,int index) {
    if(kind==YR_TECHNO_UNIT) {
        if(c.flag("Naval",0)) p.naval.insert(index);
        else p.naval.erase(index);
    }
    if(kind==YR_TECHNO_BUILDING) {
        char cat[48]{};
        if(c.text("BuildCat",cat)==Result::Applied && !_stricmp(cat,"Combat")) p.defenses.insert(index);
        else p.defenses.erase(index);
    }
    const auto id=uint64_t(index)*4+kind;
    p.types.erase(id);
    Policy::Type t;
    bool active=false;
    const auto slot=[&](const char* name) {
        int value=c.number(name,-1,-1,INT_MAX);
        active|=value>=0;
        return value;
    };
    t.decloakedNaval=slot("ForceWeapon.Naval.Decloaked");
    t.disguised=slot("ForceWeapon.Disguised");
    t.cloaked=slot("ForceWeapon.Cloaked");
    t.emp=slot("ForceWeapon.UnderEMP");
    t.defense=slot("ForceWeapon.Defenses");
    t.naval=slot("ForceWeapon.Naval.Units");
    t.ground[YR_TECHNO_INFANTRY]=slot("ForceWeapon.Infantry");
    t.ground[YR_TECHNO_UNIT]=slot("ForceWeapon.Units");
    t.ground[YR_TECHNO_AIRCRAFT]=slot("ForceWeapon.Aircraft");
    t.ground[YR_TECHNO_BUILDING]=slot("ForceWeapon.Buildings");
    t.air[YR_TECHNO_INFANTRY]=slot("ForceAAWeapon.Infantry");
    t.air[YR_TECHNO_UNIT]=slot("ForceAAWeapon.Units");
    t.air[YR_TECHNO_AIRCRAFT]=slot("ForceAAWeapon.Aircraft");
    ReadList(t.ranges[0],c,g,false);
    ReadList(t.ranges[1],c,g,true);
    if(!active && t.ranges[0].order.empty() && t.ranges[1].order.empty()) return;
    if(!t.ranges[0].order.empty())
        t.technoOnly=c.flag("ForceWeapon.InRange.TechnoOnly",g.flag("ForceWeapon.InRange.TechnoOnly",1))!=0;
    p.types.emplace(id,std::move(t));
}

constexpr int noMatch=-2;
int InRange(const State& s,const YR_BEventV1& e,const List& list,const YR_BPointV1& target) {
    if(list.order.empty()) return noMatch;
    YR_BActorV1 a{sizeof(a)};
    if(!s.ops || !s.ops->actor || s.ops->actor(&e.actor,-1,&a)!=1 ||
        a.struct_size<sizeof(a) || a.strength<=0) return -1;
    const double x=double(target.x)-a.position.x,y=double(target.y)-a.position.y,z=double(target.z)-a.position.z;
    const double dist=std::sqrt(x*x+y*y+z*z);
    if(dist>INT_MAX) return -1;
    const int units=int(dist);
    if(list.fixed) {
        const auto hit=std::lower_bound(list.order.begin(),list.order.end(),units,
            [](const auto& row,int d){return row.reach<d;});
        return hit==list.order.end() ? noMatch : hit->slot;
    }
    // Dynamic priorities must use current slots (promotion, gunners, conversion).
    // Each request stops at the first match. Never select a native slot recursively.
    for(const auto& row:list.order) {
        int reach=row.reach;
        if(list.modifiers) {
            if(reach || row.slot<0 || e.stage!=YR_B_WEAPON ||
                s.ops->struct_size<offsetof(YR_BOperationsV1,candidate)+sizeof(s.ops->candidate) ||
                !s.ops->candidate) return -1;
            YR_BCandidateV1 candidate{sizeof(candidate)};
            if(s.ops->candidate(row.slot,0,&candidate)!=1 || candidate.struct_size<sizeof(candidate) ||
                candidate.weapon<0) return -1;
            reach=candidate.maximum_range;
        } else if(!reach) {
            if(row.slot<0) return -1;
            YR_BActorV1 w{sizeof(w)};
            if(s.ops->actor(&e.actor,row.slot,&w)!=1 || w.struct_size<sizeof(w) ||
                w.strength<=0 || w.weapon<0) return -1;
            reach=w.range;
        }
        if(units<=reach) return row.slot;
    }
    return noMatch;
}

int32_t __cdecl Choose(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if(!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        !e->actor.registration || !e->actor.generation || e->actor.id<=0 ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING ||
        (e->owner.generation && e->owner.generation!=e->actor.generation)) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    const auto& p=s.weaponChoice;
    const bool point=e->stage==YR_B_WEAPON_POINT;
    if((point ? !p.point : !p.techno || e->stage!=YR_B_WEAPON) || (p.types.empty() && s.multiSlots.empty()) ||
        !s.reader || !s.reader->read) return YR_B_PASS;
    const auto& reader=*s.reader;
    YR_TechnoSnapshotV1 a{};
    if(reader.read(&e->actor,YR_TECHNO_ANY_TYPE,&a)!=YR_TECHNO_OK || a.type_index<0 ||
        a.strength<=0 || (a.flags&YR_TECHNO_IN_LIMBO)) return YR_B_PASS;
    const auto it=p.types.find(uint64_t(a.type_index)*4+e->actor.kind);
    if(it==p.types.end()) return MultiSlot::Select(s,*e,a.type_index,*out);
    const auto& t=it->second;
    const auto emit=[&](int slot) {
        if(slot<0) return YR_B_PASS;
        out->value=slot;return YR_B_SET;
    };
    if(point) {
        if(t.technoOnly || e->target.registration) return YR_B_PASS;
        return emit(InRange(s,*e,t.ranges[0],e->position));
    }
    const auto& ref=e->target;
    if(!ref.registration || ref.id<=0 || ref.generation!=e->actor.generation ||
        unsigned(ref.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    const bool needsPose=!t.ranges[0].order.empty() || !t.ranges[1].order.empty() ||
        (ref.kind!=YR_TECHNO_BUILDING && t.air[ref.kind]>=0);
    YR_ObjectPoseV1 pose{};
    auto& target=pose.techno;
    if(needsPose) {
        if(reader.struct_size<offsetof(YR_TechnoReaderV1,read_pose)+sizeof(reader.read_pose) ||
            !reader.read_pose || reader.read_pose(&ref,YR_TECHNO_ANY_TYPE,&pose)!=YR_TECHNO_OK) return YR_B_PASS;
    } else if(reader.read(&ref,YR_TECHNO_ANY_TYPE,&target)!=YR_TECHNO_OK) return YR_B_PASS;
    if(target.type_index<0 || target.strength<=0 || (target.flags&YR_TECHNO_IN_LIMBO)) return YR_B_PASS;
    if(t.cloaked>=0 || t.decloakedNaval>=0 || t.disguised>=0) {
        YR_ActorConditionV1 cond{};
        if(reader.struct_size<offsetof(YR_TechnoReaderV1,read_condition)+sizeof(reader.read_condition) ||
            !reader.read_condition || reader.read_condition(&ref,target.type_index,&cond)!=YR_TECHNO_OK)
            return YR_B_PASS;
        if(t.decloakedNaval>=0 && (cond.flags&YR_CONDITION_UNCLOAKED) &&
            reader.struct_size>=offsetof(YR_TechnoReaderV1,read_actor_type)+sizeof(reader.read_actor_type) &&
            reader.read_actor_type) {
            YR_ActorTypeV1 type{};
            if(reader.read_actor_type(&ref,target.type_index,&type)!=YR_TECHNO_OK) return YR_B_PASS;
            if((type.flags&(YR_TRAIT_NAVAL|YR_TRAIT_CLOAKABLE))==(YR_TRAIT_NAVAL|YR_TRAIT_CLOAKABLE))
                return emit(t.decloakedNaval);
        }
        if(t.cloaked>=0 && (cond.flags&YR_CONDITION_CLOAKED)) return emit(t.cloaked);
        if(t.disguised>=0 && (cond.flags&YR_CONDITION_DISGUISED)) return emit(t.disguised);
        if(t.emp>=0 && (cond.flags&YR_CONDITION_EMP)) return emit(t.emp);
    } else if(t.emp>=0) {
        YR_BActorStateV1 state{};
        auto& actor=state.launcher.base;
        actor.struct_size=sizeof(state);
        if(!s.ops || !s.ops->actor || s.ops->actor(&ref,-1,&actor)!=1 ||
            actor.struct_size<sizeof(state) || !state.active || state.limbo) return YR_B_PASS;
        if(state.emp>0) return emit(t.emp);
    }
    const bool air=(pose.flags&YR_POSE_AIRBORNE)!=0;
    const auto& list=t.ranges[air && !t.ranges[1].order.empty()];
    const int match=InRange(s,*e,list,{pose.center_x,pose.center_y,pose.center_z});
    if(match!=noMatch) return emit(match);
    if(ref.kind==YR_TECHNO_BUILDING) {
        if(t.defense>=0 && p.defenses.contains(target.type_index)) return emit(t.defense);
    } else if(air && t.air[ref.kind]>=0) return emit(t.air[ref.kind]);
    else if(ref.kind==YR_TECHNO_UNIT && t.naval>=0 && p.naval.contains(target.type_index)) return emit(t.naval);
    return t.ground[ref.kind]>=0 ? emit(t.ground[ref.kind]):MultiSlot::Select(s,*e,a.type_index,*out);
}
} // namespace ForceWeapon
