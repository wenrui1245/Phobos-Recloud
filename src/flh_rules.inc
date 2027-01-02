// SPDX-License-Identifier: GPL-3.0-or-later
// Explicit burst offsets already contain the lateral sign. Simple pose
// overrides still use the host's odd-shot mirror.
FlhRules::Point ArtFlh(const Rules& art,const char* key,int minimum=-32767) {
    YR_BPointV1 p{};
    auto result=YRpp::Ini::Read<128>(art.ini,art.section,key,YR_INI_ART,YR_INI_ART,[&](std::string_view v) {
        const auto i=v.find(',');
        if (i==v.npos) return false;
        const auto j=v.find(',',i+1);
        if (j==v.npos) return false;
        auto axis=[&](std::string_view token,int32_t& n) {
            return Text::ParseInt(YRpp::Ini::Trim(token),n) && n>=minimum && n<=32767;
        };
        return axis(v.substr(0,i),p.x) && axis(v.substr(i+1,j-i-1),p.y) && axis(v.substr(j+1),p.z);
    });
    if (result!=Result::Applied) return {};
    return p;
}
void BindPorts(const YR_ActionsV1& api,const Rules& art,const Rules& general) {
    if (api.struct_size<offsetof(YR_ActionsV1,firing_ports)+sizeof(api.firing_ports) || !api.firing_ports) return;
    auto flag=[&](const char* key,int fallback) {
        int v=general.flag(key,fallback);
        YRpp::Ini::Read<48>(art.ini,art.section,key,YR_INI_ART,YR_INI_ART,
            [&](std::string_view text){return Text::ParseBool(text,v);});
        return v;
    };
    const unsigned flags=(flag("AlternateFLH.OnTurret",1) ? 0 : YR_PORT_ON_BODY) |
        (flag("AlternateFLH.ApplyVehicle",0) ? YR_PORT_VEHICLES : 0);
    std::vector<YR_FiringPortV1> ports;
    // Native slots 0..4 remain available through holes. The extension
    // begins at 5 and ends at the first absent slot, as in Mix.
    for (int i=0;i<=65535;++i) {
        char key[48]{};
        sprintf_s(key,"AlternateFLH%d",i);
        const auto point=ArtFlh(art,key,-32768);
        if (point) ports.push_back({i,point->x,point->y,point->z});
        else if (i>=5) break;
    }
    if (flags || !ports.empty()) api.firing_ports(ports.data(),unsigned(ports.size()),flags);
}
void BindFlh(State& s,const Rules& c,const Rules& g,int kind,int index) {
    auto& f=s.flh;
    const uint64_t k=uint64_t(index)*4+kind;
    f.types.erase(k);
    char image[128]{};
    const auto src=c.text("Image",image);
    if (src==Result::Invalid) return;
    const Rules art{c.ini,src==Result::Applied ? image : c.section};
    BindPorts(*s.api,art,g);
    if (!f.muzzle) return;
    // techtype.h MAX_WEAPONS and techtype.cpp count() clamp to 127.
    // SelectCount limits automatic selection, not an explicit muzzle.
    constexpr int maxWeapons=127;
    const int count=(std::min)(maxWeapons,c.number("WeaponCount",0,0,INT_MAX));
    const bool multi=c.flag("MultiWeapon",0) || (count>0 && c.number("TurretCount",0,0,INT_MAX)>0);
    if (multi && !count) return;
    FlhRules::Layout slots;
    const int poses=kind==YR_TECHNO_INFANTRY ? 3 : 1;
    for (int pose=0;pose<poses;++pose) {
        const char* prefix=pose==2 ? "Deployed" : pose==1 ? "Prone" : "";
        for (int i=0;i<(multi ? count : 2);++i) {
            FlhRules::Slot slot;
            char name[64]{},key[96]{};
            if (pose && i<2) {
                sprintf_s(key,"%s%sFireFLH",prefix,i ? "Secondary" : "Primary");
                slot.fallback=ArtFlh(art,key);
            }
            if (multi) sprintf_s(name,"%sWeapon%dFLH",prefix,i+1);
            else sprintf_s(name,"%s%sFireFLH",prefix,i ? "Secondary" : "Primary");
            // Only the contiguous declared burst prefix is materialized.
            for (int j=0;j<INT_MAX;++j) {
                sprintf_s(key,"%s.Burst%d",name,j);
                auto normal=ArtFlh(art,key);
                sprintf_s(key,"Elite%s.Burst%d",name,j);
                auto elite=ArtFlh(art,key);
                if (!normal && !elite) break;
                // Mix stores the default CoordStruct for an elite-only index.
                if (!normal) normal=YR_BPointV1{};
                if (!elite) elite=normal;
                slot.burst.push_back({normal,elite});
            }
            if (slot.fallback || !slot.burst.empty()) slots.emplace(unsigned(i*3+pose),std::move(slot));
        }
    }
    if (!slots.empty()) f.types.emplace(k,std::move(slots));
}
int32_t __cdecl MuzzleDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_MUZZLE || unsigned(e->kind)>3 || !e->actor.registration || !e->actor.generation ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& v=e->data.scene;
    if (s.flh.types.empty() || !s.reader || !s.reader->read || unsigned(v.resource)>=127 ||
        unsigned(v.palette)>2 || v.frame<0) return YR_B_PASS;
    YR_TechnoSnapshotV1 unit{};
    if (s.reader->read(&e->actor,YR_TECHNO_ANY_TYPE,&unit)!=YR_TECHNO_OK || unit.type_index<0) return YR_B_PASS;
    const auto type=s.flh.types.find(uint64_t(unit.type_index)*4+e->actor.kind);
    if (type==s.flh.types.end()) return YR_B_PASS;
    const unsigned pose=e->actor.kind!=YR_TECHNO_INFANTRY ? 0 : (v.flags&2) ? 2 : (v.flags&1) ? 1 : 0;
    const auto it=type->second.find(unsigned(v.resource)*3+pose);
    if (it==type->second.end()) return YR_B_PASS;
    const auto& rule=it->second;
    FlhRules::Point p;
    if (size_t(v.frame)<rule.burst.size()) {
        const auto& pair=rule.burst[v.frame];
        p=v.palette==2 ? pair.elite : pair.base;
    }
    const int mode=p ? 2 : 1;
    if (!p) p=rule.fallback;
    if (!p) return YR_B_PASS;
    out->value=e->kind==0 ? mode : e->kind==1 ? p->x : e->kind==2 ? p->y : p->z;
    return YR_B_SET;
}
