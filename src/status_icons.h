// SPDX-License-Identifier: GPL-3.0-or-later
// Private callbacks included by simulation_rules.cpp. The host authorizes
// the visible object and owns all surfaces, resources and drawing.
int32_t __cdecl Bar(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_BAR_LOCAL || !e->actor.registration || !e->actor.generation || e->actor.id<=0 ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING)
        return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& bar=e->data.bar_local;
    const bool show=e->kind==YR_B_BAR_SHOW;
    if (!s.reader || !s.reader->read || bar.strength<=0 || (show ? (bar.length || s.permanentBars.empty()) :
        (!s.extendedBar || e->kind!=YR_B_BAR_FILL || bar.length<=0 || bar.length>0x1fffffff))) return YR_B_PASS;
    YR_TechnoSnapshotV1 obj{};
    if (s.reader->read(&e->actor,YR_TECHNO_ANY_TYPE,&obj)!=YR_TECHNO_OK ||
        obj.type_index<0 || obj.strength<=0) return YR_B_PASS;
    auto key=uint64_t(obj.type_index)*4+e->actor.kind;
    if (s.hiddenBars.contains(key)) return YR_B_PASS;
    if (show) {
        if (!s.permanentBars.contains(key)) return YR_B_PASS;
        out->value=1;
    } else {
        PhobosHealth::Fill fill;
        if (!PhobosHealth::fill(bar.strength,bar.maximum,bar.length,fill)) return YR_B_PASS;
        int packed=YR_BarFill(fill.count,fill.translucency);
        if (!YR_BarFillValid(packed,bar.length)) return YR_B_PASS;
        out->value=packed;
    }
    return YR_B_SET;
}

