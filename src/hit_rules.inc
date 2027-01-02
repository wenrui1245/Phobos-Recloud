// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Rules/Body and WarheadType/Body. The host stores one pair for
// each exception, so the stacking and cloak fields must be merged first.
// Mix TechnoType/Body 1271, Building/Hooks 92. Leave the native
// upper clamp and synchronized sampling to the host. A reversed range
// is a single fixed ratio, never a swapped pair of random bounds.
void BindHealth(const State& s,const Rules& c,int kind) {
    if (!s.api->initial_health) return;
    int initial=0;
    YRpp::Ini::Read<80>(c.ini,c.section,"InitialStrength",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view v) {
            int n;
            if (!Text::ParseInt(v,n)) return false;
            initial=(std::max)(1,n);return true;
        });
    double lo=-1.,hi=-1.;
    if (kind==YR_TECHNO_BUILDING && c.flag("Cloning",0)) {
        lo=hi=1.;
        YRpp::Ini::Read<160>(c.ini,c.section,"InitialStrength.Cloning",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v) {
                const auto sep=v.find(',');
                double a{},b{};
                if (!Text::ParseReal(YRpp::Ini::Trim(v.substr(0,sep)),a) || !std::isfinite(a)) return false;
                if (sep==v.npos) b=a;
                else if (!Text::ParseReal(YRpp::Ini::Trim(v.substr(sep+1)),b) || !std::isfinite(b)) return false;
                if (a<b) {
                    if (a*100.<INT_MIN || b*100.>INT_MAX || (b-a)*100.>=INT_MAX) return false;
                    lo=a;hi=b;
                } else lo=hi=std::clamp(a,0.,1.);
                return true;
            });
    }
    if (lo<hi && (lo<0. || hi>1.)) {
        const auto* wide=s.api->struct_size>=sizeof(YR_CloneActionsV1)
            ? reinterpret_cast<const YR_CloneActionsV1*>(s.api) : nullptr;
        if (wide && wide->clone_range) { wide->clone_range(initial,lo,hi);return; }
        lo=hi=1.; // Older host: keep the original fallback.
    }
    if (initial || lo>=0.) s.api->initial_health(initial,lo,hi);
}
void IndexEffectSounds(State& s);
#include "terrain_visual.inc"
bool TerrainNames(State& s,const YR_SidebarConfigV2& ini) {
    if (s.terrainReady) return true;
    if (!s.api->catalog) return false;
    const auto count=s.api->catalog(YR_TYPE_TERRAIN,-1,nullptr,0);
    if (count<0 || count>65536) return false;
    // Share one forward catalog walk between identity and terrain rules.
    GroundOptions::Table types;
    decltype(s.terrainNames) names;
    for (int i=0;i<count;++i) {
        char name[128]{};
        if (s.api->catalog(YR_TYPE_TERRAIN,i,name,sizeof(name))!=1 || !*name || name[127]) continue;
        if (s.ground.bound) BindGround(s,types,i,Rules{ini,name},false);
        auto [it,ok]=names.try_emplace(Fold(name),i);
        if (!ok) it->second=-1;
    }
    s.terrainNames.swap(names);s.ground.types.swap(types);
    return s.terrainReady=true;
}
void BindIdentity(State& s,const Rules& c,const Rules& general,int kind) {
    if (kind!=YR_TECHNO_INFANTRY && kind!=YR_TECHNO_UNIT) return;
    const int speed=c.flag("UseDisguiseMovementSpeed",general.flag("UseDisguiseMovementSpeed",-1));
    if (speed>=0) s.api->movement(YR_MOVE_DISGUISE_SPEED,speed);
    if (kind==YR_TECHNO_INFANTRY && s.api->slave_release) {
        uint32_t how=YR_SLAVE_NATIVE;
        YRpp::Ini::Read<64>(c.ini,c.section,"Slaved.OwnerWhenMasterKilled",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view word) {
                using PhobosRules::Text::detail::EqualIgnoreCase;
                if (EqualIgnoreCase(word,"killer")) how=YR_SLAVE_KILLER;
                else if (EqualIgnoreCase(word,"master")) how=YR_SLAVE_MASTER;
                else if (EqualIgnoreCase(word,"neutral")) how=YR_SLAVE_NEUTRAL;
                else if (EqualIgnoreCase(word,"suicide")) how=YR_SLAVE_SUICIDE;
                else return false;
                return true;
            });
        if (how!=YR_SLAVE_NATIVE) s.api->slave_release(how);
    }
    if (!s.api->disguises) return;
    const auto blank=[](std::string_view id) {
        using PhobosRules::Text::detail::EqualIgnoreCase;
        return id.empty() || EqualIgnoreCase(id,"none") || EqualIgnoreCase(id,"<none>");
    };
    int fixed=-1;
    // Resolve each layer before replacing a valid identity. A known type
    // of another class parses successfully but cannot disguise this actor.
    YRpp::Ini::Read<130>(c.ini,c.section,"DefaultDisguise",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view id) {
            if (blank(id)) {fixed=-1;return true;}
            if (id.size()>=128 || !IndexTypes(s)) return false;
            const auto item=s.byName.find(Fold(id));
            if (item==s.byName.end() || item->second<0) return false;
            fixed=item->second%4==kind ? item->second/4 : -1;
            return true;
        });
    // Fixed identity and stationary terrain share one replacement slot.
    // Preserve list order and duplicate weights for the host's single draw.
    int count=-1;
    std::vector<int32_t> terrain;
    if (kind==YR_TECHNO_UNIT) {
        YRpp::Ini::Read<4096>(c.ini,c.section,"DefaultMirageDisguises",YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v) {
                if (PhobosRules::Text::detail::EqualIgnoreCase(v,"<default>")) {terrain.clear();count=-1;return true;}
                std::vector<int32_t> layer;
                for (;;) {
                    const auto pos=v.find(',');
                    const auto id=YRpp::Ini::Trim(v.substr(0,pos));
                    if (!blank(id)) {
                        if (!s.terrainReady && !TerrainNames(s,c.ini)) return false;
                        const auto it=s.terrainNames.find(Fold(id));
                        if (it==s.terrainNames.end() || it->second<0) return false;
                        layer.push_back(it->second);
                    }
                    if (pos==v.npos) break;
                    v.remove_prefix(pos+1);
                }
                terrain.swap(layer);count=int(terrain.size());
                return true;
            });
    }
    if (fixed>=0 || count>=0)
        s.api->disguises(kind,fixed,count>0 ? terrain.data() : nullptr,count);
}

