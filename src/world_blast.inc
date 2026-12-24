// SPDX-License-Identifier: GPL-3.0-or-later
void BindWorldBlast(State& s,const Rules& c,int index) {
    auto& h=s.worldBlast;
    if (!h.world || !c.flag("DetonateOnAllMapObjects",0)) return;
    WorldBlast::Rule r;
    auto mask=[&](const char* key,bool house) {
        return ImpactOverride(c,key,house ? r.houses:r.targets,[&](int& bits,std::string_view v,unsigned) {
            const auto t=Fold(v);
            if (t=="NONE") return true;
            if (t=="ALL") bits=15;
            else if (house) {
                if (t=="OWNER" || t=="SELF") bits|=1;
                else if (t=="ALLIES" || t=="ALLY") bits|=2;
                else if (t=="ENEMIES" || t=="ENEMY") bits|=4;
                else if (t=="NEUTRAL") bits|=8;
                else if (t=="TEAM") bits|=3;
                else if (t=="OTHERS") bits|=6;
                else return false;
            } else if (t=="INFANTRY") bits|=1<<YR_TECHNO_INFANTRY;
            else if (t=="UNITS") bits|=1<<YR_TECHNO_UNIT;
            else if (t=="BUILDINGS") bits|=1<<YR_TECHNO_BUILDING;
            else if (t=="AIRCRAFT") bits|=1<<YR_TECHNO_AIRCRAFT;
            else return false;
            return true;
        });
    };
    auto targets=mask("DetonateOnAllMapObjects.AffectsTarget",false);
    if (targets==Result::Missing) targets=mask("DetonateOnAllMapObjects.AffectTargets",false);
    auto houses=mask("DetonateOnAllMapObjects.AffectsHouse",true);
    if (houses==Result::Missing) houses=mask("DetonateOnAllMapObjects.AffectHouses",true);
    if (targets!=Result::Applied || houses!=Result::Applied || !r.targets || !r.houses) return;
    auto names=[&](const char* key,auto& dst) {
        return ImpactOverride(c,key,dst,[](auto& namesByType,std::string_view v,unsigned i){
            return namesByType.emplace(Fold(v),int(i)).second;
        });
    };
    if (names("DetonateOnAllMapObjects.AffectTypes",r.includes)==Result::Invalid ||
        names("DetonateOnAllMapObjects.IgnoreTypes",r.excludes)==Result::Invalid) return;
    r.full=c.flag("DetonateOnAllMapObjects.Full",1)!=0;
    r.verses=c.flag("DetonateOnAllMapObjects.RequireVerses",0)!=0;
    h.typed|=!r.includes.empty() || !r.excludes.empty();
    h.rules.emplace(index,std::move(r));
}
int32_t __cdecl WorldDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_WORLD_HIT || e->instance<=0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& h=s.worldBlast;
    const auto& p=e->data.world_hit;
    if (!s.strikeReady || h.rules.empty() || !p.at || p.limit<0 || p.warhead<0 ||
        !s.ops || !s.ops->actor || !s.ops->asset) return YR_B_PASS;
    // With an expired firer the owner may be absent. Keep one generation
    // for the whole borrowed selection, including the unowned case.
    auto generation=e->owner.generation ? e->owner.generation :
        e->actor.generation ? e->actor.generation : e->target.generation;
    if ((e->actor.generation && e->actor.generation!=generation) ||
        (e->target.generation && e->target.generation!=generation)) return YR_B_PASS;
    auto wh=*e;wh.type_index=p.warhead;
    const int id=WarheadOrdinal(s,wh,p.warhead_name);
    const auto it=h.rules.find(id);
    if (it==h.rules.end()) return YR_B_PASS;
    const auto& r=it->second;
    const bool owned=e->owner.generation && e->owner.id>=0 && e->owner.slot>=0;
    const bool facts=r.verses || (owned && r.houses!=15);
    if (facts && (s.ops->struct_size<offsetof(YR_BOperationsV1,target_facts)+sizeof(s.ops->target_facts) ||
        !s.ops->target_facts)) return YR_B_PASS;
    const bool typed=!r.includes.empty() || !r.excludes.empty();
    if (typed && (!s.reader || !s.reader->read)) return YR_B_PASS;
    h.selection.clear();h.buckets.resize(r.includes.size());
    for (auto& bucket:h.buckets) bucket.clear();
    int accepted=0;
    // WORLD_HIT exposes only category slots. Visit each selected category
    // once at detonation, never on a tick. Type lists group matches in
    // configuration order without scanning each category for every type.
    auto collect=[&](unsigned kind,int count) {
        if (!(r.targets&(1<<kind))) return true;
        if (count<0 || count>p.limit) return false;
        for (int i=0;i<count;++i) {
            YR_TechnoRefV1 t{};
            const int ok=p.at(kind,i,&t);
            if (!ok) continue;
            if (ok!=1 || t.kind!=kind || !t.generation || !t.registration ||
                (generation && t.generation!=generation)) return false;
            generation=t.generation;
            YR_BActorStateV1 live{};
            auto& a=live.launcher.base;a.struct_size=sizeof(live);
            if (s.ops->actor(&t,-1,&a)!=1 || a.struct_size<sizeof(live)) return false;
            if (!live.active || live.sinking || live.limbo || a.strength<=0) continue;
            if (a.owner.generation!=generation || a.owner.slot<0 || a.owner.id<0) return false;
            int bin=-1;
            if (typed) {
                YR_TechnoSnapshotV1 snap{};
                if (s.reader->read(&t,YR_TECHNO_ANY_TYPE,&snap)!=YR_TECHNO_OK || snap.type_index<0) return false;
                const auto name=h.types.find(uint64_t(snap.type_index)*4+kind);
                if (name==h.types.end()) return false;
                if (r.excludes.count(name->second)) continue;
                if (!r.includes.empty()) {
                    const auto dest=r.includes.find(name->second);
                    if (dest==r.includes.end()) continue;
                    bin=dest->second;
                }
            }
            if (facts) {
                YR_BTargetDetailsV1 f{};f.base.struct_size=sizeof(f);
                if (s.ops->target_facts(owned ? e->owner : a.owner,nullptr,&t,-1,id,&f.base)!=1 ||
                    f.base.struct_size<(r.verses ? sizeof(f) : sizeof(f.base)) ||
                    f.base.owner.generation!=generation || f.base.owner.id!=a.owner.id ||
                    f.base.owner.slot!=a.owner.slot) return false;
                if (r.verses && !f.verses_nonzero) continue;
                if (owned && r.houses!=15) {
                    int bit=e->owner.id==a.owner.id ? 1 : f.base.allied ? 2 : 4;
                    if (bit!=1 && (r.houses&8) && !(r.houses&bit)) {
                        YR_OwnerInfoV1 owner{};
                        if (!s.reader || s.reader->struct_size<offsetof(YR_TechnoReaderV1,read_owner)+sizeof(s.reader->read_owner) ||
                            !s.reader->read_owner || s.reader->read_owner(&t,&owner)!=YR_TECHNO_OK) return false;
                        if (owner.flags&YR_OWNER_NEUTRAL_ID) bit=8;
                    }
                    if (!(bit&r.houses)) continue;
                }
            }
            if (accepted>=p.limit) return false;
            ++accepted;
            (bin<0 ? h.selection : h.buckets[bin]).push_back(t);
        }
        return true;
    };
    if (!collect(YR_TECHNO_AIRCRAFT,p.aircraft) || !collect(YR_TECHNO_BUILDING,p.buildings) ||
        !collect(YR_TECHNO_INFANTRY,p.infantry) || !collect(YR_TECHNO_UNIT,p.units)) return YR_B_PASS;
    if (!h.buckets.empty()) {
        h.selection.reserve(accepted);
        for (const auto& bucket:h.buckets) h.selection.insert(h.selection.end(),bucket.begin(),bucket.end());
    }
    out->value=r.full ? YR_B_WORLD_FULL : YR_B_WORLD_AREA;
    out->selection=h.selection.empty() ? nullptr : h.selection.data();
    out->count=uint32_t(h.selection.size());
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
