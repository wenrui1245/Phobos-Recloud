// SPDX-License-Identifier: GPL-3.0-or-later
namespace DeathArt {
void Bind(State& s,const Rules& c,int kind,int index) noexcept {
    auto& a=s.deathArt;
    const auto key=uint64_t(index)*4+kind;
    try {
        if (!a.ready) {
            a.random=Rules{c.ini,"General"}.flag("DestroyAnim.Random",1);
            a.ready=true;
        }
        DeathOptions::Row r;
        r.random=c.flag("DestroyAnim.Random",-1);
        r.limit=c.flag("DebrisTypes.Limit",-1);
        Model::list(c,"DebrisMinimums",YR_INI_RULES,YR_INI_MAP,r.minima,[](auto v,int& n) {
            if (!Text::ParseInt(v,n) || n>65535) return false;
            n=std::max(0,n);return true;
        });
        if (r.random>=0 || r.limit>=0 || !r.minima.empty()) a.rows.insert_or_assign(key,std::move(r));
        else a.rows.erase(key);
    } catch (...) {a.rows.erase(key);}
}
using Fire=DeathOptions::Fire;
void FireRule(State& s,const Rules& c,int index) {
    const PhobosVisual::Art art{c};
    if (!art.flag("Scorch") && !art.flag("Flamer")) return;
    Fire r;
    r.constrain=art.flag("ConstrainFireAnimsToCellSpots",true);
    YRpp::Ini::Read<48>(c.ini,c.section,"AttachFireAnimsToParent",YR_INI_ART,YR_INI_ART,
        [&](auto v){return Text::ParseBool(v,r.attach);});
    const auto blocked=YRpp::Ini::Read<256>(c.ini,c.section,"FireAnimDisallowedLandTypes",YR_INI_ART,YR_INI_ART,
        [&](std::string_view v) {
            int mask=0;
            for (;;) {
                auto comma=v.find(',');
                const auto name=Fold(YRpp::Ini::Trim(v.substr(0,comma)));
                int land=0;
                if (_stricmp(name.c_str(),"none")) {
                    for (auto id:{"clear","road","water","rock","wall","tiberium","beach","rough","ice","railroad","tunnel","weeds"}) {
                        if (!_stricmp(name.c_str(),id)) break;
                        ++land;
                    }
                    if (land==12) return false;
                    mask|=1<<land;
                }
                if (comma==v.npos) break;
                v.remove_prefix(comma+1);
            }
            r.blocked=mask;return true;
        });
    if (blocked==Result::Invalid) return;
    const auto read=[&](Fire::Group& g,bool large) {
        g.count=art.number(large ? "LargeFireCount" : "SmallFireCount",0,64,large ? 1 : -1);
        Landing::Parse(g.types,c,true,large ? "LargeFireAnims" : "SmallFireAnims");
        Model::list(c,large ? "LargeFireChances" : "SmallFireChances",YR_INI_ART,YR_INI_ART,g.chance,
            [](auto v,int& n){double p{};if (!Text::ParseReal(v,p) || p<0 || p>1) return false;
                n=int(std::round(p*1000000));return true;});
        Model::list(c,large ? "LargeFireDistances" : "SmallFireDistances",YR_INI_ART,YR_INI_ART,g.distance,
            [](auto v,int& n){double d{};if (!Text::ParseReal(v,d) || d<0 || d*256>32767) return false;
                n=int(d*256);return true;});
    };
    read(r.small,false);read(r.largeFire,true);
    s.deathArt.fire.emplace(index,std::move(r));
}
void Finish(State& s,const YR_SidebarConfigV2& cfg) {
    auto& a=s.deathArt;
    const Rules av{cfg,"AudioVisual"};
    Landing::Parse(a.smallDefault,av,false,"SmallFire");
    Landing::Parse(a.largeDefault,av,false,"LargeFire");
    Landing::Resolve(a.smallDefault,s);Landing::Resolve(a.largeDefault,s);
    // Only scorch/flamer rows have unresolved forward references.
    for (auto& pair:a.fire) {
        Landing::Resolve(pair.second.small.types,s);
        Landing::Resolve(pair.second.largeFire.types,s);
    }
}
int Burn(const DeathOptions& a,const YR_BEventV1& e) {
    auto it=a.fire.find(e.type_index);
    const auto& p=e.data.scene;
    if (it==a.fire.end() || !(p.flags&3) || unsigned(p.layer)>=12) return -1;
    const auto& r=it->second;
    const bool scorch=p.flags&1,flame=p.flags&2;
    const int blocked=r.blocked>=0 ? r.blocked : scorch ? (1<<2)|(1<<3)|(1<<6)|(1<<8) : 0;
    if (blocked&(1<<p.layer)) return e.kind ? -1 : 0;
    const int small=r.small.count>=0 ? r.small.count : 1+int(flame);
    const int count=small+(flame ? r.largeFire.count : 0);
    if (count>64) return -1;
    if (!e.kind) return count;
    if (unsigned(p.frame)>=unsigned(count)) return -1;
    const bool large=p.frame>=small;
    const auto& group=large ? r.largeFire : r.small;
    const auto& ids=group.types.set ? group.types : large ? a.largeDefault : a.smallDefault;
    if (!ids.valid || ids.ids.empty()) return -1;
    const int slot=p.frame-(large ? small : 0);
    const auto get=[&](const std::vector<int>& v,int fallback) {
        return v.empty() ? fallback : v[std::min(size_t(slot),v.size()-1)];
    };
    switch (e.kind) {
        case 1:return get(group.chance,large || (flame && !slot) ? 500000 : 1000000);
        case 2:return int(ids.ids.size());
        case 3:return size_t(p.resource)<ids.ids.size() ? ids.ids[p.resource] : -1;
        case 4:return get(group.distance,large ? 112 : !flame ? 0 : slot ? 160 : 64);
        case 5:return int(r.constrain)|((r.attach<0 ? int(scorch) : r.attach)<<1);
        default:return -1;
    }
}
int32_t __cdecl Event(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto& a=s.deathArt;
    const auto& p=e->data.scene;
    if (e->stage==YR_B_EXPIRY_FX && s.expiry && s.animsReady) {
        const int n=Burn(a,*e);
        if (n<0) return YR_B_PASS;
        out->value=n;return YR_B_SET;
    }
    if (!e->actor.generation || !e->actor.registration || unsigned(e->actor.kind)>YR_TECHNO_BUILDING)
        return YR_B_PASS;
    if (e->stage==YR_B_DEPLOY_ART && s.playback && e->actor.kind==YR_TECHNO_UNIT &&
        (e->kind==1 || e->kind==2) && p.resource>=0 && (p.flags&3)) {
        out->value=e->kind;return YR_B_SET;
    }
    if (e->stage!=YR_B_DEATH_ART || !s.deathChoice || !a.ready) return YR_B_PASS;
    const auto it=a.rows.find(uint64_t(e->type_index)*4+e->actor.kind);
    const auto* r=it==a.rows.end() ? nullptr : &it->second;
    switch (e->kind) {
        case 1:
            if (p.frame<=0 || p.resource<=0 || p.resource>p.frame) return YR_B_PASS;
            out->value=r && r->limit>=0 ? r->limit : int(p.resource>1);break;
        case 2:
            if (e->original<0 || e->original>65535) return YR_B_PASS;
            out->value=std::max(1,e->original);break;
        case 3:
            if (!r || r->minima.empty() || p.frame<0 || unsigned(p.palette)>65535) return YR_B_PASS;
            out->value=std::min(p.palette,r->minima[std::min(size_t(p.frame),r->minima.size()-1)]);break;
        case 4: {
            if (p.resource<1 || unsigned(p.facing)>65535) return YR_B_PASS;
            const bool random=r && r->random>=0 ? r->random : a.random;
            const int n=p.resource;
            if (n==1) out->value=0;
            else if (random) out->value=n;
            else if (n<8) out->value=0;
            else if (n&1) out->value=n-1;
            else out->value=int(int64_t((p.facing>>8)&255)*(n-1)/256);
            break;
        }
        default:return YR_B_PASS;
    }
    return YR_B_SET;
}
}