int stacking(const Rules& c,int mode) {
    using PhobosRules::Text::detail::EqualIgnoreCase;
    YRpp::Ini::Read<80>(c.ini,c.section,"Psychedelic.StackingMode",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view name) {
            if (EqualIgnoreCase(name,"override")) mode=YR_DURATION_REPLACE;
            else if (EqualIgnoreCase(name,"setifzero")) mode=YR_DURATION_IF_ZERO;
            else if (EqualIgnoreCase(name,"min")) mode=YR_DURATION_MIN;
            else if (EqualIgnoreCase(name,"max")) mode=YR_DURATION_MAX;
            else if (EqualIgnoreCase(name,"add")) mode=YR_DURATION_ADD;
            else if (EqualIgnoreCase(name,"subtract")) mode=YR_DURATION_SUBTRACT;
            else if (EqualIgnoreCase(name,"multiply")) mode=YR_DURATION_MULTIPLY;
            else if (EqualIgnoreCase(name,"divide")) mode=YR_DURATION_DIVIDE;
            else return false;
            return true;
        });
    return mode;
}
void BindHits(const State& s) {
    if (!s.api->hit_rule || !s.strikeReady) return;
    if ((s.hitMode || s.preserve) && !s.api->hit_rule(-1,s.hitMode,s.preserve)) return;
    // Configure-only ABI binds one pair at a time, including a zero-valued
    // exception that cancels a nonzero default. No hot-path table walks.
    for (const auto& item:s.hitOverrides)
        s.api->hit_rule(item.warhead,item.mode,item.keep);
}

