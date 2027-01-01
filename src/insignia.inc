// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Techno/Body.Visuals.cpp:359-379. Resolve at type binding. The
// inherited badge retains the host's visibility, sheet and palette checks.
std::array<int32_t,3> BadgeFrames(const Rules& c,BadgeStyle& style) {

    std::array<int32_t,3> list{-1,-1,-1};
    const auto parse=[&](std::string_view value) {
        std::array<int32_t,3> staged{};
        uint32_t used{};
        if (!YRpp::Ini::List(value,staged,used,[](auto v,int32_t& n) {
            return YRpp::Ini::Integer(v,n) && n>=-1 && n<=32767;
        }) || used!=3) return false;
        list=staged;
        return true;
    };
    const int base=c.number("InsigniaFrame",-1,-1,32767);
    YRpp::Ini::Read<128>(c.ini,c.section,"InsigniaFrames",YR_INI_RULES,YR_INI_MAP,parse);
    const auto rank=[&](const char* tag,int slot) {
        const int frame=c.number(tag,base,-1,32767);
        style.explicitFrames[slot]=frame;
    };
    rank("InsigniaFrame.Rookie",0);
    rank("InsigniaFrame.Veteran",1);
    rank("InsigniaFrame.Elite",2);
    return list;
}
bool BadgeFile(const char* src,char (&out)[32],bool pal) noexcept {
    if (!src || !*src || strpbrk(src,"/\\:*?\"<>|")) return false;
    const char* dot=strchr(src,'.');
    const size_t n=strlen(src);
    // Mix accepts both the short name and a complete .shp basename.
    // Keep the single-extension restriction and the fixed ABI buffer.
    if (dot) {
        if (dot==src || _stricmp(dot,pal ? ".pal" : ".shp") || n>=sizeof(out)) return false;
    } else if (pal || n+5>sizeof(out)) return false;
    std::memcpy(out,src,n+1);
    if (!dot) std::memcpy(out+n,".shp",5);
    return true;
}
void ReadBadgeStyle(const Rules& c,BadgeStyle& style) {
    style.frames=BadgeFrames(c,style);
    char image[32]{},pal[32]{};
    c.text("Insignia",image);
    c.text("InsigniaPalette",pal);
    const auto rank=[&](int i,const char* shp,const char* palette) {
        auto& f=style.files[i];
        f.struct_size=sizeof(f);
        char custom[32]{},tint[32]{};
        const auto picture=c.text(shp,custom)==Result::Applied ? custom:image;
        const auto color=c.text(palette,tint)==Result::Applied ? tint:pal;
        BadgeFile(picture,f.image,false);
        BadgeFile(color,f.palette,true);
    };
    rank(0,"Insignia.Rookie","InsigniaPalette.Rookie");
    rank(1,"Insignia.Veteran","InsigniaPalette.Veteran");
    rank(2,"Insignia.Elite","InsigniaPalette.Elite");
}
// Only for an actual reference. Collect registry keys first (no reentry),
// then bind once. Public SDK has no reverse registry index.
void BadgeRegistry(BadgeIndex& db,const YR_SidebarConfigV2& cfg) {
    db.bound=true;
    if (!db.keys || !db.keys->keys) return;
    struct Keys {std::vector<std::string> list;bool invalid{};} keys;
    const auto collect=[](void* ctx,const char* key) noexcept {
        auto& k=*static_cast<Keys*>(ctx);
        if (k.invalid) return;
        if (!key || !*key || strnlen(key,128)>=128) {k.invalid=true;return;}
        try {k.list.emplace_back(key);} catch (...) {k.invalid=true;}
    };
    db.keys->keys(cfg.context,YR_INI_RULES,"InsigniaTypes",collect,&keys);
    db.keys->keys(cfg.context,YR_INI_MAP,"InsigniaTypes",collect,&keys);
    if (keys.invalid) return;
    const Rules table{cfg,"InsigniaTypes"};
    for (const auto& key:keys.list) {
        char id[128]{};
        if (table.text(key.c_str(),id)!=Result::Applied || !_stricmp(id,"<none>")) continue;
        auto [it,fresh]=db.styles.try_emplace(id);
        if (fresh) ReadBadgeStyle(Rules{cfg,id},it->second);
    }
}
// Only enumerate keys for types which can actually change presentation.
// No probes for unconfigured slots: a vehicle may have sparse weapon indices
// or a high capacity. Key enumeration cannot reenter the configuration view.
void BindBadgeModes(BadgeIndex& db,const Rules& c,uint64_t key) {
    db.modes.erase(key);
    if (!db.keys || !db.keys->keys) return;
    const int capacity=c.number("Passengers",0,0,INT_MAX);
    const bool gunner=c.flag("Gunner",0)!=0;
    if (!capacity && !gunner) return;
    struct Tags {
        std::map<int,std::string> slots;
        bool failed{};
        int capacity;
        bool gunner;
    } tags{{},false,capacity,gunner};
    const auto collect=[](void* ctx,const char* name) noexcept {
        auto& t=*static_cast<Tags*>(ctx);
        if (t.failed || !name || _strnicmp(name,"Insignia",8)) return;
        const auto* dot=strchr(name,'.');
        if (!dot) return;
        const bool weapon=!_strnicmp(dot,".Weapon",7);
        if (weapon ? !t.gunner : (!t.capacity || _strnicmp(dot,".Passengers",11))) return;
        const char* first=dot+(weapon ? 7:11);
        const char* end=first+strcspn(first,".");
        int n=-1;
        auto result=std::from_chars(first,end,n);
        if (result.ec!=std::errc{} || result.ptr!=end ||
            (weapon ? n<=0 : n<0 || n>t.capacity)) return;
        try {t.slots.try_emplace(weapon ? -n:n,dot,size_t(end-dot));}
        catch (...) {t.failed=true;}
    };
    db.keys->keys(c.ini.context,YR_INI_RULES,c.section,collect,&tags);
    db.keys->keys(c.ini.context,YR_INI_MAP,c.section,collect,&tags);
    if (tags.failed || tags.slots.empty()) return;
    BadgeModes modes;
    modes.capacity=capacity;
    modes.bySize=c.flag("Passengers.BySize",1)!=0;
    for (auto& [slot,suffix]:tags.slots) {
        struct Source {const Rules& rule;const std::string& suffix;} source{c,suffix};
        const YR_SidebarConfigV2 view{"",&source,[](void* raw,uint32_t layer,const char* section,
            const char* field,char* dst,uint32_t size)->int32_t {
            const auto& src=*static_cast<const Source*>(raw);
            const auto& v=src.rule.ini;
            const auto pos=strcspn(field,".");
            char buffer[96]{};
            const auto n=snprintf(buffer,sizeof(buffer),"%.*s%s%s",int(pos),field,src.suffix.c_str(),field+pos);
            return n>0 && n<int(sizeof(buffer)) ? v.read(v.context,layer,section,buffer,dst,size):0;
        },nullptr};
        Rules r{view,c.section};
        char id[128]{};
        auto& style=modes.slots[slot];
        if (slot>=0) modes.passengers=true;
        if (r.text("InsigniaType",id)==Result::Applied && _stricmp(id,"<none>")) {
            if (!db.bound) BadgeRegistry(db,c.ini);
            if (auto it=db.styles.find(id);it!=db.styles.end()) {style=it->second;continue;}
        }
        ReadBadgeStyle(r,style);
    }
    db.modes.emplace(key,std::move(modes));
}
void BindInsignia(State& s,const Rules& c,uint64_t key) noexcept try {
    s.insignia.erase(key);
    auto& db=s.badges;
    if (!db.named.empty()) db.named.erase(key);
    BindBadgeModes(db,c,key);
    char id[128]{};
    if (c.text("InsigniaType",id)==Result::Applied && _stricmp(id,"<none>")) {
        if (!db.bound) BadgeRegistry(db,c.ini);
        if (const auto it=db.styles.find(id);it!=db.styles.end()) {
            db.named.emplace(key,&it->second);
            return;
        }
    }
    BadgeStyle style;
    ReadBadgeStyle(c,style);
    // Fixed three ranks, once at binding. Store only configured styles.
    for (int i=0;i<3;++i) {
        if (style.frames[i]>=0 || style.explicitFrames[i]>=0 ||
            style.files[i].image[0] || style.files[i].palette[0]) {
            s.insignia.emplace(key,style);
            break;
        }
    }
} catch (...) {s.insignia.erase(key);s.badges.named.erase(key);s.badges.modes.erase(key);}
int32_t __cdecl Insignia(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_BADGE || e->kind<int(offsetof(YR_BBadgeInputV1,occupied)) ||
        !e->actor.registration || !e->actor.generation || e->owner.generation!=e->actor.generation ||
        e->actor.id!=e->instance || unsigned(e->actor.kind)>YR_TECHNO_BUILDING || e->type_index<0 ||
        unsigned(e->data.badge.rank)>2) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.badge) return YR_B_PASS;
    const auto& input=e->data.badge;
    const bool filtered=e->kind>=int(sizeof(input)) && (input.view_flags&YR_B_BADGE_VIEW_FILTERED);
    const bool masked=filtered && (input.view_flags&YR_B_BADGE_MASKED);
    const auto visibleKind=filtered ? input.display_kind : e->actor.kind;
    if (unsigned(visibleKind)>YR_TECHNO_BUILDING || (!masked && visibleKind!=e->actor.kind))
        return YR_B_PASS;
    const auto key=uint64_t(e->type_index)*4+visibleKind;
    const auto& named=s.badges.named;
    const auto& modes=s.badges.modes;
    const auto byName=named.find(key);
    const BadgeStyle* base=byName==named.end() ? nullptr:byName->second;
    if (!base) if (auto plain=s.insignia.find(key);plain!=s.insignia.end()) base=&plain->second;
    const auto it=masked ? modes.end() : modes.find(key);
    if (!base && it==modes.end()) return YR_B_PASS;
    // Older hosts do not identify the visible disguise. Only that legacy
    // path requires the offline session reader and a local owner.
    if (!filtered) {
        YR_SessionInfoV1 info{};
        if (!s.effects.session || e->owner.slot<0 || e->owner.id<0 ||
            s.effects.session(&info)!=YR_TECHNO_OK || info.generation!=e->owner.generation ||
            info.local_slot!=e->owner.slot || info.local_id!=e->owner.id) return YR_B_PASS;
    }
    const int rank=input.rank;
    const bool registered=byName!=named.end();
    const auto publish=[&](const YR_BBadgeV1& files,int explicitFrame,int groupFrame)->int32_t {
        // A named style replaces the unit's direct art, including when it
        // uses the original PIPS sheet or omits the rookie marker entirely.
        const int frame=explicitFrame>=0 ? explicitFrame : groupFrame>=0 ? groupFrame :
            files.image[0] ? 0 : registered ? (rank ? 13+rank : -1) : e->original;
        const bool stock=filtered && registered && !files.image[0];
        if (unsigned(frame)>32767 && !(stock && frame==-1)) return YR_B_PASS;
        out->count=stock ? (frame<0 ? YR_B_BADGE_HIDE : YR_B_BADGE_USE_PIPS) : 0;
        out->value=frame<0 ? 0 : frame;
        out->badge=&files;
        return YR_B_SET;
    };
    if (it!=modes.end()) {
        const auto& m=it->second;
        auto& files=static_cast<State*>(user)->badges.scratch;
        files={sizeof(files)};
        int explicitFrame=-1,groupFrame=-1;
        bool changed=false;
        const auto apply=[&](const BadgeStyle& style) {
            const auto& f=style.files[rank];
            if (f.image[0]) std::memcpy(files.image,f.image,sizeof(files.image));
            if (f.palette[0]) std::memcpy(files.palette,f.palette,sizeof(files.palette));
            if (style.explicitFrames[rank]>=0) explicitFrame=style.explicitFrames[rank];
            const auto& v=style.frames;
            if (v[0]>=0 || v[1]>=0 || v[2]>=0) groupFrame=v[rank];
        };
        if (base) apply(*base);
        const auto overlay=[&](int slot) {
            if (auto pos=m.slots.find(slot);pos!=m.slots.end()) {apply(pos->second);changed=true;}
        };
        if (m.passengers) {
            int used=input.passengers;
            if (m.bySize) {
                constexpr int withOccupancy=int(offsetof(YR_BBadgeInputV1,view_flags));
                used=e->kind>=withOccupancy && input.occupied ? input.occupied():-1;
            }
            if (used>=0) overlay((std::min)(used,m.capacity));
        }
        if (input.weapon>=0 && input.weapon<INT_MAX) overlay(-1-input.weapon);
        if (changed) return publish(files,explicitFrame,groupFrame);
    }
    if (!base) return YR_B_PASS;
    const auto& art=base->files[rank];
    if (!registered && !art.image[0] && !art.palette[0] &&
        base->explicitFrames[rank]<0 && base->frames[rank]<0) return YR_B_PASS;
    return publish(art,base->explicitFrames[rank],base->frames[rank]);
}
