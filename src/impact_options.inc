// SPDX-License-Identifier: GPL-3.0-or-later
// One pass per supplied INI list during binding. No lists are rebuilt
// during explosions. The engine copies the selected list before dispatching
// any child events, so only the reply header needs callback lifetime.
template<class F>
Result ImpactList(const Rules& c,const char* key,F consume,uint32_t first=YR_INI_RULES,uint32_t last=YR_INI_MAP) {
    return YRpp::Ini::Read<2048>(c.ini,c.section,key,first,last,
        [&](std::string_view text) {
            unsigned slot=0;
            for (;;) {
                const auto sep=text.find(',');
                auto token=YRpp::Ini::Trim(text.substr(0,sep));
                if (token.empty() || slot>=YR_B_ART_CAP || !consume(token,slot++)) return false;
                if (sep==text.npos) return true;
                text.remove_prefix(sep+1);
            }
        });
}
// A map entry replaces a whole list. Consume only complete layers.
// No parsed prefix from a malformed map is allowed to widen a target mask.
template<class T,class F>
Result ImpactOverride(const Rules& c,const char* key,T& dst,F consume) {
    auto read=[&](uint32_t layer) {
        T candidate{};
        const auto result=ImpactList(c,key,[&](std::string_view token,unsigned slot) {
            return consume(candidate,token,slot);
        },layer,layer);
        if (result==Result::Applied) dst=std::move(candidate);
        return result;
    };
    const auto base=read(YR_INI_RULES);
    const auto overlay=read(YR_INI_MAP);
    return base==Result::Applied || overlay==Result::Missing ? base:overlay;
}
void BindImpact(State& s,const Rules& c,int ordinal) {
    auto& index=s.impacts;
    if (!index.impact && !index.flash) return;
    const Rules global{c.ini,"General"},visual{c.ini,"AudioVisual"};
    ImpactOptions::Rule rule;
    rule.local=c.flag("ShakeIsLocal",global.flag("ShakeIsLocal",0))!=0;
    rule.dry=c.flag("Debris.Conventional",global.flag("Debris.Conventional",0))!=0;
    rule.zero=c.flag("CreateAnimsOnZeroDamage",global.flag("CreateAnimsOnZeroDamage",0))!=0;
    rule.depth=c.number("AnimZAdjust",visual.number("WarheadAnimZAdjust",INT_MIN,-4096,4096),-4096,4096);
    rule.ignoreShips=c.flag("Conventional.IgnoreUnits",global.flag("Conventional.IgnoreUnits",0))!=0;
    auto animations=[&](const Rules& cfg,const char* key,ImpactOptions::List& list) {
        return ImpactOverride(cfg,key,list.ids,[&](auto& ids,std::string_view token,unsigned) {
            char name[96]{};
            if (!Text::ParseName(token,name) || !IndexAnims(s,c.ini)) return false;
            auto found=s.animNames.find(Fold(name));
            if (found==s.animNames.end() || found->second<0) return false;
            ids.push_back(found->second);return true;
        })==Result::Missing;
    };
    auto art=[&](bool water,ImpactOptions::List& list) {
        list.interval=c.number(water ? "SplashList.CreationInterval":"AnimList.CreationInterval",0,0,INT_MAX);
        if (list.interval && !s.jamRetire) return;
        list.all=c.flag(water ? "SplashList.CreateAll":"AnimList.CreateAll",0)!=0;
        list.random=c.flag(water ? "SplashList.PickRandom":"AnimList.PickRandom",0)!=0;
        const double lo=c.real(water ? "SplashList.ScatterMin":"AnimList.ScatterMin",-1.,0.,127.999);
        const double hi=c.real(water ? "SplashList.ScatterMax":"AnimList.ScatterMax",-1.,0.,127.999);
        if (hi>=0. && hi<lo) return;
        if (lo>=0.) list.lo=int(lo*256.);
        if (hi>=0.) list.hi=int(hi*256.);
        const bool custom=list.all || list.random || rule.zero || list.lo>=0 || list.hi>=0 || list.interval;
        if (water || custom) {
            if (!water && c.flag("EMEffect",0)) list.random=true;
            const bool missing=animations(c,water ? "SplashList":"AnimList",list);
            if (water && missing && (custom || rule.ignoreShips)) {
                if (!index.loadedSplash) {
                    animations(Rules{c.ini,"CombatDamage"},"SplashList",index.splash);
                    index.loadedSplash=true;
                }
                list.inherit=!index.splash.ids.empty();
            }
            if (list.inherit || !list.ids.empty()) index.longest=(std::max)(index.longest,list.interval);
        }
    };
    art(false,rule.land);art(true,rule.water);
    animations(c,"DebrisAnims",rule.debris);
    rule.limit=c.flag("DebrisTypes.Limit",-1);
    std::vector<int> minima;
    const auto minimums=ImpactOverride(c,"DebrisMinimums",minima,[](auto& values,std::string_view token,unsigned) {
        int n;
        if (!Text::ParseInt(token,n) || n>65535) return false;
        values.push_back((std::max)(0,n));return true;
    });
    if (minimums!=Result::Invalid && ImpactOverride(c,"DebrisMaximums",rule.voxels,[&](auto& ranges,std::string_view token,unsigned i) {
        int n;
        if (!Text::ParseInt(token,n) || n>65535) return false;
        const int m=minima.empty() ? 0 : minima[(std::min)(size_t(i),minima.size()-1)];
        n=(std::max)(1,n);
        if (m>n) return false;
        ranges.push_back({int(i),m,n});return true;
    })!=Result::Applied) rule.voxels.clear();
    if (rule.local || rule.dry || rule.depth!=INT_MIN || !rule.land.ids.empty() || rule.water.inherit || !rule.water.ids.empty() ||
        !rule.debris.ids.empty() || !rule.voxels.empty()) index.rules.emplace(ordinal,std::move(rule));
}