// The SDK exposes only a forward catalog. Resolve it once per rules session,
// on first use. Preserve duplicate entries in lists as selection weights.
// Mix Anim/Hooks.cpp:762 uses the firer as default with no victim.
int FireOwnerMask(const Rules& anim) {
    const auto owner=[&](const char* field,int fallback) {
        char name[64]{};const auto status=anim.text(field,name,YR_INI_ART,YR_INI_ART);
        if (status==Result::Missing) return fallback;
        if (status!=Result::Applied) return -1;
        if (!_stricmp(name,"default") || !_stricmp(name,"invoker")) return 0;
        if (!_stricmp(name,"killer")) return 1;
        if (!_stricmp(name,"victim")) return 2;
        if (!_stricmp(name,"civilian")) return 3;
        if (!_stricmp(name,"special")) return 4;
        if (!_stricmp(name,"neutral")) return 5;
        if (!_stricmp(name,"random")) return 6;
        return -1;
    };
    const int infantry=owner("MakeInfantryOwner",0);if (infantry<0) return 0;
    char unit[128]{};const auto spawn=anim.text("CreateUnit",unit,YR_INI_ART,YR_INI_ART);
    if (spawn==Result::Invalid) return 0;
    const bool creates=spawn==Result::Applied && _stricmp(unit,"<none>");
    const int create=creates ? owner("CreateUnit.Owner",2) : -1;
    if (creates && create<0) return 0;
    int remap=0;
    if (YRpp::Ini::Read<48>(anim.ini,anim.section,"CreateUnit.RemapAnim",YR_INI_ART,YR_INI_ART,
        [&](auto text){return Text::ParseBool(text,remap);})==Result::Invalid) return 0;
    const int legacy=creates ? (create<=2 ? 1:0) : 3;
    return legacy | ((creates ? 32|create|(remap ? 16:0) : 0)<<8) | ((32|infantry|16)<<16);
}
int32_t __cdecl FireOwner(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_FIRE_OWNER || unsigned(e->kind)>2 || e->actor.kind!=YR_TECHNO_BUILDING ||
        !e->actor.registration || !e->actor.generation || e->actor.generation!=e->owner.generation ||
        !e->data.scene.type_name || e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.fireOwner || !s.animsReady) return YR_B_PASS;
    const auto it=s.fireOwners.find(e->data.scene.type_name);
    if (it==s.fireOwners.end()) return YR_B_PASS;
    if (e->kind==2) {
        const int create=(it->second>>8)&63;
        out->value=create ? create : (e->data.scene.flags&1) ? (it->second>>16)&63 : 32;
        return YR_B_SET;
    }
    if (!(it->second&(1<<e->kind))) return YR_B_PASS;
    out->value=1;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}
