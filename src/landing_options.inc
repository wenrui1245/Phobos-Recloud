// SPDX-License-Identifier: GPL-3.0-or-later
namespace Landing {
using List=Landings::List;
using Row=Landings::Row;
void Parse(List& l,const Rules& c,bool art,const char* key) {
    const auto read=YRpp::Ini::Read<4096>(c.ini,c.section,key,art ? YR_INI_ART : YR_INI_RULES,
        art ? YR_INI_ART : YR_INI_MAP,[&](std::string_view text) {
            std::vector<std::string> names;
            const auto token=Fold(YRpp::Ini::Trim(text));
            if (!token.empty() && _stricmp(token.c_str(),"<none>") && _stricmp(token.c_str(),"none")) {
                for (;;) {
                    const auto comma=text.find(',');
                    const auto name=YRpp::Ini::Trim(text.substr(0,comma));
                    if (name.empty() || name.size()>127 || names.size()>=YR_B_ART_CAP) return false;
                    names.emplace_back(Fold(name));
                    if (comma==text.npos) break;
                    text.remove_prefix(comma+1);
                }
            }
            l.pending.swap(names);return true;
        });
    l.set=read!=Result::Missing;l.valid=read!=Result::Invalid;
}
void Resolve(List& l,const State& s) {
    l.ids.clear();
    for (const auto& name:l.pending) {
        const auto it=s.animNames.find(name);
        if (it==s.animNames.end() || it->second<0) {l.valid=false;l.ids.clear();break;}
        l.ids.push_back(it->second);
    }
    std::vector<std::string>().swap(l.pending);
}
bool ParseRow(Row& r,const Rules& c,bool art) {
    const auto option=[&](const char* key,int fallback) {
        if (!art) return c.flag(key,fallback);
        YRpp::Ini::Read<48>(c.ini,c.section,key,YR_INI_ART,YR_INI_ART,
            [&](auto v){return Text::ParseBool(v,fallback);});
        return fallback;
    };
    if (art) {
        r.crater=option("Crater.DestroyTiberium",-1);
        r.layer=option("Layer.UseObjectLayer",-1);
    }
    r.hide=!option("ExtraShadow",1);
    r.explode=option("ExplodeOnWater",0)!=0;
    r.blast=option("Warhead.Detonate",0)!=0;
    r.random=option("SplashAnims.PickRandom",0)!=0;
    Parse(r.wake,c,art,"WakeAnim");
    Parse(r.splash,c,art,"SplashAnims");
    return r.crater>=0 || r.layer>=0 || r.hide || r.explode || r.blast || r.random || r.wake.set || r.splash.set;
}
void Anim(State& s,const Rules& c,int id) {
    Row r;
    if (ParseRow(r,c,true)) s.landings.anim.emplace(id,std::move(r));
}
void Finish(State& s,const YR_SidebarConfigV2& ini) {
    auto& a=s.landings;
    const Rules general{ini,"General"};
    a.crater=general.flag("AnimCraterDestroyTiberium",-1);
    if (!s.landing) return;
    Parse(a.normalWake,general,false,"Wake");
    Parse(a.normalSplash,Rules{ini,"CombatDamage"},false,"SplashList");
    Resolve(a.normalWake,s);Resolve(a.normalSplash,s);
    // Forward references require the completed index. Resolve only the
    // sparse rows retained during IndexAnims, never the entire catalog again.
    for (auto& entry:a.anim) {
        Resolve(entry.second.wake,s);
        Resolve(entry.second.splash,s);
    }
}
void Voxel(State& s,const Rules& c) {
    Row r;
    if (!s.animsReady || !ParseRow(r,c,false)) return;
    Resolve(r.wake,s);Resolve(r.splash,s);
    s.landings.voxel.insert_or_assign(c.section,std::move(r));
}
int32_t __cdecl Event(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->type_index<0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& a=s.landings;
    if (!s.animsReady) return YR_B_PASS;
    const Row* row=nullptr;
    if (e->kind==YR_B_ANIMATION) {
        auto it=a.anim.find(e->type_index);
        if (it!=a.anim.end()) row=&it->second;
        if (e->stage==YR_B_CRATER && s.crater) {
            const int v=row && row->crater>=0 ? row->crater : a.crater;
            if (v<0 || v==e->original) return YR_B_PASS;
            out->value=v;return YR_B_SET;
        }
        if (e->stage==YR_B_LAYER && s.animLayer && row && row->layer==1) {
            out->value=1;return YR_B_SET;
        }
    } else if (e->kind==YR_B_DEBRIS && e->data.scene.type_name) {
        auto it=a.voxel.find(e->data.scene.type_name);
        if (it!=a.voxel.end()) row=&it->second;
    }
    if (!row) return YR_B_PASS;
    const auto& r=*row;
    if (e->stage==YR_B_EXTRA_SHADOW && s.extraShadow && r.hide) {out->value=0;return YR_B_SET;}
    if (e->stage!=YR_B_DEBRIS_IMPACT || !s.landing || !e->owner.generation || unsigned(e->data.scene.layer)>3)
        return YR_B_PASS;
    auto& p=a.reply;
    p={sizeof(p)};
    const bool water=(e->data.scene.layer&1)!=0,meteor=(e->data.scene.layer&2)!=0;
    if (water && !r.explode) {
        if (!r.random && !r.wake.set && !r.splash.set) return YR_B_PASS;
        const auto* wake=r.wake.set ? &r.wake : meteor ? nullptr : &a.normalWake;
        const auto& splash=r.splash.set ? r.splash : a.normalSplash;
        if ((wake && (!wake->valid || !wake->set)) || !splash.valid || !splash.set) return YR_B_PASS;
        if (wake) {p.wake_count=uint32_t(wake->ids.size());p.wakes=wake->ids.data();}
        p.splash_count=uint32_t(splash.ids.size());p.splashes=splash.ids.data();
        if (r.random) p.flags|=YR_B_RANDOM_SPLASH;
    } else {
        if (!water && (!r.blast || e->data.scene.frame<0)) return YR_B_PASS;
        if (water) p.flags|=YR_B_EXPLODE_WATER;
        if (r.blast && e->data.scene.frame>=0) {
            // S05 supplies the actual default after the native catalog
            // closes. Zero is a valid ordinal. Never guess from a neighbor
            // or turn a refused full detonation into an explicit splash.
            const auto* ops=s.ops;
            if (!ops || ops->struct_size<offsetof(YR_BOperationsV1,asset)+sizeof(ops->asset) ||
                !ops->asset || a.projectile< -1) return YR_B_PASS;
            const auto id=ops->asset(e->owner.generation,YR_TYPE_BULLET,"<none>",-1);
            if (id<0 || (a.projectile>=0 && id!=a.projectile)) return YR_B_PASS;
            p.flags|=YR_B_FULL_BLAST;p.projectile=id;
        }
    }
    out->value=1;out->landing=&p;return YR_B_SET;
}
}