int32_t __cdecl ImpactDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        (e->stage!=YR_B_IMPACT_STYLE && e->stage!=YR_B_FLASH)) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (!s.strikeReady || s.impacts.rules.empty()) return YR_B_PASS;
    const auto& v=e->data.scene;
    const auto it=s.impacts.rules.find(WarheadOrdinal(s,*e,v.type_name));
    if (it==s.impacts.rules.end()) return YR_B_PASS;
    const auto& r=it->second;
    if (e->stage==YR_B_FLASH) {
        if (e->kind!=YR_B_SHAKE || !r.local || v.layer<0 || (v.layer && v.palette)) return YR_B_PASS;
        out->value=0;return YR_B_SET;
    }
    YR_BImpactStyleV1 p{sizeof(p),YR_B_ART_KEEP,0,0,INT_MIN,-1,-1,1};
    if (e->kind==YR_B_FRAGMENTS) {
        if (r.dry && (v.layer&YR_B_WET_CELL)) p.mode=YR_B_ART_OMIT;
        else if (v.facing>0 && !r.voxels.empty()) {
            p.count=(std::min)(unsigned(v.facing),unsigned(r.voxels.size()));
            p.mode=YR_B_ART_VOXELS;p.ranges=r.voxels.data();
            p.repeat=r.limit<0 ? p.count==1 : !r.limit;
        } else if (!v.facing && !r.debris.ids.empty()) {
            p.mode=YR_B_ART_PICK;p.animations=r.debris.ids.data();p.count=unsigned(r.debris.ids.size());
        } else return YR_B_PASS;
    } else if (e->kind==YR_B_HIT_ART || e->kind==YR_B_WATER_ART) {
        bool water=e->kind==YR_B_WATER_ART || (v.layer&YR_B_NATIVE_SPLASH);
        constexpr int ship=YR_B_WET_CELL|YR_B_SURFACE_SHIP|YR_B_CONVENTIONAL;
        if (!water && r.ignoreShips && (v.layer&ship)==ship) {
            YR_BSurfaceV1 surface{sizeof(surface)};
            const auto generation=e->owner.generation ? e->owner.generation:e->actor.generation;
            if (!generation || !s.ops || s.ops->struct_size<offsetof(YR_BOperationsV1,surface)+sizeof(s.ops->surface) ||
                !s.ops->surface || s.ops->surface(generation,e->position,&surface)!=1 ||
                surface.struct_size<sizeof(surface)) return YR_B_PASS;
            water=surface.water && !surface.bridge;
        }
        const auto& a=water ? r.water : r.land;
        const auto& ids=a.inherit ? s.impacts.splash.ids:a.ids;
        // Only HIT_ART represents a projectile detonation. A separate
        // Combat_Anim query has no actor context and must not spend a turn.
        if (a.interval && (e->kind!=YR_B_HIT_ART || !s.jamRetire || ids.empty())) return YR_B_PASS;
        if (!v.resource && !r.zero) p.mode=YR_B_ART_OMIT;
        else if (!ids.empty()) {
            if (a.lo>=0 || a.hi>=0) {
                const int fallback=(!water && (v.layer&YR_B_INVISIBLE_SHOT)) ? 32:0;
                p.scatter_min=a.lo<0 ? fallback:a.lo;
                p.scatter_max=a.hi<0 ? fallback:a.hi;
                if (p.scatter_min>p.scatter_max) return YR_B_PASS;
            }
            if (e->kind==YR_B_HIT_ART && (a.interval || !s.impacts.counters.clocks.empty())) {
                const auto choice=s.impacts.counters.consume(*e,it->first,a.interval);
                if (choice==ImpactInterval::Native) return YR_B_PASS;
                if (choice==ImpactInterval::Omit) {
                    p.mode=YR_B_ART_OMIT;
                    p.scatter_min=p.scatter_max=0;
                    s.impacts.reply=p;out->impact_style=&s.impacts.reply;return YR_B_STOP;
                }
            }
            p.animations=ids.data();p.count=unsigned(ids.size());
            p.mode=a.all && e->kind==YR_B_HIT_ART ? YR_B_ART_ALL :
                a.random ? YR_B_ART_PICK : YR_B_ART_DAMAGE;
            p.damage_step=water ? 35 : 25;
        } else if (r.depth==INT_MIN || e->kind==YR_B_WATER_ART) return YR_B_PASS;
        p.z_adjust=r.depth;
    } else return YR_B_PASS;
    s.impacts.reply=p;out->impact_style=&s.impacts.reply;return YR_B_STOP;
} catch (...) {return YR_B_PASS;}
