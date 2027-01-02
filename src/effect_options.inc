// SPDX-License-Identifier: GPL-3.0-or-later
// Build name indices once per rules generation. REAIM and DRIFT_LIMIT
// expose only native IDs or names, not a configuration ordinal.
void ReadEffects(State& s,const Rules& g) {
    auto& f=s.effects;
    if (f.bound) return;
    // The shared reader records misses as well. Filter local effects after reading.
    f.allow=s.ops && g.flag("AllowBeaconHotKeyInSinglePlayer",0) && f.key;
    f.autoRemove=s.ops && g.flag("AutoRemoveEarliestBeacon",0) && f.slot;
    if (!s.api->catalog) return;
    const bool parasite=HasParasite(*s.api);
    const auto index=[&](int kind,auto& table) {
        const int count=s.api->catalog(kind,-1,nullptr,0);
        if (count<=0 || count>65536) return;
        // No reverse directory or type bind event for these two catalogs.
        for (int i=0;i<count;++i) {
            char name[128]{};
            if (s.api->catalog(kind,i,name,sizeof(name))!=1 || !name[0] || name[127]) continue;
            if (kind==YR_TYPE_SYSTEM && parasite) {
                const auto [pos,unique]=f.systemIds.try_emplace(name,i);
                if (!unique) pos->second=-1;
                if (!f.reaim) continue;
            }
            const Rules type{g.ini,name};
            const int value=kind==YR_TYPE_SYSTEM ? type.flag("AdjustTargetCoordsOnRotation",1)
                : type.number("Gas.MaxDriftSpeed",2,0,256);
            if (value!=(kind==YR_TYPE_SYSTEM ? 1 : 2)) table.insert_or_assign(name,value);
        }
    };
    if (f.reaim || parasite) index(YR_TYPE_SYSTEM,f.systems);
    if (f.drift) index(YR_TYPE_PARTICLE,f.particles);
    f.bound=true;
}
void WeaponEffect(State& s,const Rules& w,int i) {
    auto& f=s.effects;
    EffectOptions::Weapon p;
    const double radius=w.real("DiskLaser.Radius",-1,0,32767);
    if (radius>=0 && radius==int(radius)) p.radius=int(radius);
    const int arcs=w.number("Bolt.Arcs",-1,0,INT_MAX);
    const int follow=w.flag("Bolt.FollowFLH",-1);
    const int life=w.number("Bolt.Duration",INT_MIN,INT_MIN+1,INT_MAX);
    p.mask=w.flag("Bolt.Disable1",0) | (w.flag("Bolt.Disable2",0)<<1) | (w.flag("Bolt.Disable3",0)<<2);
    // Local listeners may differ. Keep ordered shared reads, skip only local storage.
    if (!f.disk && !f.bolt) return;
    if (arcs>=0 || follow>=0 || life!=INT_MIN || p.mask) {
        p.depth=arcs<0 ? 8 : arcs;
        p.life=life==INT_MIN ? 17 : std::clamp(life,1,31);
        p.follow=follow+1;
    }
    if (p.depth>=0 || p.radius>=0) f.weapons.insert_or_assign(i,p);
}
int32_t __cdecl EffectOption(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out)) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    const auto& f=s.effects;
    YR_BReplyV1 r{sizeof(r)};
    if (e->stage==YR_B_BEACON_KEY || e->stage==YR_B_BEACON_SLOT) {
        if (!e->owner.generation || e->owner.id<=0 || e->owner.slot<0) return YR_B_PASS;
        if (e->stage==YR_B_BEACON_KEY) {
            // GameType NORMAL and SKIRMISH. Native keeps observer/replay guards.
            if (!f.allow || e->original || (e->kind!=0 && e->kind!=5)) return YR_B_PASS;
            r.value=1;
        } else {
            const auto p=e->position;
            if (!f.autoRemove || unsigned(p.x)>2 || unsigned(p.y)>2 || unsigned(p.z)>2 ||
                p.x==p.y || p.x==p.z || p.y==p.z) return YR_B_PASS;
            r.value=p.x+1;
        }
    } else if (e->stage==YR_B_REAIM || e->stage==YR_B_DRIFT_LIMIT) {
        const bool system=e->stage==YR_B_REAIM;
        if (!f.bound || e->kind!=(system ? YR_B_SYSTEM : YR_B_PARTICLE) || !e->data.scene.type_name)
            return YR_B_PASS;
        const auto& table=system ? f.systems : f.particles;
        const auto it=table.find(e->data.scene.type_name);
        if (it==table.end()) return YR_B_PASS;
        r.value=it->second;
    } else if (e->stage==YR_B_ANIM_SYSTEM) {
        if (!s.animsReady || !s.ops || e->kind || !e->data.scene.type_name || !e->owner.generation) return YR_B_PASS;
        const auto it=s.visuals.rows.find(e->type_index);
        if (it==s.visuals.rows.end() || !it->second.system[0] ||
            _stricmp(it->second.name.c_str(),e->data.scene.type_name)) return YR_B_PASS;
        r.value=s.ops->asset(e->owner.generation,YR_TYPE_SYSTEM,it->second.system,-1);
        if (r.value<0) return YR_B_PASS;
    } else if (e->stage==YR_B_DISK_RADIUS || e->stage==YR_B_BOLT_STYLE) {
        if (!s.runs.ready || !s.ops || f.weapons.empty()) return YR_B_PASS;
        const bool disk=e->stage==YR_B_DISK_RADIUS;
        const int id=disk ? e->data.combat.weapon : e->type_index;
        if (id<0) return YR_B_PASS;
        uint64_t generation=e->owner.generation;
        if (!generation && f.session) {
            YR_SessionInfoV1 info{};
            if (f.session(&info)==YR_TECHNO_OK) generation=info.generation;
        }
        if (!generation) return YR_B_PASS;
        const auto it=f.weapons.find(s.ops->asset(generation,YR_TYPE_WEAPON,nullptr,id));
        if (it==f.weapons.end()) return YR_B_PASS;
        const auto& p=it->second;
        r.value=disk ? p.radius : p.depth;
        if (r.value<0) return YR_B_PASS;
        if (!disk) {r.vz=YR_B_WIDE;r.dx=p.life;r.dy=p.follow;r.count=p.mask;}
    } else return YR_B_PASS;
    *out=r;return YR_B_SET;
} catch (...) {return YR_B_PASS;}
