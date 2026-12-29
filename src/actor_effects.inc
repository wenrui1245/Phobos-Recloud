// SPDX-License-Identifier: GPL-3.0-or-later
namespace ActorArt {
using Row=ActorEffects::Row;
void Names(State& s,const Rules& c,Row& row,bool global) {
    const auto anim=[&](std::string_view v,int& n) {
        if (!IndexAnims(s,c.ini)) return false;
        auto it=s.animNames.find(Fold(v));
        if (it==s.animNames.end() || it->second<0) return false;
        n=it->second;return true;
    };
    const auto single=[&](const char* key) {
        int n=-2;
        YRpp::Ini::Read<128>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](std::string_view v) {
            auto name=Fold(v);
            if (!_stricmp(name.c_str(),"<none>") || !_stricmp(name.c_str(),"none")) {n=-1;return true;}
            return anim(v,n);
        });
        return n;
    };
    if (s.wake) {
        row.wake=single("Wake");
        row.grapple=single("Wake.Grapple");
        row.sink=single("Wake.Sinking");
    }
    if (s.promotion) {
        Rules r{c.ini,global ? "AudioVisual" : c.section};
        Model::list(r,"Promote.VeteranAnimation",YR_INI_RULES,YR_INI_MAP,row.veteran,anim);
        Model::list(r,"Promote.EliteAnimation",YR_INI_RULES,YR_INI_MAP,row.elite,anim);
    }
}
void Defaults(State& s,const Rules& g) {
    auto& a=s.actors;
    Names(s,g,a.defaults,true);
    const Rules av{g.ini,"AudioVisual"};
    a.normal[0]=av.flag("DriveLocomotorMakesWake",1);
    a.normal[1]=av.flag("HoverLocomotorMakesWake",1);
    a.normal[2]=av.flag("ShipLocomotorMakesWake",1);
    a.normal[3]=av.flag("WalkLocomotorMakesWake",0);
    a.defaults.land=g.flag("OnlyUseLandSequences",0)!=0;
    a.defaults.secondaryLandOnly=g.flag("SecondaryFireSequenceLandOnly",1)!=0;
    if (s.sparkle) {
        std::vector<int> flags;
        const auto parse=[](std::string_view v,int& n) {
            const auto k=Fold(v);
            if (!_stricmp(k.c_str(),"building")) n=YR_B_CENTER;
            else if (!_stricmp(k.c_str(),"occupants")) n=YR_B_OCCUPIED;
            else if (!_stricmp(k.c_str(),"occupantslots")) n=YR_B_SLOTS;
            else if (!_stricmp(k.c_str(),"all")) n=YR_B_CENTER|YR_B_SLOTS;
            else return false;
            return true;
        };
        if (Model::list(g,"ChronoSparkleBuildingDisplayPositions",YR_INI_RULES,YR_INI_MAP,flags,parse)) {
            for (int f:flags) a.sparkle|=f;
            if (a.sparkle&YR_B_SLOTS) a.sparkle&=~YR_B_OCCUPIED;
        } else {
            char name[128]{};
            if (g.text("ChronoSparkleBuildingDisplayPositions",name)==Result::Missing) a.sparkle=YR_B_SLOTS;
        }
    }
    // VoxelAnim types have no catalog in V1. Read each list once per
    // scenario, including same-numbered entries from both sources.
    if ((s.debrisDelay || s.landing || s.extraShadow || s.trailPlan) && s.entries && s.entries->keys) {
        for (uint32_t layer:{YR_INI_RULES,YR_INI_MAP}) {
            ClientKeys list;
            s.entries->keys(g.ini.context,layer,"VoxelAnims",ClientKeys::Visit,&list);
            if (list.failed) {a.debris.clear();break;}
            for (const auto& k:list.names) {
                char id[128]{};
                if (Rules{g.ini,"VoxelAnims"}.text(k.c_str(),id,layer,layer)!=Result::Applied || !*id) continue;
                const int delay=Rules{g.ini,id}.number("Trailer.SpawnDelay",2,0,INT_MAX);
                const bool inserted=a.debris.emplace(id,delay).second;
                if (s.trailPlan && inserted) {
                    const auto key=PhobosTrails::Runtime::debris|uint64_t(a.debris.size());
                    MotionArt::Bind(s,Rules{g.ini,id},key);
                    if (s.trails.types.contains(key) || s.motionArt.types.contains(key)) a.debrisTrails.emplace(id,key);
                }
                if (s.landing || s.extraShadow) Landing::Voxel(s,Rules{g.ini,id});
            }
        }
    }
    a.ready=true;
}
void Bind(State& s,const Rules& c,int kind,int index) noexcept {
    auto& a=s.actors;
    const auto key=uint64_t(index)*4+kind;
    try {
        if (!a.ready) Defaults(s,Rules{c.ini,"General"});
        Row row;
        Names(s,c,row,false);
        row.makes=c.flag("MakesWake",-1);
        if (kind==YR_TECHNO_INFANTRY && s.waterSequence) {
            char image[128]{};
            PhobosVisual::Art art{{c.ini,c.text("Image",image)==Result::Applied ? image : c.section}};
            row.land=art.flag("OnlyUseLandSequences",a.defaults.land);
            row.secondaryLandOnly=art.flag("SecondaryFireSequenceLandOnly",a.defaults.secondaryLandOnly);
        }
        if (row.makes>=0 || row.wake!=-2 || row.grapple!=-2 || row.sink!=-2 ||
            row.land!=a.defaults.land || (kind==YR_TECHNO_INFANTRY && row.secondaryLandOnly!=a.defaults.secondaryLandOnly) ||
            !row.veteran.empty() || !row.elite.empty())
            a.types.insert_or_assign(key,std::move(row));
        else a.types.erase(key);
    } catch (...) {if (!a.ready) {a={};a.ready=true;} else a.types.erase(key);}
}
int32_t __cdecl Event(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out)) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& a=s.actors;
    if (!a.ready) return YR_B_PASS;
    const auto& d=a.defaults;
    if (e->stage==YR_B_TRAILER_DELAY) {
        const auto& f=e->data.scene;
        if (!s.debrisDelay || e->kind!=YR_B_DEBRIS || f.resource<0 || !f.type_name || f.frame < -1) return YR_B_PASS;
        auto it=a.debris.find(f.type_name);
        if (it==a.debris.end()) return YR_B_PASS;
        out->value=it->second;return YR_B_SET;
    }
    if (!e->actor.generation || !e->actor.registration || unsigned(e->actor.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    if (e->stage==YR_B_SPARKLES) {
        if (!s.sparkle || !a.sparkle || e->actor.kind!=YR_TECHNO_BUILDING || e->data.sparkle.delay<=0) return YR_B_PASS;
        out->value=a.sparkle;return YR_B_SET;
    }
    int index=e->type_index;
    if (e->stage==YR_B_RANK_EFFECT) {
        if (!s.promotion || !s.reader || (e->kind!=1 && e->kind!=2) ||
            unsigned(e->data.scene.frame)>=unsigned(e->kind)) return YR_B_PASS;
        YR_TechnoSnapshotV1 actor{};
        if (s.reader->read(&e->actor,YR_TECHNO_ANY_TYPE,&actor)!=YR_TECHNO_OK || actor.strength<=0) return YR_B_PASS;
        index=actor.type_index;
    }
    if (index<0) return YR_B_PASS;
    auto it=a.types.find(uint64_t(index)*4+e->actor.kind);
    const auto& r=it==a.types.end() ? d : it->second;
    if (e->stage==YR_B_RANK_EFFECT) {
        const auto& elite=r.elite.empty() ? d.elite : r.elite;
        const auto& veteran=r.veteran.empty() ? d.veteran : r.veteran;
        // Documented elite -> veteran fallback. Host owns the single draw.
        const auto& list=e->kind==2 && !elite.empty() ? elite : veteran;
        if (list.empty()) return YR_B_PASS;
        out->value=list.front();out->count=uint32_t(list.size());out->animations=list.data();
        return YR_B_SET;
    }
    if (e->stage==YR_B_WATER_SEQUENCE && s.waterSequence && e->actor.kind==YR_TECHNO_INFANTRY) {
        const auto& w=e->data.water;
        if (r.land && w.source_count>0) {out->value=1;return YR_B_SET;}
        if (!r.land && r.secondaryLandOnly && w.weapon==1 && (w.action==0x28 || w.action==0x29) &&
            (w.wet_count>0 || w.source_count>0)) {out->value=2;return YR_B_SET;}
        return YR_B_PASS;
    }
    if (e->stage!=YR_B_WAKE || !s.wake || e->kind<YR_B_DRIVING || e->kind>YR_B_SINKING) return YR_B_PASS;
    int id=r.wake;
    if (e->kind<=YR_B_WALKING) {
        if (!(r.makes<0 ? a.normal[e->kind-1] : r.makes)) id=-1;
    } else {
        const bool grapple=e->kind==YR_B_GRAPPLE;
        int custom=grapple ? r.grapple : r.sink;
        if (custom==-2) custom=grapple ? d.grapple : d.sink;
        if (custom!=-2) id=custom;
    }
    if (id==-2) id=d.wake;
    if (id==-2 || id==e->data.scene.resource) return YR_B_PASS;
    out->value=id;return YR_B_SET;
}
}
