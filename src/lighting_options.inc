// SPDX-License-Identifier: GPL-3.0-or-later
namespace Light {
int Pack(int rgb) noexcept {
    return ((rgb>>8)&0xf800)|((rgb>>5)&0x07e0)|((rgb>>3)&31);
}
void Override(Lighting& l,int id,const Rules& wh) {
    auto r=l.base;
    r.level=wh.number("CombatLightDetailLevel",r.level,0,INT_MAX);
    r.check=wh.flag("CombatLightDetailLevel.CheckColored",r.check);
    r.chance=wh.real("CombatLightChance",1.,0.,1.);
    r.black=wh.flag("CLIsBlack",0);
    if (r.level!=l.base.level || r.check!=l.base.check || r.chance!=1. || r.black)
        l.flashes.emplace(id,r);
}
void Bind(State& s,const Rules& c,int kind,int index) noexcept {
    auto& l=s.lighting;
    const auto key=uint64_t(index)*4+kind;
    try {
        if (!l.bound) {
            const Rules av{c.ini,"AudioVisual"};
            l.rgb8=av.flag("ColorAddUse8BitRGB",0)!=0;
            l.fixedVoxel=av.flag("UseFixedVoxelLighting",-1);
            l.smudgeInterval=av.number("SmudgeUpdateTime",0,0,INT_MAX);
            l.altitude.bind(c.ini);
            l.force=int(1000*av.real("ForceShield.ExtraTintIntensity",0,-4,4));
            l.iron=int(1000*av.real("IronCurtain.ExtraTintIntensity",0,-4,4));
            l.base.level=av.number("CombatLightDetailLevel",-1,0,INT_MAX);
            l.base.check=av.flag("CombatLightDetailLevel.CheckColored",-1);
            // Validate a complete layer before replacing a usable rules vector.
            YRpp::Ini::Read<256>(c.ini,"AudioVisual","VoxelLightSource",
                YR_INI_RULES,YR_INI_MAP,[&](std::string_view text) {
                    const auto a=text.find(',');
                    if (a==text.npos) return false;
                    const auto b=text.find(',',a+1);
                    if (b==text.npos) return false;
                    double x{},y{},z{};
                    if (!Text::ParseReal(text.substr(0,a),x) || !Text::ParseReal(text.substr(a+1,b-a-1),y) ||
                        !Text::ParseReal(text.substr(b+1),z) || !std::isfinite(x) || !std::isfinite(y) ||
                        !std::isfinite(z)) return false;
                    const auto scale=std::max({std::abs(x),std::abs(y),std::abs(z)});
                    if (!(scale>0.)) return false;
                    const auto component=[scale](double v){return int(std::round(v/scale*1000000.));};
                    l.light[0]=component(x);l.light[1]=component(y);l.light[2]=component(z);
                    l.direction=true;
                    return true;
                });
            l.bound=true;
        }
        // A valid colour can trigger a further house-mask read.
        Lighting::Tint row;
        row.delta=int(1000*c.real("Tint.Intensity",0,-4,4));
        YRpp::Ini::Read<96>(c.ini,c.section,"Tint.Color",YR_INI_RULES,YR_INI_MAP,[&](auto v) {
            int32_t rgb[3]{};
            if (!Text::ParseRGB(v,rgb)) return false;
            row.rgb=Pack((rgb[0]<<16)|(rgb[1]<<8)|rgb[2]);return true;
        });
        if ((row.rgb || row.delta) && PhobosCargo::Houses(c,"Tint.VisibleToHouses",row.mask) && row.mask && s.colorize)
            l.rows.insert_or_assign(key,row);
        else l.rows.erase(key);
    } catch (...) {l.rows.erase(key);}
}
int32_t __cdecl Event(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out)) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& l=s.lighting;
    if (!l.bound) return YR_B_PASS;
    if (e->stage==YR_B_SMUDGE_STAMP && s.smudgeStamp && e->kind==8) {
        out->value=l.smudgeInterval;return YR_B_SET;
    }
    if (e->stage==YR_B_ART_LOCAL && s.localArt) {
        if (e->kind==8 && l.fixedVoxel>=0) {out->value=l.fixedVoxel;return YR_B_SET;}
        if (e->kind>=3 && e->kind<=6 && l.direction) {
            out->value=e->kind==3 ? 1 : l.light[e->kind-4];return YR_B_SET;
        }
        if ((e->kind!=1 && e->kind!=2) || e->type_index<0) return YR_B_PASS;
        const auto& rows=e->kind==1 ? s.ground.types : s.ground.overlays;
        auto it=rows.find(e->type_index);
        if (it==rows.end() || it->second.remap || !*it->second.palette) return YR_B_PASS;
        out->value=1;out->count=YR_B_PALETTE_FILE;out->owner.slot=0;
        out->palette_file=it->second.palette;return YR_B_SET;
    }
    if (e->stage==YR_B_LIGHT_STYLE && s.lightStyle) {
        const auto& p=e->data.scene;
        if (p.frame<0 || unsigned(p.brightness)>1 || unsigned(p.layer)>1) return YR_B_PASS;
        const auto* choice=&l.base;
        if (s.strikeReady && p.type_name && !l.flashes.empty()) {
            auto name=s.warheadIndex.find(p.type_name);
            if (name!=s.warheadIndex.end()) {
                auto it=l.flashes.find(name->second);
                if (it!=l.flashes.end()) choice=&it->second;
            }
        }
        const auto& v=*choice;
        if (v.level<0 && v.check<0 && !v.black && v.chance==1.) return YR_B_PASS;
        const bool show=(p.brightness && p.frame>=std::max(0,v.level)) || (v.check!=1 && (p.flags&15));
        out->value=!show || v.chance==0. ? 0 : v.black ? 2 : 1;
        // LIGHT_STYLE owns the visual sample. Never sample scenario RNG.
        out->vx=show ? 1.-v.chance : 0.;
        return YR_B_SET;
    }
    if (!e->actor.generation || !e->actor.registration || e->type_index<0 ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING || unsigned(e->original)>65535) return YR_B_PASS;
    if (e->stage==YR_B_TINT && s.tint && l.rgb8) {
        const auto& t=e->data.tint;
        int color=0;
        const auto add=[&](unsigned flag,int rgb) {
            if (!(t.flags&flag)) return true;
            if (unsigned(rgb)>0xffffff) return false;
            color|=Pack(rgb);return true;
        };
        if (!t.flags || (t.flags&~15u) || !add(YR_B_IRON,t.iron) || !add(YR_B_FORCE,t.force) ||
            !add(YR_B_BERSERK,t.berserk) || !add(YR_B_AIRSTRIKE,t.airstrike)) return YR_B_PASS;
        out->value=color;return YR_B_SET;
    }
    if (e->stage!=YR_B_COLORIZE || !s.colorize || e->kind<YR_B_COLOR_SHP ||
        e->kind>YR_B_COLOR_ATTACHMENT) return YR_B_PASS;
    const auto& c=e->data.color;
    if ((c.effects.flags&~15u) || unsigned(c.observer)>1 || unsigned(c.allied)>1) return YR_B_PASS;
    int rgb=e->original;
    int delta=c.effects.flags&YR_B_FORCE ? l.force : c.effects.flags&YR_B_IRON ? l.iron : 0;
    if (!l.rows.empty()) {
        const auto it=l.rows.find(uint64_t(e->type_index)*4+e->actor.kind);
        if (it!=l.rows.end()) {
            const auto& r=it->second;
            const unsigned view=c.observer || c.player_slot<0 || c.owner_slot<0 ? 0 :
                c.player_slot==c.owner_slot ? 1 : c.allied ? 2 : 4;
            if (r.mask==15 || (view&r.mask)) {rgb|=r.rgb;delta+=r.delta;}
        }
    }
    if (!delta && rgb==e->original) return YR_B_PASS;
    out->value=rgb;out->dx=std::clamp(delta,-4000,4000);return YR_B_SET;
}
}