namespace Conversion { int house(std::string_view); }
// Mix Anim/Hooks.cpp:29. The host checks HideIfNoOre and compares
// the cell value against abs(threshold) using a widened signed value.
#include "ore_rules.inc"
int32_t __cdecl OreThreshold(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_ORE_THRESHOLD || e->kind!=YR_B_ANIMATION || e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.oreThreshold || !s.animsReady || s.oreLimits.empty()) return YR_B_PASS;
    const auto it=s.oreLimits.find(e->type_index);
    if (it==s.oreLimits.end()) return YR_B_PASS;
    out->value=it->second;
    return YR_B_SET;
}
bool IndexAnims(State& s,const YR_SidebarConfigV2& ini) {
    if (s.animsReady) return true;
    if (!s.api->catalog) return false;
    const int n=s.api->catalog(YR_TYPE_ANIM,-1,nullptr,0);
    if (n<0 || n>65536) return false;
    decltype(s.animNames) names;
    decltype(s.fireOwners) owners;
    decltype(s.placement.rows) placements;
    std::vector<std::pair<int,std::string>> spawnAnims;
    const bool damage=s.animDamage.active(),full=s.animDamage.policy!=0;
    std::vector<uint8_t> policies;
    if (damage) policies.reserve(n);
    const AnimDamage::Defaults defaults{Rules{ini,"CombatDamage"},full,damage};
    decltype(s.visuals.rows) rows;
    decltype(s.oreLimits) limits;
    s.deathArt.fire.clear();
    s.landings.anim.clear();s.reports.clear();
    for (int i=0;i<n;++i) {
        char id[128]{};
        if (damage) policies.push_back(0);
        if (s.api->catalog(YR_TYPE_ANIM,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
        auto [it,added]=names.try_emplace(Fold(id),i);
        if (!added) it->second=-1;
        if (added && s.expiry) DeathArt::FireRule(s,Rules{ini,id},i);
        if (added && s.ops && s.visuals.enabled()) {
            const PhobosVisual::Art art{{ini,id}};
            char sound[96]{};
            if (art.r.text("DetachedReport",sound,YR_INI_ART,YR_INI_ART)==Result::Applied && s.voice) {
                IndexEffectSounds(s);
                const auto found=s.grinderSounds.find(sound);
                if (found!=s.grinderSounds.end() && found->second>=0) s.reports.emplace(i,found->second);
            }
        }
        if (added && (s.landing || s.extraShadow || s.animLayer || s.crater))
            Landing::Anim(s,Rules{ini,id},i);
        if ((s.visuals.enabled() || s.effects.attached) && added) {
            PhobosVisual::Anim a;
            if (a.bind(Rules{ini,id},Conversion::house)) rows.emplace(i,std::move(a));
        }
        if (damage && added) policies[i]=defaults.read(Rules{ini,id},full);
        if (s.placement.bound && added) AnimPlacement::Bind(s,Rules{ini,id},i,placements,spawnAnims);
        if (s.fireOwner) owners.insert_or_assign(id,added ? FireOwnerMask(Rules{ini,id}) : 0);
        if (s.oreThreshold) {
            int32_t threshold{};
            if (YRpp::Ini::Read<48>(ini,id,"HideIfNoOre.Threshold",YR_INI_ART,YR_INI_ART,
                [&](std::string_view text){return YRpp::Ini::Integer(text,threshold);})==YRpp::Ini::Result::Applied)
                limits.emplace(i,threshold);
        }
    }
    s.visuals.keepHidden=s.visuals.keep && Rules{ini,"General"}.flag("KeepAnimOnLimbo",0);
    s.animDamage.types.swap(policies);
    // Resolve only configured links after the existing catalog pass (forward IDs).
    for (const auto& [source,key]:spawnAnims) {
        const auto target=names.find(key);
        const auto row=placements.find(source);
        if (row!=placements.end() && target!=names.end() && target->second>=0)
            row->second.animations.push_back(target->second);
    }
    s.placement.rows.swap(placements);
    s.visuals.rows.swap(rows);
    s.animNames.swap(names);s.fireOwners.swap(owners);s.oreLimits.swap(limits);
    if (s.landing || s.crater) Landing::Finish(s,ini);
    if (s.expiry) DeathArt::Finish(s,ini);
    return s.animsReady=true;
}
void BindCloak(State& s,const Rules& c,const Rules& general) {
    if (s.api->struct_size<offsetof(YR_ActionsV1,cloak)+sizeof(s.api->cloak) || !s.api->cloak) return;
    YR_CloakV1 plan{sizeof(plan)};
    if (!general.flag("Decloak.OnBlockingMovement",1)) plan.flags|=YR_HIDE_BLOCKED;
    if (!general.flag("Decloak.OnCloakingWithLowHealth",1)) plan.flags|=YR_HIDE_LOW_HP;
    if (!general.flag("Decloak.OnCrushing",1)) plan.flags|=YR_HIDE_CRUSH;
    if (c.flag("Cloak.KickOutParasite",general.flag("Cloak.KickOutParasite",0))) plan.flags|=YR_HIDE_EJECT;
    auto list=[&](const char* key,std::vector<int32_t>& result) {
        auto read=[&](const char* section) {
            YRpp::Ini::Read<4096>(c.ini,section,key,YR_INI_RULES,YR_INI_MAP,
                [&](std::string_view v) {
                    std::vector<int32_t> layer;
                    while (!v.empty()) {
                        const auto pos=v.find(',');
                        const auto token=YRpp::Ini::Trim(v.substr(0,pos));
                        if (token.empty() || !IndexAnims(s,c.ini)) return false;
                        const auto found=s.animNames.find(Fold(token));
                        if (found==s.animNames.end() || found->second<0) return false;
                        layer.push_back(found->second);
                        if (pos==v.npos) break;
                        v.remove_prefix(pos+1);
                        if (v.empty()) return false;
                    }
                    result.swap(layer);
                    return true;
                });
        };
        read(c.section);
        if (result.empty()) read("AudioVisual");
    };
    std::vector<int32_t> enter,exit;
    list("CloakAnims",enter);
    list("DecloakAnims",exit);
    if (!plan.flags && enter.empty() && exit.empty()) return;
    plan.enter=enter.data();plan.enter_count=uint32_t(enter.size());
    plan.exit=exit.data();plan.exit_count=uint32_t(exit.size());
    s.api->cloak(&plan);
}

