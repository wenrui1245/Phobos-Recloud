// SPDX-License-Identifier: GPL-3.0-or-later
// Included by simulation_rules.cpp. Match the public POD_RULE stage to
// the selectors of yrpp_b3_pod.inc, including the pre-unlimbo query.
enum PodQuery { Angle=1,Height,Speed,Delay,Attached,Entry,Puff,Ground,Trail,Weapon,LandOnly };
void ConfigurePod(State& s,const Rules& c) {
    PodPlan p{};
    const double angle=c.real("DropPod.Angle",-1,0.001,1.5707963267948966);
    p.angle=angle<0 ? -1 : int(angle*1000000.+0.5);
    p.height=c.number("DropPod.Height",-1,1,32767);
    p.speed=c.number("DropPod.Speed",-1,1,32767);
    p.delay=c.number("DropPod.Trailer.SpawnDelay",-1,0,65535);
    p.attach=c.flag("DropPod.Trailer.Attached",-1);
    p.land=c.flag("DropPod.Weapon.HitLandOnly",-1);
    char asset[32]{};
    if (c.text("DropPod.AirImage",asset)==Result::Applied &&
        !std::strpbrk(asset,"/\\:*?\"<>|") && _stricmp(asset,"none")) {
        const auto length=std::strlen(asset);
        if (length>4 && !_stricmp(asset+length-4,".shp") && !std::strstr(asset,".."))
            std::memcpy(p.image,asset,sizeof(asset));
        else if (length && length<=27 && !std::strchr(asset,'.')) sprintf_s(p.image,"%s.shp",asset);
    }
    c.text("DropPod.AtmosphereEntry",p.entry);
    c.text("DropPod.Puff",p.puff);
    c.text("DropPod.Trailer",p.trail);
    c.text("DropPod.Weapon",p.weapon);
    YRpp::Ini::Read<196>(c.ini,c.section,"DropPod.GroundAnim",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view list) {
            const auto comma=list.find(',');
            const auto a=list.substr(0,comma);
            const auto b=comma==list.npos ? a : list.substr(comma+1);
            char first[96]{},second[96]{};
            if (b.find(',')!=b.npos || !Text::ParseName(a,first) || !Text::ParseName(b,second)) return false;
            std::memcpy(p.ground[0],first,sizeof(first));
            std::memcpy(p.ground[1],second,sizeof(second));
            return true;
        });
    if (p.angle>=0 || p.height>=0 || p.speed>=0 || p.delay>=0 || p.attach>=0 || p.land>=0 ||
        *p.image || *p.entry || *p.puff || *p.trail || *p.weapon || *p.ground[0]) s.pods.insert_or_assign(c.section,p);
    else if (auto it=s.pods.find(c.section);it!=s.pods.end()) s.pods.erase(it);
}
void ConfigureChutes(State& s,const Rules& general) {
    if (s.chutesReady || !s.api->catalog) return;
    const int count=s.api->catalog(YR_TYPE_BULLET,-1,nullptr,0);
    if (count<0) return;
    // No reverse INI index is exposed. One catalog pass per scenario,
    // keeping only enabled types. No type scan or INI lookup on creation.
    decltype(s.chutes) plans;
    int fieldBullet=-1;
    s.projectiles.immediate=general.flag("InvisoLatencyFix",0)!=0;
    s.landings.projectile=-1;
    for (int i=0;i<count;++i) {
        char id[128]{};
        if (s.api->catalog(YR_TYPE_BULLET,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
        const Rules c{general.ini,id};
        if (s.landing && !_stricmp(id,"<none>")) s.landings.projectile=s.landings.projectile==-1 ? i : -2;
        if (s.radiation.emit && !_stricmp(id,"<none>"))
            fieldBullet=fieldBullet==-1 ? i : -2;
        BindReturn(s,c,i);
        s.projectiles.bind(c,general,i);
        BindFlightPlan(s,c,i);
        if (s.api->struct_size>=offsetof(YR_ActionsV1,initial_facing)+sizeof(s.api->initial_facing) && s.api->initial_facing)
            s.api->initial_facing(i,c.flag("VerticalInitialFacing",2));
        if (s.intercepts.contact) BindIncoming(s,c,i);
        if (s.projectiles.effects) {
            char child[128]{};
            if (c.text("AirburstWeapon",child)==Result::Applied) {
                const int fx=c.flag("AirburstWeapon.UseFiringEffects",
                    Rules{c.ini,"CombatDamage"}.flag("AirburstWeapon.UseFiringEffects",0));
                auto [entry,added]=s.childEffects.try_emplace(child,fx);
                if (!added && entry->second!=fx) entry->second=-1;
            }
        }
        // Always read the shared art keys in order. Without a renderer,
        // keep PATH_RESULT for flight, but no local laser state or work.
        if (s.trailPath || s.trailPlan)
            MotionArt::Bind(s,c,PhobosTrails::Runtime::bullet|uint32_t(i));
        char path[32]{};
        if (c.text("Trajectory",path)!=Result::Applied) path[0]=0;
        const auto* actions=s.projectileActions;
        const auto metrics=actions ? actions->shot_metrics : nullptr;
        // Only claim a native projectile after validating the entire plan.
        // Old hosts retain the conservative reader and never receive a bind.
        const uint32_t modifiers=c.flag("ApplyRangeModifiers",0) ? YR_SHOT_MODIFIERS:0;
        bool claimed=false;
        int contactSnap=0;
        const char* reason="unrecognized type or unavailable host service";
        auto claim=[&](bool physical,bool through=false,int distance=0,uint32_t extra=0) {
            const uint32_t flags=YR_SHOT_CUSTOM | modifiers | (physical ? YR_SHOT_PHYSICAL:0) |
                (through ? YR_SHOT_THROUGH:0) | extra;
            // A legacy host cannot replace the mobile target at shot birth.
            if ((extra&YR_SHOT_GROUND_FOOT) && !actions) return false;
            reason="host rejected type binding";
            claimed=!actions || actions->bind_trajectory(i,flags,distance)==1;
            return claimed;
        };
        if (s.projectiles.terminal) {
            const bool defaultSilent=!_stricmp(path,"Engrave") ||
                c.number("ProximityImpact",0,INT_MIN,INT_MAX)!=0 ||
                c.number("DisperseCycle",0,INT_MIN,INT_MAX)!=0;
            if (c.flag("PeacefulVanish",defaultSilent)) s.projectiles.silent.insert(i);
        }
        if (s.initial && (!_stricmp(path,"Straight") || !_stricmp(path,"Bombard"))) {
            StraightPath plan;
            const bool bombard=!_stricmp(path,"Bombard");
            reason=bombard ? "unsupported rise, scatter or common projectile settings":
                "unsupported direction, confinement or common projectile settings";
            const bool accepted=plan.read(c,bombard,!bombard,false,metrics) &&
                (!plan.confine || s.ops->surface) &&
                (!plan.dropLead || (s.flightRules && s.flightPlans.contains(i) && s.refs && s.shotRetire && s.trailPath)) &&
                (!(plan.geometry() || plan.confine || plan.lead || plan.turnLead) ||
                    (s.refs && s.shotBirth && s.shotRetire && s.trailPath && s.ops->actor)) &&
                claim(true,plan.through,bombard ? 0:plan.detonate,plan.launchFlags());
            if (accepted) {
                s.straight.emplace(i,plan);
                if (!plan.through) contactSnap=plan.snap;
            }
            if (bombard) {
                auto it=s.flightPlans.find(i);
                if (it!=s.flightPlans.end()) {
                    auto& profile=it->second.profile.bombard;
                    auto& v=profile.base;
                    if (!accepted) v.bombard=v.turnCount=0;
                    else {
                        v.height=plan.height;v.gravity=plan.gravity;v.fall=plan.speed;
                        if (metrics && v.bombard) {
                            profile.percent=plan.percent;profile.shift=plan.scatter.shift;
                            v.struct_size=sizeof(profile);
                        }
                        if (plan.turnLead) v.lead=0; // defer the correction to the apex
                    }
                }
            }
        }
        if (s.initial && s.trailPath && s.refs && !_stricmp(path,"Missile")) {
            reason="unsupported missile or common projectile settings";
            MissilePath plan;
            if (plan.read(c,metrics) && (!plan.ignoreWater || actions) &&
                claim(true,false,plan.unique ? -1:0,YR_SHOT_MISSILE | plan.launchFlags() | (plan.ignoreWater ? YR_SHOT_IGNORE_WATER_FLOOR:0))) {
                s.missiles.emplace(i,plan);
                contactSnap=plan.snap;
            }
        }
        if (s.initial && s.shotBirth && s.refs && s.checkFlight && (!_stricmp(path,"Engrave") || !_stricmp(path,"Tracing"))) {
            reason="unsupported virtual projectile settings or facing service";
            VirtualPath plan;
            if (plan.read(c,!_stricmp(path,"Tracing"),metrics,s.flightRules!=0) &&
                ((plan.allowTurning && !plan.offset.facing) || (s.bounce && s.bounce->facing)) &&
                claim(false,false,0,plan.trace && (plan.retarget || plan.modifyRange) ? YR_SHOT_TRACING:0)) s.virtualShots.emplace(i,plan);
        }
        if (s.initial && s.ops->surface && !_stricmp(path,"Parabola")) {
            reason="unsupported parabola settings or bounce services";
            ParabolaPath plan;
            if (plan.read(c,metrics) && (!plan.bounces || s.bounce) &&
                (!(plan.bounces || plan.lead || plan.shifted() || plan.inaccurate) || (s.refs && s.shotBirth && s.shotRetire && s.trailPath)) &&
                (!plan.lead || s.ops->actor) && claim(true,false,0,plan.launchFlags())) {
                s.arcs.emplace(i,plan);
                contactSnap=plan.snap;
            }
        }
        // Mix ActualTrajectory::OnPreDetonate uses the accepted plan's
        // radius after DetonateOnObstacle replaces the target. Do not
        // advertise a Bombard prefix that the host could not initialize.
        if (contactSnap>0 && actions) {
            if (auto it=s.flightPlans.find(i);it!=s.flightPlans.end()) {
                auto& profile=it->second.profile;
                auto& v=profile.bombard.base;
                if ((v.barriers&3) && (!v.bombard || v.struct_size>=sizeof(profile.bombard))) {
                    profile.target_snap_distance=contactSnap;
                    v.struct_size=sizeof(profile);
                }
            }
        }
        if (claimed) s.runs.trajectories.emplace(id,true);
        else if (modifiers && actions) actions->bind_trajectory(i,modifiers,0);
        if (*path && s.trajectoryLog) {
            char line[384]{};
            std::snprintf(line,sizeof(line),"[Trajectory] projectile=%s type=%s bind=%s detail=%s",id,path,
                claimed ? "ok":"skipped",claimed ? (actions ? "native priority":"legacy host"):reason);
            s.trajectoryLog(s.trajectoryLogContext,line);
        }
        if (!c.flag("Parachuted",0)) continue;
        char name[96]{};
        if (c.text("BombParachute",name)==Result::Missing) general.text("BombParachute",name);
        plans.emplace(i,ChutePlan{name,c.number("Parachuted.FallRate",1,0,32767),
            c.number("Parachuted.MaxFallRate",INT_MIN,-32767,0)});
    }
    // Sparse keys only. Several projectile types may return one weapon.
    for (const auto& [key,item]:s.returns) s.returnNames.emplace(item.weapon,-1);
    s.chutes.swap(plans);
    s.radiation.defaultBullet=fieldBullet;
    s.chutesReady=true;
}
void IndexEffectSounds(State& s) {
    // The sound asset query is restricted to voice/view callbacks.
    // Only enumerate on the first named sound in this ruleset.
    if (!s.soundsIndexed) {
        const int n=s.api->catalog(YR_CATALOG_SOUND,-1,nullptr,0);
        if (n<0 || n>65536) return;
        decltype(s.grinderSounds) names;
        for (int i=0;i<n;++i) {
            char name[96]{};
            if (s.api->catalog(YR_CATALOG_SOUND,i,name,sizeof(name))!=1 || !*name || name[95]) continue;
            auto [it,added]=names.try_emplace(name,i);
            if (!added) it->second=-1;
        }
        s.grinderSounds.swap(names);s.soundsIndexed=true;
    }
}
// Mix Building/Body.cpp CanGrindTechno. Host ownership, absorption,
// radio and landing checks precede this veto. Never undo another veto.
void BindGrinder(State& s,const Rules& c,int index) {
    s.grinders.erase(index);
    State::Grinder p;
    if (s.economy && (!MobileTypeSet(s,c,"Grinding.AllowTypes",p.allow) ||
                      !MobileTypeSet(s,c,"Grinding.DisallowTypes",p.deny))) {
        p.allow.clear();p.deny.clear();
    }
    p.silentDeath=c.flag("Grinding.PlayDieSound",1)==0 && s.grindAudio;
    char sound[96]{};
    if (s.api->catalog && c.text("Grinding.Sound",sound)==Result::Applied && s.grindAudio) {
        IndexEffectSounds(s);
        const auto it=s.grinderSounds.find(sound);
        if (it!=s.grinderSounds.end()) p.sound=it->second;
    }
    if (s.grindResult && c.text("Grinding.Weapon",p.weapon)==Result::Applied && *p.weapon)
        p.required=c.number("Grinding.Weapon.RequiredCredits",0,0,INT_MAX);
    else *p.weapon=0;
    if (*p.weapon || p.silentDeath || p.sound>=0 || !p.allow.empty() || !p.deny.empty())
        s.grinders.emplace(index,std::move(p));
}
const State::Grinder* GrinderFor(const State& s,const YR_BEventV1& e) noexcept {
    if (s.grinders.empty() || !s.reader || !e.actor.registration ||
        e.actor.kind!=YR_TECHNO_BUILDING || !e.actor.generation || e.actor.generation!=e.owner.generation ||
        !e.target.registration || e.target.generation!=e.actor.generation ||
        (e.target.kind!=YR_TECHNO_INFANTRY && e.target.kind!=YR_TECHNO_UNIT)) return nullptr;
    YR_TechnoSnapshotV1 site{};
    if (s.reader->read(&e.actor,YR_TECHNO_ANY_TYPE,&site)!=YR_TECHNO_OK ||
        site.strength<=0 || (site.flags&YR_TECHNO_IN_LIMBO)) return nullptr;
    if (e.stage==YR_B_GRIND_RESULT && e.type_index!=site.type_index) return nullptr;
    const auto it=s.grinders.find(site.type_index);
    return it==s.grinders.end() ? nullptr:&it->second;
}
int32_t __cdecl GrindResult(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_GRIND_RESULT || e->kind!=YR_B_GRIND_ROF || e->original!=-1 ||
        e->current!=-1 || e->tick<0 || e->type_index<0 || !e->data.grind_result.weapon_rof ||
        e->data.grind_result.credits<0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    const auto* p=s.grindResult ? GrinderFor(s,*e) : nullptr;
    if (!p || !*p->weapon || !s.ops || !s.ops->asset || e->target.id<=0) return YR_B_PASS;
    const int index=s.ops->asset(e->actor.generation,YR_TYPE_WEAPON,p->weapon,-1);
    if (index<0) return YR_B_PASS;
    const int rof=e->data.grind_result.weapon_rof(index);
    if (!s.grindBook.credit(e->actor,e->type_index,e->data.grind_result.credits,e->tick,
                            p->required,rof)) return YR_B_PASS;
    out->value=index;
    return YR_B_STOP;
} catch (...) {return YR_B_PASS;}
int32_t __cdecl GrindAudio(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_GRIND_AUDIO) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto* p=s.grindAudio ? GrinderFor(s,*e):nullptr;
    if (!p) return YR_B_PASS;
    if (e->kind==1 && p->silentDeath) out->value=0;
    else if (e->kind==2 && p->sound>=0) out->value=p->sound;
    else return YR_B_PASS;
    return YR_B_SET;
}
#include "ai_rebuild.inc"
#include "ai_house.inc"
#include "ai_station.inc"
int32_t __cdecl EconomyDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_ECONOMY) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (!s.economy || !s.economyReady) return YR_B_PASS;
    // SharedOrders::Grant identifies the issuer, not a type.
    if (e->kind==YR_B_ECON_SHARE) return SharePolicy(s.shareControl,*e,*out);
    if (e->kind==YR_B_ECON_HUNT || e->kind==YR_B_ECON_KEEP_CENTER ||
        e->kind==YR_B_ECON_FIRST_ALLY || e->kind==YR_B_ECON_DROP_NODE)
        return HouseDecision(s,*e,*out);
    if (e->type_index<0) return YR_B_PASS;
    if (e->kind==YR_B_ECON_AUTO_REPAIR) return s.repair.query(*e,*out);
    if (e->kind==YR_B_ECON_INHERIT) {
        if (!s.succession.deny(*e,s.reader)) return YR_B_PASS;
        out->value=0;
        return YR_B_SET;
    }
    if (e->kind==YR_B_ECON_STATION) return AutoRepairStation(s,*e,*out);
    if (e->kind==YR_B_ECON_COLLECT) {
        // Mix Hooks.VeinholeMonster.cpp:238. A dual-role unit can take
        // either resource. Only the host owns the tile and storage.
        const unsigned facts=e->instance;
        if (e->original!=-1 || e->current!=-1 || e->actor.kind!=YR_TECHNO_UNIT ||
            e->actor.id<=0 || !e->actor.registration || !e->actor.generation ||
            e->actor.generation!=e->owner.generation || (facts&~15u) || (facts&12u)==12u)
            return YR_B_PASS;
        out->value=(facts&5u)==5u ? 1 : (facts&10u)==10u ? 2 : 0;
        return YR_B_SET;
    }
    if (e->kind==YR_B_ECON_JAM_STEP && s.jamRetire) {
        const auto it=s.radar.delays.find(uint64_t(e->type_index)*4+e->actor.kind);
        return static_cast<State*>(user)->jamClock.sample(*e,
            it==s.radar.delays.end() ? s.radar.delay:it->second,*out);
    }
    if (e->kind==YR_B_ECON_JAM) return JamDecision(s,*e,*out);
    if (e->kind==YR_B_ECON_CAPTURE_SELL || e->kind==YR_B_ECON_DEFEND) {
        const auto kind=e->actor.kind;
        if (!e->actor.registration || !e->actor.generation || e->actor.generation!=e->owner.generation ||
            e->actor.id<=0) return YR_B_PASS;
        if (e->kind==YR_B_ECON_CAPTURE_SELL) {
            if (kind!=YR_TECHNO_BUILDING || !s.keepCaptured.contains(e->type_index)) return YR_B_PASS;
        } else if ((kind!=YR_TECHNO_INFANTRY && kind!=YR_TECHNO_UNIT) ||
                   !s.skipDefence.contains(uint64_t(e->type_index)*4+kind)) return YR_B_PASS;
        out->value=0;
        return YR_B_SET;
    }
    if (e->kind==YR_B_ECON_GRIND) {
        const auto* p=GrinderFor(s,*e);
        if (!p || e->type_index>INT_MAX/4) return YR_B_PASS;
        const int key=4*e->type_index+e->target.kind;
        if ((p->allow.empty() || p->allow.contains(key)) && !p->deny.contains(key)) return YR_B_PASS;
        out->value=0;
        return YR_B_SET;
    }
    if (e->kind==YR_B_ECON_REPAIR) {
        if (!s.repairCost || !s.fallSpeed) return YR_B_PASS;
    } else {
        if (!e->actor.registration || !e->actor.generation || e->actor.id<=0) return YR_B_PASS;
        if (e->kind==YR_B_ECON_RESCAN && e->actor.kind==YR_TECHNO_UNIT) {
            if (!s.rescanMiners.contains(e->type_index)) return YR_B_PASS;
        } else if (e->kind==YR_B_ECON_STORAGE && e->actor.kind==YR_TECHNO_BUILDING) {
            if (unsigned(e->original)>3 || unsigned(s.storageSlot)>3 ||
                e->original==s.storageSlot || !s.storageRefineries.contains(e->type_index)) return YR_B_PASS;
            out->value=s.storageSlot;
            return YR_B_SET;
        } else if (e->kind==YR_B_ECON_REFINERY && e->actor.kind==YR_TECHNO_BUILDING) {
            if (!s.normalRefineries.contains(e->type_index)) return YR_B_PASS;
        } else return YR_B_PASS;
    }
    out->value=1;
    return YR_B_SET;
}
// The existing type index uses at most 33 bits (nonnegative int32, 4 kinds).
// Keep the independent loaded-carrier option in the same cleared set.
constexpr uint64_t LoadedStopKey(int index,int kind) noexcept {
    return (uint64_t{1}<<63) | (uint64_t(index)*4+kind);
}
int32_t __cdecl DropDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->type_index<0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (e->stage==YR_B_UNIT_RULE && s.fallSpeed && s.economy && s.repairCost &&
        e->kind==YR_B_RULE_REPAIR) {
        // Mix Hooks.BugFixes: do not truncate the number of repair steps.
        const auto& d=e->data.unit_rule;
        if (d.a<0 || d.b<=0 || !(d.x>=1 && d.x<=INT_MAX) || int(d.x)!=d.x ||
            !(d.y>=0) || !std::isfinite(d.y)) return YR_B_PASS;
        const double steps=d.b>d.x ? double(d.b)/d.x : 1.;
        const double cost=(d.a/steps)*d.y;
        if (!(cost<=INT_MAX)) return YR_B_PASS;
        out->value=cost<1 ? 1 : int(cost);
        return YR_B_SET;
    }
    if (e->stage==YR_B_UNIT_RULE && s.fallSpeed && e->actor.registration && e->actor.generation) {
        const auto& data=e->data.unit_rule;
        if ((e->kind==YR_B_RULE_DOCK_START || e->kind==YR_B_RULE_DOCK_ALLOW) &&
            e->actor.kind==YR_TECHNO_UNIT && s.quickMiners.contains(e->type_index)) {
            // Status2 tests the native Dock list in facing order 0..7.
            // Only the host may establish compatible type and ownership.
            if (e->kind==YR_B_RULE_DOCK_START) out->value=0;
            else {
                if (unsigned(data.a)>=8 || !e->target.registration ||
                    e->target.generation!=e->actor.generation || e->target.kind!=YR_TECHNO_BUILDING)
                    return YR_B_PASS;
                out->value=1;
            }
            return YR_B_SET;
        }
        if (e->kind==YR_B_RULE_HEALTH_FIRST && unsigned(e->actor.kind)<=YR_TECHNO_BUILDING) {
            const auto plan=s.autoChange.find(uint64_t(e->type_index)*4+e->actor.kind);
            if (plan==s.autoChange.end() || plan->second.ammo<0) return YR_B_PASS;
            out->value=0;
            return YR_B_SET;
        }
        if (e->kind==YR_B_RULE_MOVING_EXEMPTIONS && e->actor.kind==YR_TECHNO_INFANTRY &&
            s.walkingFire.contains(e->type_index)) {
            // Only the two checks at Mix 51C9B8 and 51CAAC.
            out->value=3;
            return YR_B_SET;
        }
        if (e->kind==YR_B_RULE_FIRING_INDEX && s.runs.ready && !s.followFire.empty() &&
            data.a>=0 && data.b>1 && data.x>=0 && data.x<=65535 && int(data.x)==data.x &&
            data.y>=0 && data.y<512 && int(data.y)==data.y &&
            s.followFire.contains(CombatOrdinal(s,*e,YR_TYPE_WEAPON,data.a))) {
            // Mix Anim/Body.cpp:91 and GeneralUtils::GetItemForDirection.
            // Only attached updates. Initial world muzzle and occupant
            // animations remain native. The stored FLH is already signed.
            const auto bits=std::bit_width(unsigned(data.b))-1;
            const unsigned dir=unsigned(data.x);
            unsigned result=0;
            if (bits==16) result=dir;
            else if (bits>=3 && bits<16) {
                const auto n=1u<<bits;
                result=(((dir*n+32768u)>>16)+(n>>3))&(n-1);
            }
            out->value=int(result);
            return YR_B_SET;
        }
        if (e->kind==YR_B_RULE_STOP_APPROACH) {
            // The caller already requires StopWhenInRange, movement and range.
            // Only override the loaded OpenTopped exception, never pursuit.
            if (data.a!=1 || data.low!=0 || data.high!=1 || e->original || e->current ||
                e->actor.id<=0 || unsigned(e->actor.kind)>=YR_TECHNO_BUILDING ||
                (e->owner.generation && e->owner.generation!=e->actor.generation) ||
                !s.pursue.contains(LoadedStopKey(e->type_index,e->actor.kind))) return YR_B_PASS;
            out->value=1;
            return YR_B_SET;
        }
        if (e->kind==YR_B_RULE_PURSUIT && unsigned(data.a)<=1 && unsigned(data.b)<=1 &&
            unsigned(e->actor.kind)<YR_TECHNO_BUILDING &&
            s.pursue.contains(uint64_t(e->type_index)*4+e->actor.kind)) {
            out->value=!(data.a && data.b);
            return YR_B_SET;
        }
        if (e->kind==YR_B_RULE_FRENZY_NAV && s.strikeReady && s.frenzyMission>=0 &&
            data.a==s.frenzyMission) {
            out->value=1;
            return YR_B_SET;
        }
        if (e->kind==YR_B_RULE_SCATTER_DEFAULT && s.scatter>=0 && data.a>=0) {
            // The host only requests a default for an unspecified local key.
            out->value=s.scatter;
            return YR_B_SET;
        }
        if (e->kind==YR_B_RULE_ABDUCT_DRIVER && s.runs.ready && !s.abduct.empty() &&
            e->target.registration && e->target.generation==e->actor.generation &&
            e->target.id>0 && e->target.id!=e->actor.id && unsigned(e->target.kind)<=YR_TECHNO_AIRCRAFT) {
            const auto it=s.abduct.find(CombatOrdinal(s,*e,YR_TYPE_WEAPON,data.a));
            if (it==s.abduct.end()) return YR_B_PASS;
            out->value=it->second;
            return YR_B_SET;
        }
    }
    const char* name=nullptr;
    int value=-1,kind=YR_TYPE_ANIM;
    if (e->stage==YR_B_UNIT_RULE && s.fallSpeed && e->kind==YR_B_RULE_PROJECTILE_FALL) {
        if (s.chutes.empty()) return YR_B_PASS;
        const auto it=s.chutes.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        if (it==s.chutes.end()) return YR_B_PASS;
        const auto& f=e->data.unit_rule;
        const int cap=it->second.cap==INT_MIN ? f.b : it->second.cap;
        const auto next=std::max<int64_t>(cap,int64_t(f.a)-it->second.rate);
        if (next< -32767 || next>0) return YR_B_PASS;
        out->value=int(next);
        return YR_B_SET;
    }
    if (e->stage==YR_B_CHUTE && s.chute && e->kind==YR_B_PROJECTILE) {
        if (s.chutes.empty()) return YR_B_PASS;
        const auto it=s.chutes.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        if (it==s.chutes.end()) return YR_B_PASS;
        name=it->second.name.c_str();
        const auto generation=e->owner.generation ? e->owner.generation : e->actor.generation;
        if (*name && _stricmp(name,"none") && _stricmp(name,"<none>") && generation && s.ops && s.ops->asset)
            value=s.ops->asset(generation,YR_TYPE_ANIM,name,-1);
        out->value=value<0 ? YR_B_CHUTE_NO_ART : value;
        return YR_B_SET;
    } else if (e->stage==YR_B_POD_RULE && s.pod && e->data.scene.type_name) {
        const auto it=s.pods.find(e->data.scene.type_name);
        if (it==s.pods.end()) return YR_B_PASS;
        const auto& p=it->second;
        switch (e->kind) {
        case Angle:value=p.angle;break;
        case Height:value=p.height;break;
        case Speed:value=p.speed;break;
        case Delay:value=p.delay;break;
        case Attached:value=p.attach;break;
        case LandOnly:value=p.land;break;
        case Entry:name=p.entry;break;
        case Puff:name=p.puff;break;
        case Ground:name=p.ground[e->data.scene.flags&1];break;
        case Trail:name=p.trail;break;
        case Weapon:name=p.weapon;kind=YR_TYPE_WEAPON;break;
        default:return YR_B_PASS;
        }
    } else return YR_B_PASS;
    if (name && *name) {
        if (!_stricmp(name,"none") || !_stricmp(name,"<none>")) {
            out->value=-1;
            return YR_B_SET;
        }
        const auto generation=e->owner.generation ? e->owner.generation : e->actor.generation;
        if (!s.ops || !s.ops->asset || !generation) return YR_B_PASS;
        value=s.ops->asset(generation,kind,name,-1);
    }
    if (value<0) return YR_B_PASS;
    out->value=value;
    return YR_B_SET;
}
