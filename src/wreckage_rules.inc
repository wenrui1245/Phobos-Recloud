// SPDX-License-Identifier: GPL-3.0-or-later
// Pure immutable rules: pending death plans and wreck status live in the host
// Techno save layout. No dead-object reference or borrowed INI is retained here.
namespace Wreckage {
void Bind(State& s,const Rules& c,int kind,int index) noexcept try {
    auto& w=s.wreckage;
    if (!w.bound) {
        const Rules general{c.ini,"General"};
        w.enabled=general.flag("EnableWreckageSpawn",0)!=0;
        w.health=general.real("WreckageInitialHealthPercent",.1,-DBL_MAX,DBL_MAX);
        if (w.enabled && s.api->catalog) {
            // One configuration pass over four public catalogs is required to
            // resolve forward and cross-category WreckageType names.
            for (int k=0;k<4;++k) {
                const int n=s.api->catalog(k,-1,nullptr,0);
                if (n<0 || n>INT_MAX/4) continue;
                for (int i=0;i<n;++i) {
                    char id[128]{};
                    if (s.api->catalog(k,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
                    auto pair=w.names.emplace(Fold(id),i*4+k);
                    if (!pair.second) pair.first->second=-1;
                }
            }
        }
        w.bound=true;
    }
    const auto key=uint64_t(index)*4+kind;
    w.rows.erase(key);
    if (!w.enabled) return;
    WreckageRules::Row row;
    const auto status=Model::list(c,"WreckageType",YR_INI_RULES,YR_INI_MAP,row.types,
        [&](std::string_view name,int& value) {
            const auto it=w.names.find(Fold(YRpp::Ini::Trim(name)));
            if (it==w.names.end() || it->second<0) return false;
            value=it->second;return true;
        });
    (void)status;
    if (row.types.empty() || row.types.size()>65536) return;
    row.health=c.real("WreckageInitialHealthPercent",w.health,-DBL_MAX,DBL_MAX);
    row.flags=int(c.flag("WreckageDeactive",1)!=0)|
        (int(c.flag("WreckageMarkUp",1)!=0)<<1)|(int(c.flag("WreckageSwapLocomotor",0)!=0)<<2);
    row.water=c.flag("WreckageLeaveOnWater",0)!=0;row.air=c.flag("WreckageLeaveInAir",0)!=0;
    char owner[64]{};
    if (c.text("WreckageOwner",owner)==Result::Applied) {
        const auto text=Fold(owner);
        if (text=="INVOKER" || text=="KILLER") row.owner=1;
        else if (text=="CIVILIAN") row.owner=4;
        else if (text=="SPECIAL") row.owner=5;
        else if (text=="NEUTRAL") row.owner=6;
    }
    w.rows.emplace(key,std::move(row));
} catch (...) {s.wreckage.rows.erase(uint64_t(index)*4+kind);}
int Event(State& s,const YR_BEventV1& e,YR_BReplyV1& out) noexcept {
    const auto& w=s.wreckage;
    if ((e.kind==10 || e.kind==22) && e.data.scene.resource>=0 && (!s.ops || !s.ops->asset))
        return YR_B_PASS;
    const int warhead=(e.kind==10 || e.kind==22) && s.ops && s.ops->asset && e.data.scene.resource>=0 ?
        s.ops->asset(e.actor.generation,YR_TYPE_WARHEAD,nullptr,e.data.scene.resource) : -1;
    if (e.kind==22) {
        if (!w.activate.contains(warhead)) return YR_B_PASS;
        out.value=1;return YR_B_SET;
    }
    if (!w.enabled || !e.actor.registration || !e.actor.generation || e.type_index<0) return YR_B_PASS;
    const auto it=w.rows.find(uint64_t(e.type_index)*4+e.actor.kind);
    if (it==w.rows.end()) return YR_B_PASS;
    const auto& r=it->second;const auto& v=e.data.scene;
    if (e.kind==10) {
        // Apply the original water/air gates before selecting a replacement.
        out.value=w.suppress.contains(warhead) || (v.layer==2 && !r.water) ||
            ((v.flags&2) && !r.air) ? 0:int(r.types.size());
        return YR_B_SET;
    }
    if (unsigned(v.palette)>=r.types.size()) return YR_B_PASS;
    const int type=r.types[v.palette];
    switch (e.kind) {
    case 12:out.value=type%4;break;
    case 13:out.value=type/4;break;
    case 16:out.value=int(std::clamp(double(e.original)*r.health,double(INT_MIN),double(INT_MAX)));break;
    case 17:out.value=r.flags;break;
    case 21:out.value=r.owner;break;
    default:return YR_B_PASS;
    }
    return YR_B_SET;
}
}