int32_t __cdecl StatusIcons(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept try {
    if (!local.icons || !user || !e || e->struct_size<sizeof(*e) || e->stage!=YR_B_VISIBLE_ART ||
        e->tick<0 || !e->actor.registration || !e->actor.generation || e->actor.id<=0 ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING ||
        (local.selected && !(e->kind&(YR_B_MARKER_SELECTED|YR_B_MARKER_HOVER)))) return YR_B_PASS;
    const auto* art=e->data.visible_art;
    const auto& s=*static_cast<const State*>(user);
    if (!art || art->struct_size<sizeof(*art) || !art->stamp || !s.ops || !s.ops->effect_layer ||
        ((art->flags&YR_B_ART_BOUNDS) && art->left>=art->right)) return YR_B_PASS;
    YR_BLayerV1 total{sizeof(total)};
    if (s.ops->effect_layer(&e->actor,-1,&total)!=1 || total.struct_size<sizeof(total) ||
        !total.count || total.count>1048576) return YR_B_PASS;
    enum { Fire,Armor,Range,Rof,Speed,Stats };
    unsigned sign[Stats]{};
    auto add=[&](int stat,double diff) {sign[stat]|=diff>0. ? 1u : diff<0. ? 2u : 0u;};
    // Only this visible actor. Opposing signs survive independently and
    // cannot be recovered from the aggregate multiplier. Cache the local
    // weapon slots once, and only if a range-changing layer is present.
    // Native x64 Actor accepts slots 0..126. Store ordinals rather
    // than pointers: 127 entries still fit in the old 1024-byte budget.
    struct Slot {int range,index;};
    Slot slots[127];
    static_assert(sizeof(slots)<=1024);
    int used=0;
    bool sampled=false;
    for (unsigned i=0;i<total.count;++i) {
        YR_BLayerArmorV1 timing{};
        auto& layer=timing.base;
        layer.base.struct_size=sizeof(timing);
        if (s.ops->effect_layer(&e->actor,i,&layer.base)!=1 || layer.base.struct_size<sizeof(layer) ||
            layer.base.count!=total.count || !std::memchr(layer.base.name,0,sizeof(layer.base.name)))
            return YR_B_PASS; // Never stamp signs from a partially retired layer list.
        if (layer.state!=YR_B_LIVE_LAYER) continue;
        const auto* cfg=PhobosAttach::IconPolicy(layer.base.name);
        if (!cfg) continue;
        add(Fire,layer.firepower-1.);
        // A real hit restarts the armor timer independently of activation.
        // Missing or unknown clocks suppress only delayed armor.
        if (!cfg->delayedArmor || (layer.base.struct_size>=sizeof(timing) &&
            timing.known==1 && timing.remaining==0)) add(Armor,layer.armor-1.);
        add(Rof,1.-layer.rof);
        if (e->actor.kind!=YR_TECHNO_BUILDING) add(Speed,layer.speed-1.);
        if (sign[Range]==3 || (cfg->factor==1. && cfg->extra==0.)) continue;
        if (!sampled) {
            sampled=true;
            if (art->flags&YR_B_ART_OCCUPY) slots[used++]={art->occupy_range,-1};
            else if (unsigned(art->weapon_slots)<=std::size(slots) && s.ops->actor && s.ops->asset) {
                for (int j=0;j<art->weapon_slots;++j) {
                    YR_BActorV1 weapon{sizeof(weapon)};
                    if (s.ops->actor(&e->actor,j,&weapon)!=1 || weapon.weapon<0 || weapon.range==-512) continue;
                    const int index=s.ops->asset(e->actor.generation,YR_TYPE_WEAPON,nullptr,weapon.weapon);
                    if (index>=0 && unsigned(index)<s.weapons.size() && !s.weapons[index].empty())
                        slots[used++]={weapon.range,index};
                }
            }
        }
        for (int j=0;j<used && sign[Range]!=3;++j) {
            const auto [original,index]=slots[j];
            const auto* name=index<0 ? nullptr : s.weapons[index].c_str();
            if (original==-512 || (!cfg->allow.empty() && (!name || !cfg->allow.contains(name))) ||
                (name && cfg->deny.contains(name))) continue;
            int range=int(std::clamp(original*cfg->factor,double(INT_MIN),double(INT_MAX)));
            add(Range,(std::max)(0.,range+256.*cfg->extra)-original);
        }
    }
    // Fixed five stats, both sides. No retained resources or RNG.
    static constexpr const char* shapes[Stats][2]={
        {"aefirp.shp","aefirm.shp"},{"aearmp.shp","aearmm.shp"},{"aerngp.shp","aerngm.shp"},
        {"aerofp.shp","aerofm.shp"},{"aespdp.shp","aespdm.shp"}};
    const int half=e->actor.kind==YR_TECHNO_INFANTRY ? 10 : 33;
    int64_t left=int64_t(e->position.x)-half,right=int64_t(e->position.x)+half;
    if (art->flags&YR_B_ART_BOUNDS) {
        if (art->flags&YR_B_ART_VOXEL) {
            left=(std::min)(left,int64_t(art->left));right=(std::max)(right,int64_t(art->right));
        } else {left=art->left;right=art->right;}
    }
    YR_BLocalShapeV1 shape{sizeof(shape)};
    strcpy_s(shape.palette,"aestat.pal");shape.frame=e->tick/3;
    for (unsigned side=0;side<2;++side) {
        const auto bit=1u<<side;
        int count=0;
        for (auto mask:sign) if (mask&bit) ++count;
        if (!count) continue;
        const int64_t gap=8LL+(std::max)(0,local.x);
        const auto x=side ? right+gap : left-gap;
        if (x<INT_MIN || x>INT_MAX) continue;
        shape.x=int(x);
        int64_t y=int64_t(e->position.y)+local.y-8*(count-1);
        for (int k=0;k<Stats;++k) if (sign[k]&bit) {
            if (y>=7 && y<=INT_MAX) {
                shape.y=int(y);strcpy_s(shape.image,shapes[k][side]);
                art->stamp(&shape);
            }
            y+=16;
        }
    }
    return YR_B_PASS;
} catch (...) {return YR_B_PASS;}
