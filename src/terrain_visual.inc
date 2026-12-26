// SPDX-License-Identifier: GPL-3.0-or-later
int TerrainSound(State& s,const Rules& type,const char* key) {
    char sound[96]{};
    if (type.text(key,sound)!=Result::Applied) return -1;
    IndexEffectSounds(s);
    const auto it=s.grinderSounds.find(sound);
    return it==s.grinderSounds.end() ? -1 : it->second;
}
void BindGround(State& s,GroundOptions::Table& table,int index,const Rules& c,bool overlay) {
    GroundOptions::Entry row;
    row.ignore=c.flag("IgnoredByMouse",0);
    char image[128]{};
    const PhobosVisual::Art art{{c.ini,c.text("Image",image)==Result::Applied ? image : c.section}};
    char stem[25]{};
    if (art.r.text("Palette",stem,YR_INI_ART,YR_INI_ART)==Result::Applied &&
        std::string_view(stem).find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==std::string_view::npos) {
        std::snprintf(row.palette,sizeof(row.palette),"%s~~~.pal",stem);
        row.remap=art.flag("PaletteRemap",true);
    }
    if (overlay) {
        row.z=art.number("ZAdjust",-4096,4096);
        if (!row.ignore && !row.z && !*row.palette) return;
    } else {
        row.animated=c.flag("IsAnimated",0);
        row.damaged=c.flag("HasDamagedFrames",0);
        row.crumble=c.flag("HasCrumblingFrames",0);
        if (row.animated) row.length=c.number("AnimationLength",0,1,32767);
        YRpp::Ini::Read<80>(c.ini,c.section,"MinimapColor",YR_INI_RULES,YR_INI_MAP,[&](auto v) {
            int32_t rgb[3]{};
            if (!Text::ParseRGB(v,rgb)) return false;
            row.color=(rgb[0]<<16)|(rgb[1]<<8)|rgb[2];return true;
        });
        if (s.ground.sound) row.sound=TerrainSound(s,c,"DestroySound");
        if (s.ground.fallSound && row.crumble) row.fallSound=TerrainSound(s,c,"CrumblingSound");
        char name[128]{};
        if (s.ground.destroy && c.text("DestroyAnim",name)==Result::Applied && !std::strchr(name,',')) {
            const auto it=s.animNames.find(Fold(name));
            if (it!=s.animNames.end()) row.anim=it->second;
        }
        if (!row.ignore && !row.damaged && !row.animated && !row.crumble && !*row.palette &&
            row.sound<0 && row.anim<0 && row.color<0) return;
    }
    table.emplace(index,row);
}
void BindOverlays(State& s,const YR_SidebarConfigV2& ini) {
    auto& g=s.ground;
    if (!s.api->catalog || g.bound) return;
    g.bound=true;
    const Rules av{ini,"AudioVisual"};
    g.yellow=av.real("ConditionYellow.Terrain",av.real("ConditionYellow",0.5,0,1),0,1);
    if (!g.overlay && !s.visuals.sprite && !s.input.pointer && !s.localArt) return;
    const int count=s.api->catalog(YR_CATALOG_OVERLAY,-1,nullptr,0);
    if (count<=0 || count>65536) return;
    // Only a forward catalog exists. One configuration walk builds a
    // sparse index so overlay and palette draws never query INI.
    GroundOptions::Table rows;
    for (int i=0;i<count;++i) {
        char name[128]{};
        if (s.api->catalog(YR_CATALOG_OVERLAY,i,name,sizeof(name))==1 && name[0] && !name[127])
            BindGround(s,rows,i,Rules{ini,name},true);
    }
    g.overlays.swap(rows);
}
int32_t __cdecl GroundEvent(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->type_index<0 || (e->kind!=YR_B_GROUND && e->kind!=0)) return YR_B_PASS;
    const auto& g=static_cast<State*>(user)->ground;
    const bool overlay=e->kind==0;
    const auto& rows=overlay ? g.overlays : g.types;
    const auto it=rows.find(e->type_index);
    if (it==rows.end()) return YR_B_PASS;
    const auto& p=it->second;
    YR_BReplyV1 r{sizeof(r)};
    if (e->stage==YR_B_SPRITE) {
        const auto& v=e->data.picture;
        if (unsigned(v.frame)>65535) return YR_B_PASS;
        r.value=v.frame;
        if (*p.palette && (!p.remap || unsigned(v.palette)<65535)) {
            r.count=YR_B_PALETTE_FILE;r.palette_file=p.palette;
            r.owner.slot=p.remap ? v.palette+1 : 0;
        }
        if (!overlay && !(e->position.z&1) && p.damaged && v.maximum>0 && v.health>0) {
            const bool yellow=double(v.health)/v.maximum<=g.yellow;
            if (!p.animated) r.value=yellow ? 1 : 0;
            else if (yellow) {
                const int available=(e->position.z&2) && v.image>0 ? v.image/2 : 0;
                const int groups=1+int(p.damaged);
                const int length=p.length ? p.length : available/groups;
                if (length>0 && v.frame<length && length*2<=available) r.value+=length;
            }
        }
        if (!r.count && r.value==v.frame) return YR_B_PASS;
    } else if (overlay) {
        if (e->stage!=YR_B_OVERLAY || !p.z || e->original< -4096 || e->original>4096) return YR_B_PASS;
        r.value=e->original-p.z;
        if (r.value< -4096 || r.value>4096) return YR_B_PASS;
    } else {
        const auto& d=e->data.scene;
        switch (e->stage) {
        case YR_B_MINIMAP:r.value=p.color;break;
        case YR_B_BREAK_ANIM:r.value=p.anim;break;
        case YR_B_BREAK_SOUND:r.value=p.sound;break;
        case YR_B_CRUMBLE_SOUND:r.value=p.fallSound;break;
        case YR_B_TERRAIN_CYCLE:
        case YR_B_CRUMBLE: {
            const bool cycle=e->stage==YR_B_TERRAIN_CYCLE;
            if (cycle && (!p.animated || (d.flags!=0 && d.flags!=2))) return YR_B_PASS;
            if (cycle && d.flags==2) {r.value=1;break;}
            if (d.frame<2 || d.frame%2 || (!cycle && !p.crumble)) return YR_B_PASS;
            const int available=d.frame/2,groups=1+int(p.damaged);
            const int length=!p.animated ? 1 : p.length ? p.length : available/groups;
            if (length<=0 || length>available/groups) return YR_B_PASS;
            // Mix stores normal/damaged loops first, then a transition frame,
            // then the crumble sequence. Static art always begins crumbling at 1.
            const int first=p.animated ? length*groups+1 : 1;
            r.value=cycle ? length : d.flags==2 ? available-first-int(!p.animated && p.damaged) : first;
            if (!cycle && (first>=available || r.value<=0)) return YR_B_PASS;
            if (!cycle && d.flags==2) r.count=0x43524d31u; // CRUMBLE duration reply v1 (CRM1).
            break;
        }
        default:return YR_B_PASS;
        }
        if (r.value<0) return YR_B_PASS;
    }
    *out=r;return YR_B_SET;
}
