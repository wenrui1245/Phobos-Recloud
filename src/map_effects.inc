// SPDX-License-Identifier: GPL-3.0-or-later
// Native indices include Darkness at 7. Compare text only at bind time.
bool BindCrates(MapEffects::Rule& r,const Rules& c) {
    static constexpr const char* names[]{"Money","Unit","HealBase","Cloak","Explosion","Napalm",
        "Squad","Darkness","Reveal","Armor","Speed","Firepower","ICBM","Invulnerability",
        "Veteran","IonStorm","Gas","Tiberium","Pod"};
    float sum=0;
    for (unsigned i=0;i<=256;++i) {
        char key[64]{},name[64]{};
        sprintf_s(key,"SpawnsCrate%u.Type",i);
        auto result=c.text(key,name);
        if (!i && result==Result::Missing) result=c.text("SpawnsCrate.Type",name);
        if (result==Result::Missing) break;
        if (result!=Result::Applied || i==256) return false;
        int id=0;
        while (id<19 && _stricmp(name,names[id])) ++id;
        if (id==19) return false;
        int weight=1;
        auto read=[&](const char* field) {
            return YRpp::Ini::Read<48>(c.ini,c.section,field,YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view v){return Text::ParseInt(v,weight) && weight>=0;});
        };
        sprintf_s(key,"SpawnsCrate%u.Weight",i);
        auto status=read(key);
        if (!i && status==Result::Missing) status=read("SpawnsCrate.Weight");
        if (status==Result::Invalid) return false;
        sum+=float(weight);
        r.crates.push_back({sum,id});
    }
    if (sum<=0) return false;
    // Preserve Mix float division and strict comparison at exact boundaries.
    for (auto& item:r.crates) item.end/=sum;
    return true;
}
void BindMapEffects(State& s,const Rules& c,int index) {
    auto& m=s.mapEffects;
    if (!m.shape && !m.map) return;
    MapEffects::Rule r;
    if (m.shape) {
        if (c.flag("CellSpread.Cylinder",0)) r.shape|=YR_B_BLAST_CYLINDER;
        if (!c.flag("AffectsGround",1)) r.shape|=YR_B_BLAST_SKIP_GROUND;
        if (!c.flag("AffectsAir",1)) r.shape|=YR_B_BLAST_SKIP_AIR;
    }
    auto& d=r.defaults;
    if (m.map) {
        r.reduce=c.flag("ReduceTiberium",0)!=0;
        if (c.flag("LightChanging",0) && c.flag("ApplyPerTargetEffectsOnDetonate",
            Rules{c.ini,"CombatDamage"}.flag("ApplyPerTargetEffectsOnDetonate",1))) {
            // A negative map value cancels the rules override. The ABI has one keep sentinel.
            const auto component=[&](const char* key) {
                const int value=c.number(key,-1,INT32_MIN,INT_MAX/10);
                return value<0 ? -1 : value;
            };
            d.ambient=component("SetAmbientLight");
            d.red=component("SetAmbientRed");
            d.green=component("SetAmbientGreen");
            d.blue=component("SetAmbientBlue");
        }
        if (!BindCrates(r,c)) r.crates.clear();
    }
    if (r.shape || r.reduce || d.ambient>=0 || d.red>=0 || d.green>=0 || d.blue>=0 || !r.crates.empty())
        m.rules.emplace(index,std::move(r));
}
int32_t __cdecl MapDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        (e->stage!=YR_B_MAP_IMPACT && e->stage!=YR_B_BLAST_SHAPE)) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& m=s.mapEffects;
    if (!s.strikeReady || m.rules.empty()) return YR_B_PASS;
    const bool shape=e->stage==YR_B_BLAST_SHAPE;
    const auto it=m.rules.find(WarheadOrdinal(s,*e,shape ? e->data.hit_policy.warhead : e->data.map_impact.warhead));
    if (it==m.rules.end()) return YR_B_PASS;
    const auto& r=it->second;
    if (shape) {
        if (!r.shape) return YR_B_PASS;
        out->value=r.shape;return YR_B_SET;
    }
    auto next=r.defaults;
    const auto& h=e->data.map_impact;
    if (r.reduce && h.damage>=0) next.ore=h.damage/10;
    if (!r.crates.empty() && e->owner.generation && e->owner.slot>=0 && e->owner.id>=0 && h.crate_count>0) {
        if (e->current!=YR_B_ROLLS_READY) {
            out->map_change=nullptr;out->value=YR_B_REQUEST_ROLLS;return YR_B_STOP;
        }
        if (h.roll>=0. && h.roll<1.) {
            const auto item=std::upper_bound(r.crates.begin(),r.crates.end(),h.roll,
                [](double v,const MapEffects::Choice& c){return v<c.end;});
            if (item!=r.crates.end() && item->type<h.crate_count) next.crate=item->type;
        }
    }
    if (next.ore<0 && next.crate<0 && next.ambient<0 && next.red<0 && next.green<0 && next.blue<0) return YR_B_PASS;
    out->vz=YR_B_WIDE;m.reply=next;out->map_change=&m.reply;out->value=1;return YR_B_SET;
} catch (...) {return YR_B_PASS;}
