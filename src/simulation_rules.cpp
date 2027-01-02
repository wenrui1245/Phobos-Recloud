// SPDX-License-Identifier: GPL-3.0-or-later
#include "simulation_rules.h"
#include "escape_rules.h"
#include "straight_lead.h"
#include "ai_initial.inc"
#include "anim_damage.h"
#include "rule_views.h"
#include "attach_events.h"
#include "type_values.h"
#include "health_display.h"
#include "yrpp_services.hpp"
#include "yrpp_a_sync_api.h"
#include "yrpp_a_refs_api.h"
#include "techno_ref_api.h"
#include <algorithm>
#include <bit>
#include <climits>
#include <cfloat>
#include <cstdio>
#include <limits>
#include <vector>

namespace PhobosSimulation {
namespace {
using namespace PhobosRules;
constexpr uint64_t provider=PhobosAttach::moduleKey;
// Bump with simulation semantics. The host separately hashes the exact
// layers and text read during configure, in deterministic provider order.
constexpr uint64_t config=PhobosAttach::moduleConfig;
constexpr uint32_t ParamBit(unsigned id) {return 1u<<(id-1);}
constexpr auto warpParameters=ParamBit(YR_PARAM_WARP_TRIGGER)|ParamBit(YR_PARAM_WARP_FACTOR)|
    ParamBit(YR_PARAM_WARP_MIN_TICKS)|ParamBit(YR_PARAM_WARP_MIN_DISTANCE)|
    ParamBit(YR_PARAM_WARP_CLEAR_TICKS)|ParamBit(YR_PARAM_WARP_PRE_TICKS)|ParamBit(YR_PARAM_WARP_SPHERE_TICKS)|
    ParamBit(YR_PARAM_OPEN_WARP_CELLS)|ParamBit(YR_PARAM_KEEP_WARP_CELLS);
constexpr auto parameters=ParamBit(YR_PARAM_SEATED_RELOAD)|warpParameters|ParamBit(YR_PARAM_HARVEST_RATE)|ParamBit(YR_PARAM_CURLEY_SHUFFLE)|ParamBit(YR_PARAM_DEPLOY_ALLOWED)|ParamBit(YR_PARAM_DEPLOY_TYPE)|
    ParamBit(YR_PARAM_UNDEPLOY_TYPE)|ParamBit(YR_PARAM_TUNNEL_DISTANCE)|ParamBit(YR_PARAM_TUNNEL_PATH)|
    ParamBit(YR_PARAM_TUNNEL_Z)|ParamBit(YR_PARAM_TUNNEL_BASE)|ParamBit(YR_PARAM_DIG_DOWN_BASE)|
    ParamBit(YR_PARAM_DIG_UP_BASE)|ParamBit(YR_PARAM_DIG_START_TICKS)|ParamBit(YR_PARAM_DIG_END_TICKS);

#include "manual_reload.inc"
ModuleInput::Command ResolveInput(void* user,const YR_SyncInputV1& in) noexcept {
    if (!in.modifiers && in.key==YR_B_INPUT_STANCE) return ModuleInput::Aggressive;
    if (!in.modifiers && in.key==YR_B_INPUT_RELOAD) return ModuleInput::ManualReload;
    if (in.key==YR_B_INPUT_REPAIR) {
        const auto& s=*static_cast<const State*>(user);
        return Repair::Key(s.ui && s.repair.enabled,in);
    }
    const auto key=in.key|in.modifiers;
    const auto& s=*static_cast<const State*>(user);
    if (s.stance.api && in.key && !(in.key&in.modifiers) && local.aggressive!=local.ceaseFire) {
        if (key==local.aggressive) return ModuleInput::Aggressive;
        if (key==local.ceaseFire) return ModuleInput::CeaseFire;
    }
    return Manual::Key(user,in);
}
void ExecuteInput(void* user,uint64_t token,ModuleInput::Command id,const YR_SyncNoticeV1& n) noexcept {
    if (id==ModuleInput::AutoRepair) static_cast<State*>(user)->repair.Execute(n);
    else if (id==ModuleInput::ManualReload) Manual::Execute(user,token,id,n);
    else if ((id==ModuleInput::Aggressive || id==ModuleInput::CeaseFire) && n.base.size==sizeof(int32_t) && n.base.data) {
        int32_t desired;std::memcpy(&desired,n.base.data,sizeof(desired));
        const auto* api=static_cast<State*>(user)->stance.api;
        if (api && unsigned(desired)<=1) api->apply(token,&n.selected,n.source_id,id==ModuleInput::Aggressive ? 1:2,desired);
    }
}
bool RepairBound(const State& s) noexcept {
    // UI_OPTION is local and excluded from the simulation manifest.
    // Its availability must never affect dispatch, validation or restore.
    return (s.commands.routes.enabled&Repair::mask) && s.economy;
}
void __cdecl Dispatch(void* user,uint64_t token,const YR_SimNoticeV1* n) noexcept {
    if (user && n && n->struct_size>=sizeof(*n) && n->event)
        static_cast<State*>(user)->commands.dispatch(user,token,n);
}
void __cdecl LocalCommand(void* user,const YR_SyncInputV1* n) noexcept {
    if (user) static_cast<State*>(user)->commands.post(user,n);
}

#include "infantry_idle.inc"
int32_t __cdecl TypeRate(void* context,const YR_ParameterV1* in,YR_RateV1* out) noexcept {
    if (!context || !in || in->struct_size<sizeof(*in) || !out || in->type<0) return 0;
    const auto& s=*static_cast<const State*>(context);
    if (in->parameter==YR_RATE_IDLE) {
        if (in->actor.kind!=YR_TECHNO_INFANTRY || !in->actor.registration || !in->actor.generation ||
            !s.idleBound || s.idleRates.empty()) return 0;
        const auto it=s.idleRates.find(in->type);
        if (it==s.idleRates.end()) return 0;
        *out=it->second;
        return 1;
    }
    if (in->parameter!=YR_RATE_DUMP || in->actor.kind!=YR_TECHNO_UNIT) return 0;
    const auto it=s.mining.find(in->type);
    if (!s.dumpBound || it==s.mining.end() || it->second.dump<0) return 0;
    out->lower_bits=out->upper_bits=std::bit_cast<uint64_t>(it->second.dump);
    return 1;
}

int32_t __cdecl Query(void* context,const YR_ParameterV1* in,int32_t* out) noexcept {
    if (!context || !in || in->struct_size<sizeof(*in) || !out ||
        in->type<0) return 0;
    const auto& state=*static_cast<const State*>(context);
    if (in->parameter==YR_PARAM_SEATED_RELOAD) {
        if (in->actor.kind!=YR_TECHNO_INFANTRY || !in->actor.registration || !in->actor.generation ||
            in->actor.id<=0 || !state.manual.seated.contains(in->type)) return 0;
        *out=1;return 1;
    }
    if (in->parameter==YR_PARAM_HARVEST_RATE && in->actor.kind==YR_TECHNO_UNIT) {
        const auto it=state.mining.find(in->type);
        if (it==state.mining.end() || it->second.load<0) return 0;
        *out=it->second.load;
        return 1;
    }
    if (in->parameter>0 && in->parameter<=32 && (warpParameters&ParamBit(in->parameter))) {
        if (unsigned(in->actor.kind)>YR_TECHNO_BUILDING) return 0;
        const auto found=state.warps.find(uint64_t(in->type)*4+in->actor.kind);
        if (found==state.warps.end()) return 0;
        const auto& p=found->second;
        int v=-1;
        switch (in->parameter) {
        case YR_PARAM_WARP_TRIGGER:v=p.trigger;break;
        case YR_PARAM_WARP_FACTOR:v=p.factor;break;
        case YR_PARAM_WARP_MIN_TICKS:v=p.minimum;break;
        case YR_PARAM_WARP_MIN_DISTANCE:v=p.threshold;break;
        case YR_PARAM_WARP_CLEAR_TICKS:v=p.clear;break;
        case YR_PARAM_WARP_PRE_TICKS:v=p.pre;break;
        case YR_PARAM_WARP_SPHERE_TICKS:v=p.post;break;
        case YR_PARAM_OPEN_WARP_CELLS:v=p.carrier;break;
        case YR_PARAM_KEEP_WARP_CELLS:
            if (p.lock) v=p.keep<0 ? in->value:p.keep;
            break;
        }
        if (v<0) return 0;
        *out=v;return 1;
    }
    if (in->actor.kind==YR_TECHNO_AIRCRAFT && in->parameter==YR_PARAM_CURLEY_SHUFFLE) {
        const auto it=state.flight.find(in->type);
        if (it==state.flight.end() || it->second.shuffle<0) return 0;
        *out=it->second.shuffle;
        return 1;
    }
    if (in->actor.kind==YR_TECHNO_INFANTRY) {
        const auto it=state.infantry.find(in->type);
        if (it==state.infantry.end()) return 0;
        const auto& rule=it->second;
        if (in->parameter==YR_PARAM_DEPLOY_ALLOWED && rule.deploy>=0) *out=1;
        else if (in->parameter==YR_PARAM_DEPLOY_TYPE && rule.deploy>=0) *out=rule.deploy;
        else if (in->parameter==YR_PARAM_UNDEPLOY_TYPE && rule.undeploy>=0) *out=rule.undeploy;
        else return 0;
        return 1;
    }
    if (in->actor.kind!=YR_TECHNO_UNIT) return 0;
    const auto& rules=state.types;
    const auto it=rules.find(in->type);
    if (it==rules.end()) return 0;
    const auto& t=it->second;
    int value=-1;
    switch (in->parameter) {
    case YR_PARAM_TUNNEL_DISTANCE: value=t.distance; break;
    case YR_PARAM_TUNNEL_PATH: value=t.path; break;
    case YR_PARAM_TUNNEL_Z:
        if (!t.height) return 0;
        *out=t.height;
        return 1;
    case YR_PARAM_TUNNEL_BASE: value=t.speed; break;
    case YR_PARAM_DIG_DOWN_BASE: value=t.down; break;
    case YR_PARAM_DIG_UP_BASE: value=t.up; break;
    case YR_PARAM_DIG_START_TICKS: value=t.start; break;
    case YR_PARAM_DIG_END_TICKS: value=t.end; break;
    default: return 0;
    }
    if (value<0) return 0;
    *out=value;
    return 1;
}
void TunnelRules(State& state,const Rules& c,const Rules& general,int index) {
    Tunnel t;
    t.distance=general.number("TunnelSimpleDistTooFar",-1,0,INT_MAX);
    t.path=general.number("TunnelPathingDistTooFar",-1,0,INT_MAX);
    t.height=c.number("SubterraneanHeight",general.number("SubterraneanHeight",0,-32768,-1),-32768,-1);
    // Mix INIParser::ReadSpeed. Live multipliers are applied once by the host.
    // A negative type override (including a map reset) selects General.
    // If both are absent, leave the native step and its rounding untouched.
    double speed=c.real("SubterraneanSpeed",-1,-DBL_MAX,DBL_MAX);
    if (speed<0) speed=general.real("SubterraneanSpeed",-1,0,DBL_MAX);
    if (speed>=0) t.speed=std::min(255,int(std::min(100.,speed)*256./100.));
    t.down=c.number("DigInSpeed",-1,1,32768);
    t.up=c.number("DigOutSpeed",-1,1,32768);
    const int start=c.number("DigStartROT",0,1,INT_MAX);
    const int end=c.number("DigEndROT",0,1,INT_MAX);
    if (start) t.start=64/start;
    if (end) t.end=64/end;
    if (t.height || t.distance>=0 || t.path>=0 || t.speed>=0 ||
        t.down>=0 || t.up>=0 || t.start>=0 || t.end>=0) state.types.insert_or_assign(index,t);
    else state.types.erase(index);
}

int Tags(const Rules& c,int fallback) {
    YRpp::Ini::Read<256>(c.ini,c.section,"Survivors.ReplaceTagTo",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view text) {
            // Token list, at most 254 bytes, once per type at bind time.
            // Commit only a valid whole layer.
            int mask=0;
            if (text.empty()) return false;
            while (!text.empty()) {
                auto comma=text.find(',');
                const auto word=YRpp::Ini::Trim(text.substr(0,comma));
                const auto eq=[&](const char* key) {return word.size()==std::strlen(key) &&
                    !_strnicmp(word.data(),key,word.size());};
                if (eq("vehiclethief")) mask|=YR_SURVIVOR_TAG_THIEF;
                else if (eq("pilot") || eq("crew")) mask|=YR_SURVIVOR_TAG_CREW;
                else if (eq("passengers")) mask|=YR_SURVIVOR_TAG_PASSENGERS;
                else if (eq("all")) mask|=YR_SURVIVOR_DEFAULT|YR_SURVIVOR_TAG_PASSENGERS;
                else if (!eq("none")) return false;
                if (comma==text.npos) break;
                text.remove_prefix(comma+1);
                if (text.empty()) return false;
            }
            fallback=mask;
            return true;
        });
    return fallback;
}

void Cabin(const YR_ActionsV1& api,const Rules& type,const Rules& general,const Rules& combat) {
    if (!api.cabin) return;
    YR_CabinV1 p{sizeof(p)};
    bool any=false;
    const auto bit=[&](const char* key,unsigned flag,bool when) {
        const int value=type.flag(key,general.flag(key,-1));
        if (value<0) return;
        any=true;
        if (value==int(when)) p.flags|=flag;
    };
    bit("OpenTopped.AllowFiringIfDeactivated",YR_CABIN_NO_EMP_FIRE,false);
    bit("OpenTopped.AllowFiringIfAttackedByLocomotor",YR_CABIN_NO_LOCO_FIRE,false);
    bit("OpenTopped.ShareTransportTarget",YR_CABIN_NO_SHARE,false);
    bit("OpenTopped.DecloakToFire",YR_CABIN_NO_DECLOAK,false);
    bit("OpenTopped.FireWhileMoving",YR_CABIN_STOP_CARRIER,false);
    bit("OpenTopped.FireWhileMoving.BasedOnDestination",YR_CABIN_BY_DESTINATION,true);
    bit("OpenTransport.FireWhileMoving",YR_CABIN_STOP_RIDER,false);
    bit("OpenTopped.IgnoreRangefinding",YR_CABIN_IGNORE_RANGE,true);
    if (api.struct_size>=sizeof(YR_ProjectileActionsV1) && type.flag("OpenTopped",0))
        bit("OpenTopped.UseTransportRangeModifiers",YR_CABIN_TRANSPORT_RANGE_MODIFIERS,true);
    const int sync=type.flag("Passengers.SyncOwner",general.flag("Passengers.SyncOwner",-1));
    if (sync>=0) {
        any=true;
        p.flags|=sync ? YR_CABIN_SYNC_OWNER : YR_CABIN_NO_SYNC_OWNER;
        if (sync && !type.flag("Passengers.SyncOwner.RevertOnExit",
                general.flag("Passengers.SyncOwner.RevertOnExit",1))) p.flags|=YR_CABIN_KEEP_OWNER;
    }
    p.carrier_cells=type.number("OpenTopped.RangeBonus",INT_MIN,-65535,65535);
    p.rider_cells=type.number("OpenTransport.RangeBonus",
        combat.number("OpenTransport.RangeBonus",INT_MIN,-65535,65535),-65535,65535);
    p.carrier_factor=type.real("OpenTopped.DamageMultiplier",-1,0,65535);
    p.rider_factor=type.real("OpenTransport.DamageMultiplier",
        combat.real("OpenTransport.DamageMultiplier",-1,0,65535),0,65535);
    if (!any && p.carrier_cells==INT_MIN && p.rider_cells==INT_MIN &&
        p.carrier_factor<0 && p.rider_factor<0) return;
    // A bound cabin replaces both native carrier values even if only
    // a passenger flag was set. Preserve CombatDamage's actual defaults.
    if (p.carrier_cells==INT_MIN) p.carrier_cells=combat.number("OpenToppedRangeBonus",2,-65535,65535);
    if (p.carrier_factor<0) p.carrier_factor=combat.real("OpenToppedDamageMultiplier",1,0,65535);
    if (p.rider_cells==INT_MIN) p.rider_cells=0;
    if (p.rider_factor<0) p.rider_factor=1;
    if (!api.cabin(&p) && (p.flags&YR_CABIN_BY_DESTINATION)) {
        // Hosts predating the destination flag reject the entire row.
        p.flags&=~YR_CABIN_BY_DESTINATION;
        api.cabin(&p);
    }
}

// Mix Techno/Hooks.cpp, forced landing. Host owns the landing test,
// current bridge, damage submission and lifetime of the falling object.
void BindFall(State& state,const Rules& c,const Rules& combat,int kind,int index) {
    const auto key=uint64_t(index)*4+kind;
    constexpr auto missing=std::numeric_limits<double>::infinity();
    auto ratio=[&](const char* name) {
        return c.real(name,combat.real(name,missing,-DBL_MAX,DBL_MAX),-DBL_MAX,DBL_MAX);
    };
    const auto land=ratio("FallingDownDamage");
    const auto water=ratio("FallingDownDamage.Water");
    constexpr auto emp="FallingDownDamage.AllowEMP";
    const int allow=c.flag(emp,combat.flag(emp,-1));
    if (land==missing && water==missing && allow<0) {state.falls.erase(key);return;}
    const double base=land==missing ? 1. : land;
    state.falls.insert_or_assign(key,Fall{base,water==missing ? base : water,allow!=0});
}

int32_t __cdecl FallDamage(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_FALL_DAMAGE || e->type_index<0 || unsigned(e->actor.kind)>YR_TECHNO_AIRCRAFT ||
        e->original<=0 || e->data.fall.maximum<=0) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    const auto it=s.falls.find(uint64_t(e->type_index)*4+e->actor.kind);
    if (!s.fall || it==s.falls.end()) return YR_B_PASS;
    const auto& f=it->second;
    const double r=e->data.fall.water ? f.water : f.land;
    const double damage=e->data.fall.emp && !f.allow ? e->original :
        r<0 ? -r*e->original : r<=1 ? r*e->data.fall.maximum : r;
    out->value=damage>=INT_MAX ? INT_MAX : int(damage);
    return YR_B_SET;
}

// Mix TechnoTypeExt::CanHealPassenger. The public catalog is forward
// only. Build the reverse name index lazily once per scenario and only
// for explicit filters. No type or passenger scans at boarding time.
std::string Fold(std::string_view name) {
    std::string result(name);
    for (auto& ch:result) if (ch>='a' && ch<='z') ch-=32;
    return result;
}
bool IndexTypes(State& s) {
    if (s.indexed) return true;
    if (!s.api->catalog) return false;
    decltype(s.byName) index;
    for (int kind=0;kind<=YR_TECHNO_AIRCRAFT;++kind) {
        const int count=s.api->catalog(kind,-1,nullptr,0);
        if (count<0 || count>INT_MAX/4) return false;
        for (int i=0;i<count;++i) {
            char id[128]{};
            if (s.api->catalog(kind,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
            auto slot=index.try_emplace(Fold(id),4*i+kind);
            if (!slot.second) slot.first->second=-1; // ambiguous name
        }
    }
    s.byName.swap(index);
    s.indexed=true;
    return true;
}
// Mix SpawnManager hooks: initial order and the first unfilled quota
// use the same list. A null element returns to the carrier's own type.
void Spawns(State& s,const Rules& c,const Rules& general,int kind) {
    if (!s.api->spawn_slots) return;
    YR_SpawnSlotsV1 p{sizeof(p)};
    p.initial=c.number("InitialSpawnsNumber",-1,-1,65536);
    p.delay=c.number("Spawner.DelayFrames",-1,-1,INT_MAX);
    const auto inherited=[&](const char* key) {return c.flag(key,general.flag(key,0));};
    if (inherited("Promote.IncludeSpawns")) p.flags|=YR_SPAWN_PROMOTE;
    if (inherited("Spawner.UseTurretFacing")) p.flags|=YR_SPAWN_TURRET_FACING;
    if (inherited("Spawner.AttackImmediately")) p.flags|=YR_SPAWN_ATTACK_NOW;
    if (inherited("Spawner.RecycleOnTurret")) p.flags|=YR_SPAWN_RECOVER_TURRET;
    if (c.flag("Spawner.ReturnOnRepairDone",0)) p.flags|=YR_SPAWN_RECALL_GREEN;
    if (c.flag("MissileSpawnUseOtherFLHs",0)) p.flags|=YR_SPAWN_BURST_OFFSETS;
    if (kind==YR_TECHNO_AIRCRAFT && c.flag("Missile.UseDeathWeaponWhenIntercepted",0))
        p.flags|=YR_SPAWN_INTERCEPT_DEATH;
    if (kind==YR_TECHNO_BUILDING && c.flag("Powered.KillSpawns",0)) p.flags|=YR_SPAWN_POWER_LOSS;
    if (c.flag("Spawner.LimitRange",0)) {
        // Configuration-time pass over declared weapon slots only. Elite slots
        // fall back to their normal weapon, as in Mix GetWeaponType.
        const bool multi=c.flag("MultiWeapon",0) ||
            (c.number("TurretCount",0,0,127)>0 && c.number("WeaponCount",0,0,127)>0);
        const int count=multi ? c.number("WeaponCount",0,0,127) : 2;
        for (int i=0;i<count;++i) {
            char key[40]{},normal[128]{},elite[128]{};
            if (multi) sprintf_s(key,"Weapon%d",i+1);
            else strcpy_s(key,i ? "Secondary" : "Primary");
            c.text(key,normal);
            if (multi) sprintf_s(key,"EliteWeapon%d",i+1);
            else strcpy_s(key,i ? "EliteSecondary" : "ElitePrimary");
            if (c.text(key,elite)!=Result::Applied || !_stricmp(elite,"none") || !_stricmp(elite,"<none>"))
                strcpy_s(elite,normal);
            auto range=[&](const char* name) {
                const Rules weapon{c.ini,name};
                return *name && weapon.flag("Spawner",0) ?
                    int(weapon.real("Range",0.,0.,double(INT_MAX)/256.)*256.) : 0;
            };
            p.normal_range=(std::max)(p.normal_range,range(normal));
            p.elite_range=(std::max)(p.elite_range,range(elite));
        }
        const int64_t extra=int64_t(c.number("Spawner.ExtraLimitRange",0,INT_MIN/256,INT_MAX/256))*256;
        p.normal_range=int(std::clamp(int64_t(p.normal_range)+extra,int64_t(0),int64_t(INT_MAX)));
        p.elite_range=int(std::clamp(int64_t(p.elite_range)+extra,int64_t(0),int64_t(INT_MAX)));
        p.flags|=YR_SPAWN_LIMIT_RANGE;
    }
    std::vector<int32_t> queue;
    // Only a fully resolved layer replaces the queue. Invalid names do not
    // suppress independent death, power, initial count or launch settings.
    YRpp::Ini::Read<4096>(c.ini,c.section,"Spawns.Queue",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view text) {
            // One pass over the nonempty layer during configuration.
            // Resolve names through the shared per-scenario catalog index.
            std::vector<int32_t> staged;
            for (;;) {
                const auto pos=text.find(',');
                auto token=YRpp::Ini::Trim(text.substr(0,pos));
                if (token.empty() || token.size()>=128) return false;
                auto name=Fold(token);
                if (name=="NONE" || name=="<NONE>") staged.push_back(-1);
                else {
                    if (!IndexTypes(s)) return false;
                    const auto it=s.byName.find(name);
                    if (it==s.byName.end() || it->second<0 || it->second%4!=YR_TECHNO_AIRCRAFT) return false;
                    staged.push_back(it->second/4);
                }
                if (pos==text.npos) break;
                text.remove_prefix(pos+1);
            }
            queue.swap(staged);
            return true;
        });
    if (!p.flags && p.initial<0 && p.delay<0 && queue.empty()) return;
    p.count=uint32_t(queue.size());
    p.aircraft=queue.empty() ? nullptr : queue.data();
    s.api->spawn_slots(&p);
}

// The country service, when installed, precedes this optional fallback.
// Called only at the common crew return; never repeat the technician roll.
int32_t __cdecl Crew(void* user,const char* country,int32_t,int32_t) noexcept {
    if (!user || !country || !*country) return -1;
    const auto& s=*static_cast<const State*>(user);
    const auto it=s.crew.find(country);
    return it==s.crew.end() ? -1 : it->second;
}
#include "battle_cue_rules.inc"
void Countries(State& s,const Rules& c) {
    if (s.countries) return;
    s.countries=true;
    unsigned global=UINT_MAX;
    PhobosCargo::Houses(Rules{c.ini,"General"},"DisguiseBlinkingVisibility",global);
    blink.fallback=global==UINT_MAX ? -1 : int(global);
    // Local sight sharing is optional. Keep the global, country and
    // per-type reads in the same places in the shared configuration.
    if (s.events)
        PhobosCargo::Houses(Rules{c.ini,"AudioVisual"},"RevealHouses",s.sight.fallback);
    if (!s.api->catalog) return;
    const int count=s.api->catalog(YR_CATALOG_COUNTRY,-1,nullptr,0);
    if (count<=0 || count>65536) return;
    // Only the ordered public country catalog can enumerate INI IDs.
    // Resolve once per binding epoch, never while handling a casualty.
    decltype(s.crew) names;
    for (int i=0;i<count;++i) {
        char id[128]{},value[128]{};
        if (s.api->catalog(YR_CATALOG_COUNTRY,i,id,sizeof(id))!=1 || !*id || id[127]) continue;
        if (s.events) {
            unsigned audience=UINT_MAX;
            if (PhobosCargo::Houses(Rules{c.ini,id},"RevealHouses",audience) && s.sightShare && audience!=UINT_MAX)
                s.sight.countries.emplace(id,audience);
        }
        BattleMusic(s.battle,Rules{c.ini,id});
        unsigned mask=global;
        PhobosCargo::Houses(Rules{c.ini,id},"DisguiseBlinkingVisibility",mask);
        if (mask!=global) blink.countries.emplace(id,mask);
        if (!s.api->crew || Rules{c.ini,id}.text("Crew",value)!=Result::Applied || !IndexTypes(s)) continue;
        const auto t=s.byName.find(Fold(value));
        if (t!=s.byName.end() && t->second>=0 && t->second%4==YR_TECHNO_INFANTRY)
            names.emplace(id,t->second/4);
    }
    s.crew.swap(names);
    s.sight.ready=true;
}
void Gunner(State& s,const Rules& c,const Rules& general) {
    if (!s.hasDefaults) {
        s.split=general.flag("TypeSelectUseIFVMode",0)!=0;
        s.hasDefaults=true;
    }
    if (c.flag("Gunner",0)!=1) {s.groups.erase(c.section);return;}
    // Read exactly the declared mode keys, once at type bind (0..127).
    // Explicit strings can join modes even with both split switches on.
    std::vector<Group> names(c.number("WeaponCount",0,0,127));
    int mode=0;
    for (auto& name:names) {
        char key[40]{};
        sprintf_s(key,"WeaponGroupAs%d",++mode);
        if (c.text(key,name.id)!=Result::Applied || !_stricmp(name.id,"<none>") ||
            !_stricmp(name.id,"none")) name.id[0]=0;
    }
    s.groups.insert_or_assign(c.section,std::move(names));
}
#include "status_icons.h"
int32_t __cdecl VisibleDisplay(void* user,const YR_BEventV1* e,YR_BReplyV1* reply) noexcept {
    if (local.selectBox && user && e) {
        const auto& s=*static_cast<const State*>(user);
        if (s.icons) s.boxes.draw(*e,s.reader,s.models.bound ? s.models.yellow:0.5,
            s.models.bound ? s.models.red:0.25,s.layeredArt);
    }
    if (e && (e->kind&YR_B_SELECTION_BEFORE)) return YR_B_PASS;
    return StatusIcons(user,e,reply);
}

void __cdecl IncomeLifetime(void* user,const YR_LocalNoticeV1* n) noexcept {
    if (!user) return;
    auto& s=*static_cast<State*>(user);
    // No control calls from the offline notification. Retire on the
    // next HUD pass, including restores that reuse the same generation.
    if (!n || n->struct_size<sizeof(*n) || n->channel==YR_NOTICE_SESSION)
        s.subtitles.invalid=true;
    s.damageLabels.notice(n,s.receipts.generation);
    if (!s.meals.labels.empty()) {
        if (!n || n->struct_size<sizeof(*n) || n->channel==YR_NOTICE_SESSION) s.meals.labels.clear();
        else if (n->channel==YR_NOTICE_OBJECT && n->generation==s.receipts.generation)
            s.meals.labels.erase(n->subject.id);
    }
    s.receipts.notice(n);
    if (s.receipts.generation && n && n->channel==YR_NOTICE_SESSION && n->event==YR_NOTICE_READY)
        local.damage=(local.display.defaults&PhobosClient::Damage)!=0;
}
void DamagePreferences(State& s) noexcept {
    if (s.damageRevision!=local.damageRevision) {
        s.damageLabels.windows.clear();
        s.damageRevision=local.damageRevision;
    }
}
int32_t __cdecl ObserveDamage(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept {
    if (!local.damage || !user || !e || !PhobosDisplay::DamageLabels::amount(*e)) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (!s.marker || !s.receipts.generation || !s.strikeReady || !s.ops || !s.ops->asset ||
        s.damageLabels.visible.empty()) return YR_B_PASS;
    const bool shield=e->stage==YR_B_SETTLED && e->kind==YR_B_SETTLED_SHIELD;
    if (!shield && (e->stage!=YR_B_DAMAGED || !s.damageReceipt)) return YR_B_PASS;
    const int id=shield ? e->type_index : e->data.combat.warhead;
    const auto& v=shield ? e->actor : e->target;
    if (id<0 || v.generation!=s.receipts.generation || !v.registration) return YR_B_PASS;
    DamagePreferences(s);
    s.damageLabels.receive(*e,s.reader,s.receipts.generation,
        s.ops->asset(v.generation,YR_TYPE_WARHEAD,nullptr,id));
    return YR_B_PASS;
}
int32_t __cdecl IncomeSettled(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept {
    auto* s=static_cast<State*>(user);
    if (s && e && e->struct_size>=sizeof(*e) && s->incomeReceipt) {
        if (e->kind==YR_B_SETTLED_SHIELD) return ObserveDamage(user,e,nullptr);
        s->receipts.settled(*e,s->reader);
    }
    return YR_B_PASS;
}
void DrawEater(State& s,const YR_BEventV1& e) noexcept {
    auto& labels=s.meals.labels;
    if (labels.empty() || !e.actor.registration || !s.receipts.generation ||
        e.actor.generation!=s.receipts.generation || e.owner.generation!=s.receipts.generation) return;
    const auto it=labels.find(e.actor.id);
    if (it==labels.end()) return;
    const auto label=it->second;
    const auto& m=e.data.marker;
    const auto age=int64_t(e.tick)-label.tick;
    if (label.registration!=e.actor.registration || label.owner!=e.owner.id || age<0 ||
        age>PhobosIncome::Receipts::Life || m.strength<=0) {labels.erase(it);return;}
    if (!m.render || !m.render->blend || (m.flags&YR_B_MARKER_OBSERVER)) return;
    const auto plan=s.meals.plans.find(uint64_t(label.type)*4+e.actor.kind);
    if (plan==s.meals.plans.end()) return;
    const auto& p=plan->second;
    // The marker does not disambiguate neutral and enemy. Fail closed.
    const int relation=(m.flags&YR_B_MARKER_OWN)?1:(m.flags&YR_B_MARKER_ALLY)?2:12;
    if ((p.audience&relation)!=relation) return;
    YR_TechnoSnapshotV1 live{};
    if (!s.reader || !s.reader->read || s.reader->read(&e.actor,label.type,&live)!=YR_TECHNO_OK ||
        live.type_index!=label.type || live.owner_id!=label.owner || live.strength<=0 ||
        (live.flags&YR_TECHNO_IN_LIMBO)) {labels.erase(it);return;}
    PhobosDisplay::Digits digits;
    if (digits.money(label.cash))
        digits.paint(*m.render,int64_t(e.position.x)+p.x,int64_t(e.position.y)+p.y-age,1,
            label.cash>0 ? 0xff00ff00u : 0xffff0000u,false);
}
int32_t __cdecl Marker(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (user && e && e->struct_size>=sizeof(*e) && e->stage==YR_B_MARKER && e->kind==YR_B_MARKER_AFTER) {
        auto& s=*static_cast<State*>(user);
        if (!s.marker) return YR_B_PASS;
        if (local.inspector) s.inspector.draw(*e,s.reader);
        s.cargo.Draw(*e,s.reader);
        if (e->actor.kind!=YR_TECHNO_BUILDING) DrawEater(s,*e);
        if (e->actor.kind==YR_TECHNO_BUILDING) {
            if (s.incomeReceipt) s.receipts.draw(*e,s.reader);
        }
        if (local.digital) s.digits.draw(*e,s.reader,s.models.bound ? s.models.yellow:0.5,
            s.models.bound ? s.models.red:0.25);
        if (local.damage && !s.damageLabels.windows.empty()) {
            DamagePreferences(s);
            s.damageLabels.draw(*e,s.reader,s.receipts.generation);
        }
        return YR_B_PASS;
    }
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_MARKER || e->kind!=YR_B_MARKER_BEFORE ||
        !(e->data.marker.flags&YR_B_MARKER_NATIVE) || !e->actor.registration ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    if (s.hiddenBars.empty() || !s.reader) return YR_B_PASS;
    // Paint supplies a validated identity but no type index. Re-resolve
    // only in scenarios with overrides; do not cache a changing actor type.
    YR_TechnoSnapshotV1 target{};
    if (s.reader->read(&e->actor,YR_TECHNO_ANY_TYPE,&target)!=YR_TECHNO_OK ||
        target.type_index<0 || target.strength<=0) return YR_B_PASS;
    const auto it=s.hiddenBars.find(uint64_t(target.type_index)*4+e->actor.kind);
    if (it==s.hiddenBars.end()) return YR_B_PASS;
    out->value=e->current | it->second;
    return YR_B_SET;
} catch (...) {return YR_B_PASS;}

int32_t RadarStealth(const State&,const YR_BEventV1&,YR_BReplyV1&) noexcept;
#include "client_options.inc"
int32_t __cdecl CameoArt(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    const auto* state=static_cast<const State*>(user);
    return state && state->cameoArt ? state->client.cards.answer(e,out,
        PhobosDisplay::AllowBuildingLayer,state->cardCounts) : YR_B_PASS;
}
int32_t __cdecl LocalOption(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_UI_OPTION) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (!s.ui) return YR_B_PASS;
    if (e->kind==YR_B_UI_REPAIR_ON) return s.repair.query(*e,*out);
    if (e->kind==YR_B_UI_TEXT || e->kind==YR_B_UI_WHEEL || e->kind==YR_B_UI_HOVER) {
        if (local.subtitles.center && s.subtitles.route(*e,local.subtitles,s.receipts.generation)) {
            out->value=1;
            return YR_B_SET;
        }
        return YR_B_PASS;
    }
    if (e->kind==YR_B_UI_LOADING_NOTE) {
        PhobosDisplay::LoadingNote(*e,uint64_t(std::chrono::steady_clock::now().time_since_epoch().count()));
        return YR_B_PASS;
    }
    if (e->kind==YR_B_UI_SCHEME) return s.client.playerColors.answer(*e,*out,s.client.schemes);
    if (e->kind==YR_B_UI_TIMER_BLINK && s.client.blink>=0 && e->instance==s.client.schemes &&
        e->original>=0 && e->original<e->instance) {
        out->value=s.client.blink;
        return YR_B_SET;
    }
    if (e->kind==YR_B_UI_CHAT && s.input.chat) {out->value=1;return YR_B_SET;}
    if (e->kind==YR_B_UI_STEALTH) return RadarStealth(s,*e,*out);
    if (local.clock.apply(*e,*out)) return YR_B_SET;
    if (e->kind==YR_B_UI_PLAN_PATHS && local.debugPaths) {
        out->value=1;
        return YR_B_SET;
    }
    if (e->kind!=YR_B_UI_TYPE_MATCH) return YR_B_PASS;
    const auto& m=e->data.type_match;
    if (!m.primary || !m.candidate || unsigned(m.primary_mode)>=127 ||
        unsigned(m.candidate_mode)>=127) return YR_B_PASS;
    auto a=s.groups.find(m.primary),b=s.groups.find(m.candidate);
    if (a==s.groups.end() || b==s.groups.end()) return YR_B_PASS;
    const auto group=[&](const auto& it,int index,Group& fallback)->const char* {
        if (size_t(index)<it->second.size() && *it->second[index].id) return it->second[index].id;
        sprintf_s(fallback.id,"%d",s.split && local.playerSplit ? index+1 : 0);
        return fallback.id;
    };
    Group left{},right{};
    if (!_stricmp(group(a,m.primary_mode,left),group(b,m.candidate_mode,right))) return YR_B_PASS;
    out->value=0;
    return YR_B_SET;
}

int AutoTargetType(State&,const Rules&,const char*,int,int);
void Infantry(State& s,const Rules& c,int index) {
    const auto target=[&](const char* key) {
        return AutoTargetType(s,c,key,YR_TECHNO_INFANTRY,index);
    };
    const State::Change change{target("Convert.Deploy"),target("Convert.Undeploy")};
    if (change.deploy<0 && change.undeploy<0) s.infantry.erase(index);
    else s.infantry.insert_or_assign(index,change);
}
void Ambulance(State& s,const Rules& c) {
    if (!s.api->boarding_heal || c.flag("Ambulance",0)!=1) return;
    // Process each finite, ordered INI layer only at bind. Reject invalid
    // lists as a whole, never broaden a broken whitelist to all riders.
    auto list=[&](const char* name,auto& names) {
        return YRpp::Ini::Read<4096>(c.ini,c.section,name,YR_INI_RULES,YR_INI_MAP,
            [&](std::string_view v) {
                std::vector<std::string> layer;
                for (;;) {
                    const auto pos=v.find(',');
                    const auto part=YRpp::Ini::Trim(v.substr(0,pos));
                    if (part.empty() || part.size()>=128) return false;
                    layer.push_back(Fold(part));
                    if (pos==v.npos) break;
                    v.remove_prefix(pos+1);
                }
                names.swap(layer);
                return true;
            })!=Result::Invalid;
    };
    std::vector<std::string> targets,include,exclude;
    if (!list("Ambulance.AffectsTarget",targets) || !list("Ambulance.AffectTypes",include) ||
        !list("Ambulance.IgnoreTypes",exclude)) return;
    unsigned mask=targets.empty() ? 7u : 0u;
    for (const auto& tag:targets) {
        if (tag=="INFANTRY") mask|=1;
        else if (tag=="UNITS") mask|=2;
        else if (tag=="AIRCRAFT") mask|=4;
        else if (tag=="ALL") mask|=7;
        else if (tag!="NONE" && tag!="LAND" && tag!="WATER" && tag!="EMPTY" && tag!="BUILDINGS") return;
    }
    if ((!include.empty() || !exclude.empty()) && !IndexTypes(s)) return;
    const auto valid=[&](const auto& names) {
        for (const auto& id:names) {
            auto it=s.byName.find(id);
            if (it==s.byName.end() || it->second<0) return false;
        }
        return true;
    };
    if (!valid(include) || !valid(exclude)) return;
    auto set=[&](int key,bool enable) {
        if (mask&(1u<<(key%4))) s.api->boarding_heal(key%4,key/4,enable);
    };
    if (include.empty()) {
        for (int k=0;k<=YR_TECHNO_AIRCRAFT;++k)
            if (mask&(1u<<k)) s.api->boarding_heal(k,-1,1);
    }
    for (const auto& id:include) set(s.byName.find(id)->second,true);
    for (const auto& id:exclude) set(s.byName.find(id)->second,false);
}

#include "weapon_signals.inc"
void BindVoice(State& state,const Rules& c,int kind,int index) {
    VoiceNames names{};
    if (kind==YR_TECHNO_AIRCRAFT) c.text("VoicePickup",names.pickup);
    c.text("VoiceEnterGrinder",names.grinder);
    if (kind==YR_TECHNO_INFANTRY) c.text("SlavesFreeSound",names.freed);
    const auto key=uint64_t(index)*4+kind;
    if (*names.pickup || *names.grinder || *names.freed) state.sounds.insert_or_assign(key,names);
    else state.sounds.erase(key);
}
int32_t __cdecl Voice(void* user,const YR_BEventV1* event,YR_BReplyV1* reply) noexcept {
    if (!user || !event || event->struct_size<sizeof(*event) || !reply || reply->struct_size<sizeof(*reply) ||
        event->stage!=YR_B_VOICE || event->type_index<0) return YR_B_PASS;
    const auto& state=*static_cast<const State*>(user);
    if (!state.ops || !state.voice) return YR_B_PASS;
    if (event->kind==YR_B_ANIM_VOICE) {
        if (!state.animsReady) return YR_B_PASS;
        auto found=state.reports.find(event->type_index);
        if (found==state.reports.end()) return YR_B_PASS;
        reply->value=found->second;return YR_B_STOP;
    }
    if (!event->owner.generation || unsigned(event->actor.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    if (event->kind==YR_B_ATTACK_VOICE) return Signals::Attack(state,*event,*reply);
    if (event->actor.kind==YR_TECHNO_BUILDING) return YR_B_PASS;
    // Mix Techno/Hooks.cpp:2017. A regular move and a move to an empty
    // cell both retain the native response.
    const bool grinder=event->kind==YR_B_GRINDER_VOICE;
    const bool freed=event->kind==YR_B_FREE_VOICE && event->actor.kind==YR_TECHNO_INFANTRY;
    if (freed && (!event->actor.registration || event->actor.id<=0 ||
        event->actor.generation!=event->owner.generation)) return YR_B_PASS;
    if (!freed && !grinder && (event->kind!=YR_B_MOVE_VOICE || event->actor.kind!=YR_TECHNO_AIRCRAFT ||
        event->data.combat.weapon!=1 || event->data.combat.armor!=1 ||
        !event->data.combat.self_owned || !event->actor.registration || event->actor.id<=0 ||
        event->instance!=event->actor.id || event->actor.generation!=event->owner.generation ||
        !event->target.registration || event->target.id<=0 ||
        event->target.generation!=event->actor.generation ||
        unsigned(event->target.kind)>YR_TECHNO_AIRCRAFT)) return YR_B_PASS;
    const auto found=state.sounds.find(uint64_t(event->type_index)*4+event->actor.kind);
    if (found==state.sounds.end()) return YR_B_PASS;
    const auto name=freed ? found->second.freed : grinder ? found->second.grinder : found->second.pickup;
    if (!*name) return YR_B_PASS;
    int id=-1;
    if (_stricmp(name,"<none>") && _stricmp(name,"none")) {
        if (!state.ops->asset) return YR_B_PASS;
        id=state.ops->asset(event->owner.generation,YR_B_VOC_TYPE,name,-1);
        if (id<0) return YR_B_PASS;
    }
    reply->value=id;
    return YR_B_STOP;
}

// Projectile/weapon/warhead callbacks supply Fetch_ID, not a catalog
// ordinal. Never use a runtime ID as an index, even if it fits.
int CombatOrdinal(const State& s,const YR_BEventV1& e,int kind,int id) noexcept {
    const auto generation=e.owner.generation ? e.owner.generation : e.actor.generation;
    return generation && id>=0 && s.ops && s.ops->asset ? s.ops->asset(generation,kind,nullptr,id) : -1;
}
int32_t __cdecl DirectFlight(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->kind!=YR_B_PROJECTILE || !e->owner.generation || e->instance<=0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    if (e->stage==YR_B_FLIGHT && s.refs && !s.flights.shots.empty()) {
        const int pending=s.flights.pending(e->instance,*s.refs);
        if (pending) {
            out->value=pending==1 && e->data.flight.warhead>=0 ? YR_B_EXPLODE : YR_B_REMOVE;
            return YR_B_STOP;
        }
    }
    if (e->stage==YR_B_FLIGHT && s.chutesReady && s.refs && !s.projectiles.lifetimes.empty() && !s.flights.shots.empty()) {
        const auto it=s.projectiles.lifetimes.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        if (it!=s.projectiles.lifetimes.end() && s.flights.expired(*e,it->second,*s.refs)) {
            out->value=e->data.flight.warhead<0 || s.projectiles.silent.contains(it->first) ?
                YR_B_REMOVE : YR_B_EXPLODE;
            return YR_B_STOP;
        }
    }
    if (!s.chutesReady || (s.straight.empty() && s.missiles.empty() && s.virtualShots.empty() && s.arcs.empty())) return YR_B_PASS;
    if (e->current==YR_B_ROLLS_READY) {
        if (s.flights.launch.waiting && s.refs) {
            const auto missile=s.missiles.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
            if (missile!=s.missiles.end()) return missile->second.rolled(*e,*out,s.flights,*s.refs,*s.ops,s.bounce) ? YR_B_STOP:YR_B_PASS;
            s.flights.launch={};return YR_B_PASS;
        }
        auto& p=s.launchRoll;
        if (!p.ticket.count) return StraightPath::resume(*e,*out,p) ? YR_B_STOP : YR_B_PASS;
        if (p.ticket.accepted) return YR_B_PASS;
        const auto plan=s.straight.find(CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index));
        if (plan!=s.straight.end() && plan->second.rolled(*e,*out,p)) {
            if (plan->second.dropLead && (e->original&YR_SHOT_DEFERRED_INITIAL)) {
                const auto middle=p.ticket.middle;
                p={};
                YR_ObjectRefV1 ref{};
                if (!s.refs || !StraightLead::find(*e,*s.refs,ref) || !s.flights.bindDrop(ref,middle)) return YR_B_PASS;
            }
            return YR_B_STOP;
        }
        p={};return YR_B_PASS;
    }
    s.launchRoll={};
    if (e->stage==YR_B_INITIAL) s.flights.launch={};
    const int ordinal=CombatOrdinal(s,*e,YR_TYPE_BULLET,e->type_index);
    if (!s.arcs.empty()) {
        auto a=s.arcs.find(ordinal);
        if (a!=s.arcs.end()) return a->second.decide(*e,*out,*s.ops,s.flights,s.refs,s.bounce) ? YR_B_STOP : YR_B_PASS;
    }
    if (!s.virtualShots.empty() && s.refs) {
        auto v=s.virtualShots.find(ordinal);
        if (v!=s.virtualShots.end()) {
            if (e->stage==YR_B_INITIAL) return v->second.begin(*e,*out,*s.ops,s.flights,*s.refs,
                CombatOrdinal(s,*e,YR_TYPE_WEAPON,e->data.flight.weapon),s.reader) ? YR_B_STOP : YR_B_PASS;
            return v->second.update(*e,*out,*s.ops,s.flights,*s.refs,s.bounce,s.reader) ? YR_B_STOP : YR_B_PASS;
        }
    }
    if (!s.missiles.empty()) {
        auto m=s.missiles.find(ordinal);
        if (m!=s.missiles.end() && s.refs) {
            if (e->stage==YR_B_INITIAL) return m->second.birth(*e,*out,s.flights,*s.refs,*s.ops,s.bounce) ? YR_B_STOP : YR_B_PASS;
            if (e->stage==YR_B_PATH) return m->second.step(*e,*out,s.flights,*s.refs,*s.ops) ? YR_B_STOP : YR_B_PASS;
            return YR_B_PASS;
        }
    }
    const auto plan=s.straight.find(ordinal);
    if (plan==s.straight.end()) return YR_B_PASS;
    const bool tracked=plan->second.geometry() || plan->second.confine || plan->second.lead;
    if (tracked && e->stage==YR_B_INITIAL && s.flights.shots.size()>=MissileBook::capacity) return YR_B_PASS;
    if (tracked && e->stage==YR_B_PATH && s.refs) {
        const auto it=s.flights.shots.find(e->instance);
        if (it!=s.flights.shots.end() && it->second.data.firer==MissileBook::straightLead)
            return StraightLead::step(plan->second,*e,*out,*s.ops,*s.refs,it->second,s.launchRoll) ? YR_B_STOP : YR_B_PASS;
        if (plan->second.geometry() || plan->second.confine) return YR_B_PASS;
    }
    const YR_BPointV1* middle=nullptr;
    if (plan->second.scatter.needed() || plan->second.turnLead) {
        if (!s.refs || !s.shotBirth || !s.shotRetire) return YR_B_PASS;
        if (e->stage==YR_B_INITIAL) {
            if (s.flights.shots.size()>=MissileBook::capacity &&
                (!(e->original&YR_SHOT_DEFERRED_INITIAL) || !s.flights.shots.contains(e->instance))) return YR_B_PASS;
        } else if (e->stage==YR_B_PATH) {
            const auto it=s.flights.shots.find(e->instance);
            YR_ObjectRefV1 ref{};
            if (it==s.flights.shots.end() && !plan->second.scatter.needed())
                return plan->second.decide(*e,*out,*s.ops,s.launchRoll) ? YR_B_STOP:YR_B_PASS;
            if (it==s.flights.shots.end() || it->second.data.firer!=-1 ||
                s.refs->find(YR_REF_BULLET,e->instance,&ref)!=1 || ref.id!=e->instance ||
                ref.kind!=YR_REF_BULLET || ref.generation!=e->owner.generation ||
                ref.generation!=it->second.ref.generation || ref.registration!=it->second.ref.registration) return YR_B_PASS;
            if (plan->second.turnLead && it->second.data.phase)
                return StraightLead::turnStep(plan->second,*e,*out,*s.ops,it->second,s.launchRoll) ? YR_B_STOP:YR_B_PASS;
            middle=&it->second.data.aim;
        } else return YR_B_PASS;
    }
    if (!plan->second.decide(*e,*out,*s.ops,s.launchRoll,middle)) return YR_B_PASS;
    return YR_B_STOP;
} catch (...) {return YR_B_PASS;}
#include "ore_eater.inc"
int32_t __cdecl TrailEvent(void* user,const YR_BEventV1* e,YR_BReplyV1*) noexcept try {
    if (!user || !e || e->struct_size<sizeof(*e)) return YR_B_PASS;
    auto& state=*static_cast<State*>(user);
    if (e->stage==YR_B_PATH_RESULT && e->kind==YR_B_PROJECTILE && !state.flights.shots.empty()) {
        const auto it=state.flights.shots.find(e->instance);
        const bool bounced=it!=state.flights.shots.end() && it->second.bounced;
        const auto ref=it!=state.flights.shots.end() ? it->second.ref : YR_ObjectRefV1{};
        if (state.flights.accept(*e) && bounced && state.bounce) {
            // Commit the counter before damage callbacks can retire this shot.
            const auto arc=state.arcs.find(CombatOrdinal(state,*e,YR_TYPE_BULLET,e->type_index));
            if (arc!=state.arcs.end()) {
                state.bounce->impact(&ref,e->position,arc->second.attenuation,arc->second.bounceBlast);
                YR_ObjectRefV1 current{};
                if (!state.refs || state.refs->find(YR_REF_BULLET,ref.id,&current)!=1 ||
                    current.generation!=ref.generation || current.registration!=ref.registration) return YR_B_PASS;
            }
        }
    }
    auto& trails=state.trails;
    if (e->stage==YR_B_RENDER) {
        if (local.subtitles.center || state.subtitles.generation)
            state.subtitles.frame(*e,local.subtitles,state.receipts.generation);
        if (!trails.segments.empty()) trails.render(*e,local.hideTrails);
    } else if (e->stage==YR_B_MOTION) {
        if (state.motionArt.needsSight) state.motionArt.observeSight(*e);
        if (trails.types.empty()) return YR_B_PASS;
        if (e->data.motion.removed || !e->actor.registration || e->actor.generation!=e->owner.generation ||
            e->actor.id!=e->instance || e->type_index<0 || unsigned(e->actor.kind)>YR_TECHNO_BUILDING) {
            trails.retire(uint32_t(e->instance));
        } else {
            trails.observe(*e,uint64_t(e->type_index)*4+e->actor.kind,local.hideTrails);
            if (PhobosAttach::Trails()) trails.observeAttached(*e,local.hideTrails);
            else trails.detach(uint32_t(e->instance));
        }
    } else if (e->stage==YR_B_PATH_RESULT && !state.trailPlan && trails.hasShots && e->kind==YR_B_PROJECTILE) {
        const int ordinal=CombatOrdinal(state,*e,YR_TYPE_BULLET,e->type_index);
        trails.observe(*e,PhobosTrails::Runtime::bullet|uint32_t(ordinal),local.hideTrails);
    }
    return YR_B_PASS;
} catch (...) {return YR_B_PASS;}
int32_t __cdecl GroundEvent(void*,const YR_BEventV1*,YR_BReplyV1*) noexcept;
int32_t __cdecl VisualEvent(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out)) return YR_B_PASS;
    const auto& s=*static_cast<State*>(user);
    if (e->stage==YR_B_SPRITE && (e->kind==0 || e->kind==YR_B_GROUND))
        return GroundEvent(user,e,out);
    if (e->stage==YR_B_ANIM_DRAW && s.motionArt.hidden(*e,local.hideTrails)) {
        out->value=2;return YR_B_SET;
    }
    if (!s.animsReady) return YR_B_PASS;
    YR_BReplyV1 result{sizeof(result)};
    const int rc=s.visuals.decide(*e,result,s.reader,s.sightHouse);
    if (rc==YR_B_SET) *out=result;
    return rc;
}
#include "model_rules.inc"
#include "scale_rules.inc"
#include "landing_options.inc"
#include "death_art.inc"
#include "anim_placement.inc"
#include "anim_damage.inc"
#include "hit_rules.inc"
#include "anim_trail.inc"
#include "actor_effects.inc"
#include "sequence_art.inc"
#include "sow_rules.inc"
#include "warp_rules.inc"
#include "automatic_conversion.inc"
#include "insignia.inc"
#include "map_action_policy.inc"
#include "ai_entry.inc"
#include "air_cluster.inc"
#include "recruitment.inc"
#include "super_plans.inc"
#include "super_notice.inc"
#include "super_detonation.inc"
#include "wreckage_rules.inc"
#include "convert_rules.inc"
#include "sight_rules.inc"
#include "radar_rules.inc"
#include "release_rules.inc"
#include "control_rules.inc"
#include "vein_pulse.inc"
int WarheadOrdinal(const State&,const YR_BEventV1&,const char*);
#include "impact_options.inc"
int32_t __cdecl LocalFlash(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    const auto* s=static_cast<const State*>(user);
    if (!s || !s->impacts.flash) return YR_B_PASS;
    if (local.hideEffects.suppress(e,out)) return YR_B_SET;
    return ImpactDecision(user,e,out); // preserve ShakeIsLocal and warhead policy
}
int32_t __cdecl RememberRadar(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    const auto* s=static_cast<const State*>(user);
    return s && s->rememberRadar ? s->recall.answer(e,out) : YR_B_PASS;
}
int32_t __cdecl RadialVisibility(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    const auto* s=static_cast<const State*>(user);
    if (s && s->ringVisibility && e && out && e->struct_size>=sizeof(*e) && e->stage==YR_B_RING && e->kind==4) {
        out->value=local.display.enabled(PhobosClient::Range);return YR_B_SET;
    }
    return s && s->ringVisibility ? s->radial.answer(e,out) : YR_B_PASS;
}
#include "combat_alert.inc"
#include "world_blast.inc"
#include "radiation_rules.inc"
#include "ammo_effects.inc"
#include "post_hit.inc"
#include "carrier_hit.inc"
#include "extra_warheads.inc"
#include "weapon_filter.inc"
#include "critical_hit.inc"
#include "shot_actions.inc"
#include "revenge.inc"
#include "hit_orders.inc"
#include "map_effects.inc"
#include "lighting_options.inc"
#include "badge_art.inc"
#include "ai_retaliation.inc"
#include "parasite_rules.inc"
#include "area_point.inc"
#include "multi_slot.inc"
#include "secondary.inc"
#include "airstrike_rules.inc"
#include "air_rules.inc"
#include "structure_rules.inc"
#include "search_rules.inc"
#include "attack_move_follow.inc"
#include "search_score.inc"
#include "attack_range.inc"
#include "force_weapon.inc"
#include "guard_scan.inc"
#include "projectile_rules.inc"
#include "flight_rules.inc"
#include "intercept_rules.inc"
#include "flh_rules.inc"
#include "crush_rules.inc"
#include "weapon_extras.inc"
#include "return_weapon.inc"
#include "ready_voice.inc"
#include "quick_cash.inc"
#include "drop_rules.inc"
#include "effect_options.inc"
#include "turn_target.inc"
#include "falling_targets.inc"
#include "mount_rules.inc"
#include "weapon_rhythm.inc"
#include "weapon_clock.inc"
#include "target_options.inc"
#include "local_commands.inc"
#include "delayed_fire.inc"
int32_t __cdecl StanceDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out))
        return YR_B_PASS;
    const auto& s=*static_cast<const State*>(user);
    return s.stance.decide(*e,*out,s.reader,s.ops);
}
#include "strafe_rules.inc"
#include "taunt_runtime.inc"

int32_t __cdecl LayerDecision(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        (e->stage!=YR_B_LAYER_CHANGE && e->stage!=YR_B_LAYER_INPUT)) return YR_B_PASS;
    auto& mutableState=*static_cast<State*>(user);
    if (e->stage==YR_B_LAYER_CHANGE) mutableState.models.effectImages.erase(e->actor.id);
    const auto& s=mutableState;
    if (e->stage==YR_B_LAYER_INPUT) return s.edit ? PhobosAttach::Input(*e,*out) : YR_B_PASS;
    return s.layer ? PhobosAttach::Change(*e,*out,s.ops) : YR_B_PASS;
}

PhobosCargo::Runtime& Cargo(void* user) noexcept { return static_cast<State*>(user)->cargo; }

// Shared by the legacy cargo watcher and the permanent-ID callback.
// May run in a nested settlement. Never query, issue orders or follow a
// departing handle here. Each subsystem drops only its own associations.
void __cdecl Retired(void* user,int32_t id) noexcept {
    if (!user || id<=0) return;
    auto& s=*static_cast<State*>(user);
    s.trails.retire(uint32_t(id));
    if (!s.meals.labels.empty()) s.meals.labels.erase(id);
    if (!s.meals.last.empty()) s.meals.last.erase(id);
    s.scales.retire(id);
    s.taunts.retire(id);
    if (!s.jamClock.rows.empty()) s.jamClock.retire(id);
    if (!s.revenge.pending.empty()) s.revenge.pending.erase(id);
    if (!s.history.rows.empty()) s.history.retire(id);
    if (!s.delay.rows.empty() || s.delay.requester.id==id) s.delay.retire(id);
    s.radiation.retire(id);
    s.postHit.book.retire(id);
    Falling::Remove(s.descent,id);
    s.impacts.counters.retire(id);
    s.meals.clocks.retire(id);
    if (!s.motionArt.actors.empty() || !s.motionArt.attached.empty()) s.motionArt.forget(id);
    if (!s.control.links.empty()) s.control.retire(id);
    if (!s.grindBook.live.empty()) s.grindBook.retire(id);
    s.models.effectImages.erase(id);
    s.cargo.Retire(id,true);
    Forget(s.runs,id);
}
void __cdecl CargoTick(void* user,const YR_CargoNoticeV1* notice) noexcept {
    if (!user || !notice || notice->struct_size<sizeof(*notice)) return;
    auto& cargo=Cargo(user);
    if (notice->reason==YR_CARGO_RETIRED) {
        Retired(user,notice->actor.id);
    }
    else if (notice->reason==YR_CARGO_TICK) {
        static_cast<State*>(user)->scales.advance(notice->actor.id,notice->type,notice->frame);
        try {cargo.Tick(notice->actor,notice->type,notice->frame,notice->passengers,
                       notice->emp || notice->disabled);} catch (...) {}
    }
}
void __cdecl CargoAfter(void* user,uint64_t token,int32_t frame) noexcept {
    if (!user) return;
    try {Cargo(user).Commit(token,frame);} catch (...) {}
    static_cast<State*>(user)->trails.expire(frame);
    CollectOre(*static_cast<State*>(user),token,frame);
    TickTaunt(*static_cast<State*>(user),token,frame);
    TickFields(*static_cast<State*>(user),token,frame);
    static_cast<State*>(user)->postHit.book.tick(frame);
}
int32_t __cdecl SuperCycle(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_SUPER_CYCLE || !e->owner.generation || e->owner.id<0 ||
        unsigned(e->owner.slot)>=32) return YR_B_PASS;
    auto& c=static_cast<State*>(user)->cadence;
    if (!c.handle || !c.enabled) return YR_B_PASS;
    out->value=c.due(*e);
    return YR_B_SET;
}
int32_t __cdecl Save(void* user,uint8_t* data,uint32_t n) noexcept {
    return user && data && n==blockBytes && Cargo(user).Save(data,cargoBytes) &&
        SaveRuns(*static_cast<State*>(user),data+cargoBytes) &&
        static_cast<State*>(user)->scales.save(data+scaleOffset,*Cargo(user).modules) &&
        static_cast<State*>(user)->taunts.save(data+tauntOffset,*Cargo(user).modules) &&
        static_cast<State*>(user)->returnState.save(data+returnOffset,static_cast<State*>(user)->refs) &&
        static_cast<State*>(user)->flights.save(data+missileOffset,static_cast<State*>(user)->refs) &&
        static_cast<State*>(user)->control.save(data+controlOffset,*Cargo(user).modules,static_cast<State*>(user)->refs) &&
        static_cast<State*>(user)->cadence.save(data+cadenceOffset) &&
        static_cast<State*>(user)->grindBook.save(data+grindOffset,*Cargo(user).modules) &&
        static_cast<State*>(user)->jamClock.save(data+jamOffset,*Cargo(user).modules) &&
        static_cast<State*>(user)->history.save(data+weaponOffset,*Cargo(user).modules) &&
        static_cast<State*>(user)->radiation.save(data+radiationOffset,*Cargo(user).modules) &&
        static_cast<State*>(user)->meals.clocks.save(data+mealOffset,*Cargo(user).modules) &&
        static_cast<State*>(user)->repair.save(data+repairOffset) &&
        static_cast<State*>(user)->motionArt.save(data+motionOffset,*Cargo(user).modules) &&
        static_cast<State*>(user)->delay.save(data+delayOffset,*Cargo(user).modules) &&
        static_cast<State*>(user)->postHit.save(data+postHitOffset,*Cargo(user).modules) &&
        Falling::Save(*static_cast<State*>(user),data+descentOffset) &&
        static_cast<State*>(user)->impacts.counters.save(data+intervalOffset,*Cargo(user).modules) &&
        static_cast<State*>(user)->motionArt.free.save(data+freeTrailOffset);
}
bool HistoryRead(State* s,const uint8_t* data,bool restore=false,YR_RebindActorV1 bind=nullptr) noexcept {
    return s && WeaponHistory::read(data,s->history.enabled && s->burstControl,s->history.enabled && s->timer,
        restore ? &s->history:nullptr,bind);
}
int32_t __cdecl Validate(void* user,const uint8_t* data,uint32_t n) noexcept {
    return data && n==blockBytes && PhobosCargo::Runtime::Validate(data,cargoBytes) &&
        ReadRuns(data+cargoBytes) && PhobosScale::Runtime::read(data+scaleOffset) &&
        PhobosTaunt::Runtime::read(data+tauntOffset,user && static_cast<State*>(user)->taunts.api) &&
        ReturnState::read(data+returnOffset) && MissileBook::read(data+missileOffset) &&
        ControlBook::read(data+controlOffset,user && static_cast<State*>(user)->controlChange) &&
        SuperCadence::read(data+cadenceOffset) &&
        GrindBook::read(data+grindOffset,user && static_cast<State*>(user)->grindResult) &&
        PhobosRadar::Clock::read(data+jamOffset,user && static_cast<State*>(user)->jamRetire) &&
        HistoryRead(static_cast<State*>(user),data+weaponOffset) &&
        static_cast<State*>(user)->radiation.read(data+radiationOffset) &&
        PhobosOre::Cooldowns::read(data+mealOffset,static_cast<State*>(user)->quote) &&
        Repair::read(data+repairOffset,RepairBound(*static_cast<State*>(user))) &&
        PhobosTrails::Animated::read(data+motionOffset,static_cast<State*>(user)->delivery && static_cast<State*>(user)->mealMotion) &&
        static_cast<State*>(user)->delay.read(data+delayOffset) &&
        static_cast<State*>(user)->postHit.read(data+postHitOffset) &&
        Falling::Read(data+descentOffset,static_cast<State*>(user)->descent.edge &&
            static_cast<State*>(user)->descent.query) &&
        ImpactInterval::read(data+intervalOffset,static_cast<State*>(user)->impacts,
            static_cast<State*>(user)->jamRetire && static_cast<State*>(user)->impacts.impact) &&
        PhobosTrails::Animated::FreeBook::read(data+freeTrailOffset,static_cast<State*>(user)->trailPlan!=0);
}
int32_t __cdecl Restore(void* user,const uint8_t* data,uint32_t n,YR_RebindActorV1 rebind) noexcept {
    if (!user) return 0;
    static_cast<State*>(user)->models.effectImages.clear();
    auto& r=static_cast<State*>(user)->runs;
    auto& scales=static_cast<State*>(user)->scales;
    auto& taunts=static_cast<State*>(user)->taunts;
    static_cast<State*>(user)->meals.clear();static_cast<State*>(user)->alerts.last={};
    static_cast<State*>(user)->battle.local={};
    static_cast<State*>(user)->hitOrders.pending.clear();
    auto& shots=static_cast<State*>(user)->returnState;
    static_cast<State*>(user)->revenge.pending.clear();
    auto& cadence=static_cast<State*>(user)->cadence;
    cadence.clear();
    auto& control=static_cast<State*>(user)->control;
    control.clear();
    static_cast<State*>(user)->grindBook.clear();
    static_cast<State*>(user)->jamClock.clear();
    static_cast<State*>(user)->history.clear();
    static_cast<State*>(user)->radiation.clear();
    static_cast<State*>(user)->repair.clear();
    static_cast<State*>(user)->motionArt.clear();
    static_cast<State*>(user)->delay.clear();
    auto& drops=static_cast<State*>(user)->descent;
    auto& art=static_cast<State*>(user)->impacts;
    static_cast<State*>(user)->postHit.book.clear();
    static_cast<State*>(user)->descent.clear();
    static_cast<State*>(user)->impacts.counters.clear();
    auto& flights=static_cast<State*>(user)->flights;
    flights.clear();
    static_cast<State*>(user)->input.chosen.clear();static_cast<State*>(user)->trails.clear();
    static_cast<State*>(user)->launchRoll={};
    shots.clear();taunts.clear();scales.clear();r.clear();
    if (data && n==blockBytes && Cargo(user).Restore(data,cargoBytes,rebind) &&
        ReadRuns(data+cargoBytes,&r,rebind) &&
        PhobosScale::Runtime::read(data+scaleOffset,&scales,rebind) &&
        PhobosTaunt::Runtime::read(data+tauntOffset,taunts.api!=nullptr,&taunts,rebind) &&
        ReturnState::read(data+returnOffset,&shots,static_cast<State*>(user)->refs) &&
        MissileBook::read(data+missileOffset,&flights,static_cast<State*>(user)->refs) &&
        ControlBook::read(data+controlOffset,static_cast<State*>(user)->controlChange!=0,
            &control,rebind,static_cast<State*>(user)->refs) &&
        SuperCadence::read(data+cadenceOffset,&cadence) &&
        GrindBook::read(data+grindOffset,static_cast<State*>(user)->grindResult!=0,
            &static_cast<State*>(user)->grindBook,rebind) &&
        PhobosRadar::Clock::read(data+jamOffset,static_cast<State*>(user)->jamRetire,&static_cast<State*>(user)->jamClock,rebind) &&
        HistoryRead(static_cast<State*>(user),data+weaponOffset,true,rebind) &&
        static_cast<State*>(user)->radiation.restore(data+radiationOffset,rebind) &&
        PhobosOre::Cooldowns::read(data+mealOffset,static_cast<State*>(user)->quote,
            &static_cast<State*>(user)->meals.clocks,rebind) &&
        Repair::read(data+repairOffset,RepairBound(*static_cast<State*>(user)),&static_cast<State*>(user)->repair) &&
        PhobosTrails::Animated::read(data+motionOffset,static_cast<State*>(user)->delivery && static_cast<State*>(user)->mealMotion,
            &static_cast<State*>(user)->motionArt,rebind) &&
        static_cast<State*>(user)->delay.read(data+delayOffset,true,rebind) &&
        static_cast<State*>(user)->postHit.restore(data+postHitOffset,rebind) &&
        Falling::Read(data+descentOffset,drops.edge && drops.query,&drops,rebind) &&
        ImpactInterval::read(data+intervalOffset,art,static_cast<State*>(user)->jamRetire && art.impact,
            &art.counters,rebind) &&
        PhobosTrails::Animated::FreeBook::read(data+freeTrailOffset,static_cast<State*>(user)->trailPlan!=0,
            &static_cast<State*>(user)->motionArt.free)) return 1;
    static_cast<State*>(user)->meals.clear();
    static_cast<State*>(user)->grindBook.clear();
    cadence.clear();
    control.clear();
    static_cast<State*>(user)->jamClock.clear();
    static_cast<State*>(user)->history.clear();
    static_cast<State*>(user)->radiation.clear();
    static_cast<State*>(user)->repair.clear();
    static_cast<State*>(user)->motionArt.clear();
    static_cast<State*>(user)->delay.clear();
    static_cast<State*>(user)->postHit.book.clear();
    static_cast<State*>(user)->descent.clear();
    static_cast<State*>(user)->impacts.counters.clear();
    flights.clear();
    shots.clear();
    taunts.clear();
    scales.clear();
    Cargo(user).Clear();
    r.clear();
    return 0;
}
void __cdecl Clear(void* user) noexcept {
    if (user) {
        Cargo(user).Clear();
        static_cast<State*>(user)->receipts.windows.clear();
        static_cast<State*>(user)->damageLabels.windows.clear();
        static_cast<State*>(user)->subtitles.reset();
        static_cast<State*>(user)->meals.clear();static_cast<State*>(user)->alerts.last={};
        static_cast<State*>(user)->runs.clear();
        static_cast<State*>(user)->battle.local={};
        static_cast<State*>(user)->hitOrders.pending.clear();
        static_cast<State*>(user)->scales.clear();
        static_cast<State*>(user)->taunts.clear();
        static_cast<State*>(user)->returnState.clear();
        static_cast<State*>(user)->flights.clear();
        static_cast<State*>(user)->control.clear();
        static_cast<State*>(user)->missionUI.mission={};
        static_cast<State*>(user)->revenge.pending.clear();
        static_cast<State*>(user)->cadence.clear();
        static_cast<State*>(user)->grindBook.clear();
        static_cast<State*>(user)->jamClock.clear();
        static_cast<State*>(user)->history.clear();
        static_cast<State*>(user)->radiation.clear();
        static_cast<State*>(user)->repair.clear();
        static_cast<State*>(user)->motionArt.clear();
        static_cast<State*>(user)->delay.clear();
        static_cast<State*>(user)->postHit.book.clear();
        static_cast<State*>(user)->descent.clear();
        static_cast<State*>(user)->impacts.counters.clear();
        static_cast<State*>(user)->launchRoll={};
        static_cast<State*>(user)->input.chosen.clear();static_cast<State*>(user)->trails.clear();
    }
}
uint64_t __cdecl Word(void* user) noexcept {
    return user ? Cargo(user).Word() ^ static_cast<State*>(user)->runs.digest ^ static_cast<State*>(user)->scales.word() ^
        static_cast<State*>(user)->taunts.digest ^ static_cast<State*>(user)->taunts.round.source ^
        static_cast<State*>(user)->returnState.digest ^ static_cast<State*>(user)->flights.digest ^ static_cast<State*>(user)->control.digest ^
        static_cast<State*>(user)->cadence.digest ^ static_cast<State*>(user)->grindBook.digest ^ static_cast<State*>(user)->jamClock.digest ^
        static_cast<State*>(user)->history.digest ^ static_cast<State*>(user)->radiation.word() ^
        static_cast<State*>(user)->meals.clocks.digest ^ static_cast<State*>(user)->repair.digest ^
        static_cast<State*>(user)->motionArt.digest ^ static_cast<State*>(user)->motionArt.free.digest ^
        static_cast<State*>(user)->delay.digest ^
        static_cast<State*>(user)->postHit.book.digest ^ static_cast<State*>(user)->descent.digest ^
        static_cast<State*>(user)->impacts.counters.digest : 0;
}
void BindCarrier(State& state,const Rules& type,int kind,int index) noexcept {
    if (!state.carrier) return;
    auto& rules=state.cargo.rules;
    const auto key=uint64_t(index)*4+kind;
    rules.erase(key);
    try {
        PhobosCargo::Policy policy;
        const bool cargo=PhobosCargo::Read(type,policy);
        const bool run=kind==YR_TECHNO_AIRCRAFT && state.runs.custom;
        const bool scale=(kind==YR_TECHNO_UNIT || kind==YR_TECHNO_AIRCRAFT) &&
            (!state.scaleHits.empty() || (state.published && PhobosAttach::Scaling()));
        state.scaleTypes.erase(key);
        if (!cargo && !run && !scale) return;
        if (cargo) rules.emplace(key,policy);
        if (state.carrier->watch_cargo(CargoTick)!=1) {rules.erase(key);return;}
        if (scale) state.scaleTypes.emplace(key);
        if (run) state.runs.watched.emplace(type.section,true);
    } catch (...) {rules.erase(key);}
}

#include "p01_boarding.inc"

void __cdecl Configure(void* user,const YR_SidebarConfigV2* cfg,int kind,int index,const char* id) noexcept {
    const auto displayMeal=localMeal.take(cfg ? id : nullptr);
    if (!user) return;
    auto& state=*static_cast<State*>(user);
    if (!cfg) {
        state.types.clear();state.sounds.clear();state.falls.clear();state.flight.clear();
        state.manual.types.clear();state.manual.seated.clear();state.manual.fix=-1;
        state.childEffects.clear();
        state.impacts.resetRules();
        state.worldBlast.reset();
        state.radiation.beginRules();
        state.postHit.resetRules();
        state.intercepts.reset();
        state.deathSequences.clear();state.crewLosses.clear();
        state.carrierHit.reset();
        state.carrierHit.defense.clear();state.carrierHit.manifest.clear();state.carrierHit.selection.clear();
        state.flh.reset();
        state.revenge.clear();state.hitOrders.reset();state.shots.weapons.clear();state.delay.rules.clear();
        state.crushing={};
        state.extras.reset();
        state.ammoEffects.reset();
        state.mapEffects.reset();
        state.warheads.reset();
        state.suppressAI.clear();
        state.projectiles.reset();
        state.visualScatter={};state.flightPlans.clear();
        state.pods.clear();state.chutes.clear();state.chutesReady=false;state.runs.reset();
        state.straight.clear();state.missiles.clear();state.virtualShots.clear();state.arcs.clear();state.launchRoll={};
        state.trails.clear();state.trails.types.clear();state.trails.hasShots=false;
        state.trails.catalogRead=false;state.trails.catalog.clear();state.motionArt.free.shots=false;state.motionArt.needsSight=false;
        state.motionArt.types.clear();state.motionArt.clearAttached();state.motionArt.resetDisplay(); // restore may precede type configuration
        // A type rebind can follow Restore. Keep the launch factors and
        // owned targets until their retirement or the module Clear.
        state.turnTarget={};
        state.descent.bound=state.descent.enabled=false;
        state.search={};state.targeting={};state.clocks.clear();state.defaultJitter={};state.rhythm={};state.mounts={};
        state.secondary.locked.clear();
        state.weaponFilter.rules.clear();
        state.guardScan.modes.clear();state.guardScan.strong.clear();
        state.guardScan.bound=state.guardScan.enhanced=false;
        state.weaponChoice.types.clear();state.weaponChoice.defenses.clear();state.weaponChoice.naval.clear();
        state.attackRange.ranks.clear();state.attackRange.weapons.clear();state.attackRange.defaults={};
        state.structures={};state.returns.clear();state.returnNames.clear();state.returnPayload={};
        state.abduct.clear();state.hitOverrides.clear();
        state.stance.defaults.clear();state.stance.rules.clear();
        state.shareControl=false;
        state.economyReady=state.repairCost=state.scanDefault=false;
        state.repair.enabled=false; // keep synchronized slots across post-load type binding
        state.noAutoRepair.clear();
        state.noRebuild.clear();state.rebuildBound=false;
        state.hunt=state.setCenter=state.rebuildDefault=true;
        state.firstAlly=false;
        state.succession.clear();
        state.grinders.clear();state.grinderSounds.clear();state.soundsIndexed=false;
        state.multiSlots.clear();
        state.sellCaptured=true;state.keepCaptured.clear();state.skipDefence.clear();
        state.signals.clear();state.createdSounds.clear();state.voiceConfigured=state.globalVoice=false;
        state.normalRefineries.clear();state.rescanMiners.clear();
        state.storageSlot=-1;state.storageRefineries.clear();state.quickMiners.clear();
        state.meals.resetQueue();state.meals.plans.clear();
        state.mining.clear();state.idleRates.clear();
        state.warps.clear();state.warpWeapons.clear();
        state.buildings.clear();state.buildingsReady=false;state.autoChange.clear();
        state.deathArt={};state.wreckage={};
        state.reports.clear();
        state.landings={};
        state.terrainNames.clear();state.terrainReady=false;state.ground.reset();state.input.reset();state.models.reset();state.client={};state.lighting={};state.actors={};state.sequences={};
        state.placement.rows.clear();state.animDamage.types.clear();
        local.display.reset();
        local.noMove.reset();
        state.animNames.clear();state.oreLimits.clear();state.oreRules.clear();state.oreReady=false;state.animsReady=false;state.visuals.reset();state.effects.reset();
        state.producers.clear();state.sowCells.clear();state.sowCounts.clear();state.sowReady=false;state.currentSow={};
        state.walkingFire.clear();state.followFire.clear();state.fireOwners.clear();
        state.hitMode=state.preserve=0;state.scatter=-1;
        state.frenzyMission=state.controlled=-1;
        state.sight={};state.radar={};state.alerts={};
        state.rings.clear();state.gather.clear();state.views.clear();
        state.veinWarhead=-1;state.veinHits.clear();
        state.defaults={};state.parasites.clear();state.warheadIndex.clear();state.curtains.clear();state.transactions.clear();
        state.penetrate.clear();state.undetectable.clear();
        state.psychedelic.clear();state.pursue.clear();state.releases.clear();state.deliveries.clear();
        state.notifications.cues.clear();
        SuperPlans::clear(state.supers);
        state.missionUI.mapBound=false;
        state.missionUI.mapShow=-1;
        state.lines.clear();
        state.teamDelay.bound=false;
        state.recruit.clear();
        state.cadence.bound=state.cadence.enabled=false;
        state.repairBound=state.repairBaseNodes=false;
        state.houseRepairs.clear();
        state.capacities.clear();state.delays.clear();state.mindSizes.clear();
        state.resetControl.clear();state.weightedControl=false;
        state.badges.clear();state.badgeOptions={};
        state.insignia.clear();
        state.boxes={};
        state.digits={};
        state.radial={};
        state.recall={};
        state.receipts.windows.clear();state.receipts.sites={};state.damageLabels={};
        state.subtitles.reset();
        state.hiddenBars.clear();state.permanentBars.clear();state.weapons.clear();
        state.barBound=state.extendedBar=false;
        state.taunts.built=false;state.taunts.policies.clear();
        state.scaleTypes.clear();state.scaleHits.clear();
        state.temporalPower=-1;
        state.teamReady=false;state.teams.clear();state.missions.clear();
        state.strikeReady=false;state.targetMasks.clear();state.strikeTypes.clear();state.lineDefault=-1;
        state.indexed=false;state.byName.clear();state.infantry.clear();
        state.battle.reset();
        blink={};state.countries=false;state.crew.clear();state.groups.clear();
        // The module clear callback owns live clocks. Type rebinds can
        // also follow a successful restore and must not erase those clocks.
        state.cargo.rules.clear();
        state.hasDefaults=state.split=false;
        return;
    }
    if (!state.api || !cfg->read || !id || !*id || index<0 ||
        unsigned(kind)>YR_TECHNO_BUILDING) return;
    const auto& actions=*state.api;
    const Rules c{*cfg,id},general{*cfg,"General"},damage{*cfg,"CombatDamage"};
    if (state.descent.edge && state.descent.query && !state.descent.bound) {
        state.descent.enabled=general.flag("FallingDownTargetingFix",0)!=0;
        state.descent.bound=true;
    }
    if (state.events && !state.missionUI.mapBound) {
        YRpp::Ini::Read<80>(*cfg,"Basic","ShowBriefing",YR_INI_MAP,YR_INI_MAP,
            [&](auto text){return Text::ParseBool(text,state.missionUI.mapShow);});
        state.missionUI.mapBound=true;
    }
    Manual::Bind(state,c,general,kind,index);
    Signals::Bind(state,c,damage,kind,index);
    MultiSlot::Bind(state,c,kind,index);
    Revenge::Bind(state,c,kind,index);
    Rhythm::Bind(state,c,general,kind,index);
    BindRecruitAliases(state,c,kind,index);
    if (state.lines.handle) state.lines.bind(*cfg,id,kind,index);
    if (state.teamDelay.handle && !state.teamDelay.bound) state.teamDelay.bind(*cfg);
    if (state.repairEntry && !state.repairBound) {
        state.repairBaseNodes=Rules{*cfg,"Basic"}.flag("RepairBaseNodes",0)!=0;
        state.houseRepairs.bind(*cfg,state.entries);
        state.repairBound=true;
    }
    auto& cadence=state.cadence;
    if (cadence.handle && !cadence.bound) {
        cadence.enabled=YRpp::Ini::Read<80>(*cfg,"General","AISuperWeaponDelay",YR_INI_RULES,YR_INI_MAP,
            [&](auto text){return YRpp::Ini::Integer(text,cadence.delay);})==Result::Applied;
        cadence.bound=true;
    }
    if (state.events && kind!=YR_TECHNO_BUILDING) try {BindReadyVoice(state,c,uint64_t(index)*4+kind);}
    catch (...) {state.createdSounds.erase(uint64_t(index)*4+kind);}
    if (state.flh.muzzle || (actions.struct_size>=offsetof(YR_ActionsV1,firing_ports)+sizeof(actions.firing_ports) && actions.firing_ports))
        try {BindFlh(state,c,general,kind,index);} catch (...) {state.flh.types.erase(uint64_t(index)*4+kind);}
    if (state.carrierHit.seat) try {BindCarrierDefense(state.carrierHit,c,kind,index);}
    catch (...) {state.carrierHit.defense.erase(uint64_t(index)*4+kind);}
    if (state.intercepts.contact) try {BindInterceptor(state,c,kind,index);}
    catch (...) {state.intercepts.units.erase(uint64_t(index)*4+kind);}
    Crushing::Bind(state,c,general,kind);
    if (state.extras.center || state.extras.marker || state.extras.death || state.extras.ambient)
        try {BindExtras(state.extras,c,general,damage,kind,index);} catch (...) {state.extras.ready=false;}
    if (kind==YR_TECHNO_BUILDING && state.reader && state.events)
        try {BindGrinder(state,c,index);} catch (...) {state.grinders.erase(index);}
    if (state.quote && kind!=YR_TECHNO_BUILDING)
        try {BindEater(state,c,uint64_t(index)*4+kind,displayMeal);} catch (...) {}
    if (kind==YR_TECHNO_BUILDING && state.rebuildNode && state.upgradeNode) {
        if (!state.rebuildBound) {
            state.rebuildDefault=Rules{*cfg,"AI"}.flag("AI.BasePlan.Rebuild",1)!=0;
            state.rebuildBound=true;
        }
        state.noRebuild.erase(index);
        if (!c.flag("AI.BasePlan.Rebuild",state.rebuildDefault))
            try {state.noRebuild.insert(index);} catch (...) {}
    }
    if (state.economy) {
        if (!state.economyReady) {
            state.sellCaptured=general.flag("AISellCapturedBuilding",1)!=0;
            state.firstAlly=PhobosAI::FirstAlly(cfg);
            state.succession.configure(general);
            state.hunt=general.flag("AIAllToHunt",1)!=0;
            state.setCenter=Rules{*cfg,"AI"}.flag("AISetBaseCenter",1)!=0;
            state.shareControl=general.flag("AllyShareControl",0)==1;
            state.repairCost=general.flag("FixRepairStepCost",0)==1;
            state.repair.enabled=RepairBound(state) && general.flag("ExtendedPlayerRepair",0)==1;
            state.scanDefault=general.flag("HarvesterScanAfterUnload",0)==1;
            state.storageSlot=general.number("Storage.TiberiumIndex",-1,0,3);
            PhobosCargo::Houses(general,"RadarJamHouses",state.radar.normal);
            state.radar.delay=general.number("RadarJamDelay",30,INT_MIN,INT_MAX);
            state.economyReady=true;
        }
        if (kind==YR_TECHNO_UNIT || kind==YR_TECHNO_INFANTRY) {
            const auto defenceKey=uint64_t(index)*4+kind;
            state.skipDefence.erase(defenceKey);
            if (c.flag("AIDefendBase.Ignore",0))
                try {state.skipDefence.insert(defenceKey);} catch (...) {}
        }
        try {state.succession.bind(c,kind,index);} catch (...) {}
        if (kind==YR_TECHNO_UNIT) {
            state.rescanMiners.erase(index);
            if (c.flag("HarvesterScanAfterUnload",state.scanDefault)==1)
                try {state.rescanMiners.insert(index);} catch (...) {}
        } else if (kind==YR_TECHNO_BUILDING) {
            state.keepCaptured.erase(index);
            if (!c.flag("AISellCapturedBuilding",state.sellCaptured))
                try {state.keepCaptured.insert(index);} catch (...) {}
            state.storageRefineries.erase(index);
            if (state.storageSlot>=0 && c.flag("Refinery.UseStorage",0)==1)
                try {state.storageRefineries.insert(index);} catch (...) {}
            state.noAutoRepair.erase(index);
            if (state.reader && !c.flag("AI.AutoRepair",1))
                try {state.noAutoRepair.insert(index);} catch (...) {}
            state.normalRefineries.erase(index);
            char image[128]{};
            const auto section=c.text("Image",image)==Result::Applied ? image:id;
            int normal=0;
            if (YRpp::Ini::Read<80>(*cfg,section,"Refinery.UseNormalActiveAnim",YR_INI_ART,YR_INI_ART,
                [&](std::string_view v){return Text::ParseBool(v,normal);})==Result::Applied && normal)
                try {state.normalRefineries.insert(index);} catch (...) {}
        }
    }
    if (state.runs.policy) try {
        const auto key=uint64_t(index)*4+kind;
        if (!c.flag("PsychicDetectable",1)) state.undetectable.insert(key);
        else state.undetectable.erase(key);
    } catch (...) {state.undetectable.erase(uint64_t(index)*4+kind);}

    if ((state.oreRamp || state.oreColor) && !state.oreReady) try {BindOreRules(state,*cfg);} catch (...) {}
    if (!state.client.bound) {
        state.client.cards.bind(*cfg);
        state.recall.bind(*cfg);
        state.radial.bind(*cfg,Conversion::house);
    }
    BindClient(state,*cfg);
    if (state.deathChoice) DeathArt::Bind(state,c,kind,index);
    if (state.delivery) Wreckage::Bind(state,c,kind,index);
    if (!state.animsReady && (state.expiry || state.landing || state.extraShadow || state.animLayer || state.crater))
        try {IndexAnims(state,*cfg);} catch (...) {state.landings={};}
    // Shared ART reads must survive the loss of local subscriptions.
    // Keep legacy hosts on the original routes if they lack shared ART.
    const bool sharedArt=state.ops && (state.entries || state.animDamage.active() ||
        state.placement.bound || state.fireOwner);
    if ((sharedArt || state.badgePosition) && !state.badgeOptions.bound)
        Badge::Globals(state.badgeOptions,Rules{c.ini,"AudioVisual"});
    if (state.ops) Light::Bind(state,c,kind,index);
    if (sharedArt || state.sequenceRate || state.turretFrame || state.turretImage) Sequence::Bind(state,c,kind,index);
    if (state.landing || state.extraShadow || state.wake || state.promotion || state.waterSequence || state.sparkle || state.debrisDelay || state.trailPlan)
        ActorArt::Bind(state,c,kind,index);
    if (!state.effects.bound) state.input.chat=general.flag("AllowChatBoxInSinglePlayer",0);
    if (sharedArt || state.sequenceRate || state.pivot)
        try {Model::bind(state,c,kind,index);} catch (...) {state.models.rows.erase(uint64_t(index)*4+kind);}
    if (kind==YR_TECHNO_UNIT && (state.rotation || state.mountDraw))
        Mounts::Bind(state,c,general,index);
    // Only shared capabilities may change which keys enter the digest.
    if (state.ops) try {
        BindLocalType(state,c,uint64_t(index)*4+kind,sharedArt || state.sequenceRate);
    } catch (...) {state.input.types.erase(uint64_t(index)*4+kind);}
    if (!state.effects.bound) try {ReadEffects(state,general);} catch (...) {state.effects.reset();}
    if ((state.animDamage.active() || state.placement.bound || state.fireOwner || state.oreThreshold || state.visuals.enabled() || state.effects.attached || state.ground.destroy) && !state.animsReady) try {IndexAnims(state,*cfg);} catch (...) {}
    if (!state.ground.bound && (state.input.pointer || state.localArt || state.ground.cycle || state.ground.overlay || state.ground.minimap ||
        state.ground.crumble || state.ground.destroy || state.ground.sound || state.visuals.sprite)) try {
        BindOverlays(state,*cfg);
        TerrainNames(state,*cfg);
    } catch (...) {state.ground.types.clear();}
    if (state.sow && !state.sowReady) try {BindSowing(state,*cfg);} catch (...) {state.producers.clear();}
    if (kind==YR_TECHNO_INFANTRY && state.fallSpeed) try {
        if (c.flag("FiringByPassMovingCheck",0)) state.walkingFire.insert(index);
        else state.walkingFire.erase(index);
    } catch (...) {state.walkingFire.erase(index);}
    if (state.controlRule || state.controlBudget) try {BindControl(state,c,general,kind,index);}
    catch (...) {state.capacities.clear();state.resetControl.clear();state.mindSizes.clear();}
    if (state.fallSpeed && kind!=YR_TECHNO_BUILDING) try {
        const auto key=uint64_t(index)*4+kind;
        uint32_t on=0;
        if (PhobosRules::pursuit(*cfg,id,on) && on) state.pursue.insert(key);
        else state.pursue.erase(key);
    } catch (...) {state.pursue.erase(uint64_t(index)*4+kind);}
    if (state.fallSpeed && kind!=YR_TECHNO_BUILDING) try {
        const auto stop=LoadedStopKey(index,kind);
        constexpr auto option="OpenTopped.IgnoreRangefinding";
        if (c.flag(option,general.flag(option,0))) state.pursue.insert(stop);
        else state.pursue.erase(stop);
    } catch (...) {state.pursue.erase(LoadedStopKey(index,kind));}
    if(state.secondary.handle) try {
        Secondary::Bind(state.secondary,c,uint64_t(index)*4+kind);
    } catch(...) {state.secondary.locked.erase(uint64_t(index)*4+kind);}
    if(state.guardScan.handle || state.runs.policy) try {
        GuardScan::Bind(state.guardScan,c,damage,kind,index);
    } catch(...) {
        state.guardScan.strong.erase(uint64_t(index)*4+kind);
        if(kind==YR_TECHNO_UNIT) state.guardScan.modes.erase(index);
    }
    if(state.weaponChoice.techno || state.weaponChoice.point) try {
        ForceWeapon::Bind(state.weaponChoice,c,general,kind,index);
    } catch(...) {
        state.weaponChoice.types.erase(uint64_t(index)*4+kind);
        if(kind==YR_TECHNO_BUILDING) state.weaponChoice.defenses.erase(index);
        if(kind==YR_TECHNO_UNIT) state.weaponChoice.naval.erase(index);
    }
    if(state.attackRange.handle) try {
        AttackRange::BindType(state.attackRange,c,general,uint64_t(index)*4+kind);
    } catch(...) {state.attackRange.ranks.erase(uint64_t(index)*4+kind);}
    if (state.searchScore && unsigned(kind)<=YR_TECHNO_BUILDING) try {BindScore(state.search,c,general,kind,index);}
    catch (...) {
        state.search.scores[kind].erase(id);
        state.search.alwaysThreat.erase(uint64_t(index)*4+kind);
    }
    if (state.runs.policy) try {BindSearch(state.search,c,general,kind,index);}
    catch (...) {
        const uint64_t key=uint64_t(index)*4+kind;
        state.search.types.erase(key);state.search.clocks.erase(key);
    }
    if (state.stance.handle) try {
        state.stance.bind(kind,index,c.flag("CeaseFireStance",0)==1);
        state.stance.configure(c,general,kind,index);
    } catch (...) {state.stance.defaults.erase(PhobosClient::Stance::index(kind,index));}
    if (state.structure) try {BindStructure(state,c,general,kind,index);}
    catch (...) {state.structures={};}
    if (sharedArt || state.mealMotion || state.trailPath || state.trailMotion)
        MotionArt::Bind(state,c,uint64_t(index)*4+kind);
    // Shared configure hashes ordered reads. Local notification availability
    // must only gate receiving and drawing, never these configuration reads.
    if (kind==YR_TECHNO_BUILDING && state.incomeReceipt)
        state.receipts.bind(c,index,Conversion::house);
    if (state.reader) state.digits.bind(c,kind,index,Conversion::house);
    if (state.reader) state.boxes.bind(c,kind,index,Conversion::house);
    BindInsignia(state,c,uint64_t(index)*4+kind);
    if (state.reader) {
        const auto key=uint64_t(index)*4+kind;
        state.hiddenBars.erase(key);state.permanentBars.erase(key);
        if (!state.barBound) {
            state.extendedBar=Rules{*cfg,"AudioVisual"}.flag("ExtendedHealthBarDrawing",0)!=0;
            state.barBound=true;
        }
        try {
            const auto style=PhobosHealth::read(c);
            if (style.permanent && !style.hide && !style.hidePips) state.permanentBars.insert(key);
            // HidePips suppresses health itself, not ammo/cargo pips.
            if (style.hide || style.hidePips) state.hiddenBars.emplace(key,style.hide ?
                YR_B_HIDE_BAR|YR_B_HIDE_BOARD|YR_B_HIDE_PIPS : YR_B_HIDE_BAR);
        } catch (...) { /* Native style. */ }
    }
    if (state.special || state.ops || state.alertPreview || state.draw || state.frenzyHit || state.warheads.temporal ||
        state.provoke || state.warheads.rock || state.warheads.signedArmor || state.mapEffects.map || state.mapEffects.shape ||
        state.ammoEffects.depth || state.ammoEffects.field || state.ammoEffects.direct ||
        (actions.struct_size>=offsetof(YR_ActionsV1,loss_rules)+sizeof(actions.loss_rules) && actions.loss_rules) ||
        state.hitOrders.handler ||
        state.carrierHit.seat || state.carrierHit.jet ||
        state.worldBlast.world || state.radiation.emit || state.postHit.loadout || state.postHit.move || HasParasite(actions) ||
        state.impacts.impact || state.impacts.flash) try {ConfigureStrikes(state,c,kind,index);}
    catch (...) {state.strikeReady=false;state.targetMasks.clear();state.strikeTypes.clear();}
    if (state.strikeReady && state.hitOrders.handler) try {
        CriticalHit::bindType(state.hitOrders,c,uint64_t(index)*4+kind);
    } catch (...) {state.hitOrders.critInvalid=true;}
    try {BindSuppression(state.hitOrders,c,kind,index);} catch (...) {state.hitOrders.pairs.clear();}
    try {BindParasite(state,c,kind);} catch (...) {}
    try {BindHealth(state,c,kind);} catch (...) {}
    try {BindIdentity(state,c,general,kind);} catch (...) {}
    try {BindCloak(state,c,general);} catch (...) { /* No partial list. */ }
    try {BindHits(state);} catch (...) { /* Host owns any previously accepted rules. */ }
    if (state.plane || state.recruit.release) try {BindDropTeams(state,general);}
    catch (...) {state.teams.clear();state.recruit.byTeam.clear();state.recruit.onRelease=-1;}
    if (state.special && state.temporalPower<0)
        state.temporalPower=general.flag("Temporal.KillPoweredAnim",1);
    if (state.special) try {ConfigureLanding(state,c,general,kind,index);} catch (...) {state.missions.clear();}
    if (state.landing || state.chute || state.ordnance || state.trailPath || state.trailPlan || state.initial || state.projectiles.gravity ||
        state.projectiles.terminal || state.projectiles.aim || state.projectiles.ray || state.projectiles.obstacle || state.projectiles.home || state.projectiles.dispersion || state.projectiles.instant || state.projectiles.altitude || state.projectiles.pitch ||
        state.intercepts.contact || state.projectiles.parentFx || state.projectiles.effects || state.projectiles.fragment || state.projectiles.split ||
        state.projectiles.cluster || state.projectiles.beam || state.projectiles.shrapnel || state.projectiles.palette || state.projectiles.scheme) {
        try {ConfigureChutes(state,general);} catch (...) {state.chutes.clear();}
    }
    if (state.pod && kind!=YR_TECHNO_BUILDING) {
        try {ConfigurePod(state,c);} catch (...) {state.pods.clear();}
    }
    if (state.endpoint || state.delay.handle || state.shots.damage || state.hitOrders.handler || state.radiation.emit || state.postHit.loadout || state.runs.policy || state.timer || state.recoil || state.sequence || state.extras.marker || state.extras.ambient) {
        try {ConfigureRuns(state,general);} catch (...) {state.runs.reset();state.radiation.reset();}
    }
    if (actions.transitions) try {BindAutoChange(state,c,kind,index);}
    catch (...) {state.autoChange.erase(uint64_t(index)*4+kind);}
    try {BindWarp(state,c,general,uint64_t(index)*4+kind);}
    catch (...) {state.warps.erase(uint64_t(index)*4+kind);}
    BindCarrier(state,c,kind,index);
    try {BindRadar(state,c,uint64_t(index)*4+kind);} catch (...) {}
    try {BindBattle(state.battle,c,damage);} catch (...) {state.battle.enabled=false;}
    try {Countries(state,c);} catch (...) {state.crew.clear();state.sight.ready=false;}
    if (state.events) try {BindSight(state,c,kind,index);}
    catch (...) {state.sight.types.erase(uint64_t(index)*4+kind);if (kind==YR_TECHNO_BUILDING) state.sight.radii.erase(index);}
    if (kind==YR_TECHNO_UNIT) {
        if (state.events) try {BindGather(state,c,index);} catch (...) {state.gather.erase(index);}
        // DirectFreeRefinery requests a berth, not a transfer. Quick
        // unloading replaces this branch only for an enabled harvester.
        const bool weed=c.flag("Weeder",0)==1;
        const bool quick=c.flag("HarvesterQuickUnloader",0)==1;
        const bool miner=c.flag("Harvester",0)==1;
        state.quickMiners.erase(index);
        if (actions.reserve_dock && !quick && (weed || miner)) actions.reserve_dock(1);
        if (quick && state.fallSpeed && ((weed && actions.quick_unload) ||
            (!weed && miner && state.quickActions))) try {
            state.quickMiners.insert(index);
            // No second settlement in the receipt. Dual flags use the weed path.
            constexpr auto receipt=+[](void*,const YR_QuickUnloadV1*){};
            const int bound=weed ? actions.quick_unload(receipt,&state) :
                state.quickActions->quick_quote(receipt,QuickCash,&state);
            if (bound!=1) state.quickMiners.erase(index);
        } catch (...) {state.quickMiners.erase(index);}
        // Unit/Hooks.Harvester.cpp: load animation uses integer ticks;
        // dump compares the stage against a fractional minute threshold.
        const int load=c.number("HarvesterLoadRate",-1,0,INT_MAX/3);
        const double dump=state.dumpBound ? c.real("HarvesterDumpRate",-1.,0.,INT_MAX/900.)*900. : -1.;
        const int guard=state.runs.policy && c.flag("Harvester.CanGuardArea",0)==1 ?
            1+(c.flag("Harvester.CanGuardArea.RequireTarget",0)==1) : 0;
        state.mining.erase(index);
        if (load>=0 || dump>=0 || guard) try {state.mining.emplace(index,State::Mining{load,guard,dump});}
        catch (...) {} // Each omitted field leaves its native path intact.
        try {Gunner(state,c,general);} catch (...) {state.groups.clear();}
    }
    try {Spawns(state,c,general,kind);} catch (...) { /* no partial list */ }
    if (kind==YR_TECHNO_UNIT || kind==YR_TECHNO_BUILDING)
        BindBoarding(actions,c,general,kind);
    if (kind==YR_TECHNO_BUILDING) return;
    if (kind==YR_TECHNO_AIRCRAFT) {
        try {Aircraft(state,c,general,index);} catch (...) {state.flight.erase(index);}
    }
    Cabin(actions,c,general,damage);
    if (state.fall) {
        try {BindFall(state,c,damage,kind,index);}
        catch (...) {state.falls.erase(uint64_t(index)*4+kind);}
    }
    if (kind!=YR_TECHNO_INFANTRY) {
        try {Ambulance(state,c);} catch (...) { /* no writes before full validation */ }
    }
    try {BindVoice(state,c,kind,index);}
    catch (...) {state.sounds.erase(uint64_t(index)*4+kind);}
    const auto option=[&](const Rules& base,const char* key) {return c.flag(key,base.flag(key,-1));};
    if (kind==YR_TECHNO_UNIT || kind==YR_TECHNO_INFANTRY) {
        // Only submit explicit jumpjet overrides. Native landing safety,
        // terrain and altitude queries remain in the locomotor.
        const int predict=general.flag("JumpjetClimbPredictHeight",-1);
        const int ignore=option(general,"JumpjetClimbIgnoreBuilding");
        const int keep=general.flag("JumpjetClimbWithoutCutOut",-1);
        // Native SpeedName runs from Foot (0) through FloatBeach (7).
        const int speed=c.number("JumpjetSpeedType",-1,0,7);
        if (predict>=0) actions.movement(YR_MOVE_JET_PREDICT,predict);
        if (ignore>=0) actions.movement(YR_MOVE_JET_IGNORE_BUILDINGS,ignore);
        if (keep>=0) actions.movement(YR_MOVE_JET_NO_STOP,keep);
        if (speed>=0) actions.movement(YR_MOVE_JET_SPEED_TYPE,speed);
    }
    if (kind==YR_TECHNO_INFANTRY) {
        BindIdle(state,c,index);
        try {Infantry(state,c,index);} catch (...) {state.infantry.erase(index);}
        return;
    }
    const int keep=option(damage,"DriverKilled.KeptPassengers");
    const int kill=option(damage,"DriverKilled.KillPassengers");
    const int tags=Tags(c,Tags(general,-1));
    if (keep>=0 || kill>=0 || tags>=0)
        actions.survivors((keep>0 ? YR_DRIVER_KEEP_PASSENGERS : 0) |
            (kill>0 ? YR_DRIVER_KILL_PASSENGERS : 0) | (tags<0 ? int(YR_SURVIVOR_DEFAULT) : tags));
    if (kind!=YR_TECHNO_UNIT) return;
    TurnTarget::Bind(state,c,index);
    const int sink=option(general,"Sinkable");
    const int squid=option(general,"Sinkable.SquidGrab");
    const int speed=c.number("SinkSpeed",general.number("SinkSpeed",0,1,65535),1,65535);
    if (c.flag("AircraftCarrier",0)>0) actions.movement(YR_MOVE_SINKABLE,1);
    else if (sink>=0) actions.movement(YR_MOVE_SINKABLE,sink);
    if (squid>=0) actions.movement(YR_MOVE_SQUID_SINK,squid);
    if (speed) actions.movement(YR_MOVE_SINK_SPEED,speed);
    const Rules visual{*cfg,"AudioVisual"};
    if (option(visual,"JumpjetTilt")>0) {
        auto factor=[&](const char* key) {
            return float(c.real(key,visual.real(key,1,-FLT_MAX,FLT_MAX),-FLT_MAX,FLT_MAX));
        };
        const YR_JetTiltV1 tilt{sizeof(tilt),factor("JumpjetTilt.ForwardAccelFactor"),
            factor("JumpjetTilt.ForwardSpeedFactor"),factor("JumpjetTilt.SidewaysRotationFactor"),
            factor("JumpjetTilt.SidewaysSpeedFactor")};
        actions.jet_tilt(&tilt);
    }
    try {TunnelRules(state,c,general,index);}
    catch (...) {state.types.erase(index);}
}
}
// DLL-private handoff, no public service change or retained config view.
void StageMeal(const YR_SidebarConfigV2* view,const char* id) noexcept {
    localMeal.capture(view,id);
}
// Only the local sidebar view supplies CSF. On a language/side rebind
// refresh configured notifications only, never enumerate game objects.
void SuperNotices::translate(const YR_SidebarConfigV2* cfg) noexcept {
    for (auto& [_,cue]:cues) {
        auto& text=cue.data.text;
        text[0]=0;
        if (!cfg || !cfg->localize || !cue.label[0]) continue;
        if (const auto* value=cfg->localize(cfg->context,cue.label)) {
            const auto n=wcsnlen(value,128);
            if (n<128) std::memcpy(text,value,(n+1)*sizeof(*text));
        }
    }
}
static int32_t __cdecl DispatchNotice(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!e || e->struct_size<sizeof(*e)) return YR_B_PASS;
    return e->kind==YR_B_SUPER_NOTICE || e->kind==YR_B_LINK_NOTICE ?
        SuperNotice(user,e,out) : ClientNotice(user,e,out);
}
static int32_t __cdecl DispatchCycle(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!e || e->struct_size<sizeof(*e) || e->stage!=YR_B_TERRAIN_CYCLE) return YR_B_PASS;
    return e->data.scene.flags==1 ? SowDecision(user,e,out) : GroundEvent(user,e,out);
}
bool Connect(State& state,const YR_ServicesV1* registry) noexcept {
    const auto* modules=YRpp::FindV1<YR_ModulesV1>(registry,YR_MODULES_SERVICE);
    // A short sync table can still enable the rest of the simulation.
    constexpr uint32_t syncPrefix=offsetof(YR_ModuleSyncV1,submit_selection);
    const auto* sync=YRpp::FindV1<YR_ModuleSyncV1>(registry,YR_MODULE_SYNC_SERVICE,syncPrefix);
    constexpr uint32_t extent=offsetof(YR_ActionsV1,jet_tilt)+sizeof(YR_ActionsV1::jet_tilt);
    const auto* actions=YRpp::FindV1<YR_ActionsV1>(registry,YR_ACTIONS_SERVICE,extent);
    if (!modules || !modules->subscribe || !sync || !sync->enable || !actions ||
        !actions->parameters || !actions->movement || !actions->fast_board ||
        !actions->survivors || !actions->jet_tilt) return true;
    const YR_CarrierActionsV1* carrier=nullptr;
    if (actions->struct_size>=sizeof(YR_CarrierActionsV1) && modules->persist &&
        actions->after_logic && actions->read_seats && actions->transport) {
        const auto* full=static_cast<const YR_CarrierActionsV1*>(
            registry->find(registry->context,YR_ACTIONS_SERVICE,1,sizeof(YR_CarrierActionsV1)));
        if (full && full->base.struct_size>=sizeof(*full) && &full->base==actions && full->watch_cargo)
            carrier=full;
    }
    YR_SimModuleV1 module{sizeof(module),1,provider,config,0,0,&state,Dispatch,
        nullptr,nullptr,nullptr,nullptr,Configure};
    YR_SyncOptionsV1 options{sizeof(options),0,provider,config};
    auto routes=Manual::Routes(state,registry);
    if (carrier) routes.enabled|=Repair::mask;
    state.stance.api=YRpp::FindV1<YR_StanceV1>(registry,YR_STANCE_SERVICE);
    if (state.stance.api && state.stance.api->abi_version==1 && state.stance.api->selection && state.stance.api->apply && state.stance.api->read)
        routes.enabled|=ModuleInput::Bit(ModuleInput::Aggressive)|ModuleInput::Bit(ModuleInput::CeaseFire);
    else state.stance.api=nullptr;
    routes.key=ResolveInput;
    routes.execute=ExecuteInput;
    state.commands.bind(registry,*sync,routes);
    if (state.stance.api) state.commands.stanceSelection=state.stance.api->selection;
    module.event_mask=options.wire_mask=state.commands.routes.enabled;
    if (options.wire_mask) options.input=LocalCommand;
    if (carrier) {
        module.schema=25;
        module.state_size=blockBytes;
        module.save=Save;module.validate=Validate;module.restore=Restore;module.clear=Clear;
        options.state_word=Word;
    }
    if (!modules->subscribe(&module)) {state.commands={};return true;}
    // Once subscribed, a failure must abort this connection. The host
    // removes registrations before calling disconnect, including on error.
    if (!sync->enable(&options) || !actions->parameters(provider,parameters,Query)) return false;
    if (actions->crew && actions->catalog && !actions->crew(provider,Crew)) return false;
    state.placement.bound=actions->struct_size>=offsetof(YR_ActionsV1,animation_placement)+sizeof(actions->animation_placement) &&
        actions->animation_placement && actions->catalog &&
        actions->animation_placement(provider,AnimPlacement::Plan,AnimPlacement::Receipt)==1;
    // A provider owns one rate slot. Try legacy DUMP only if the
    // combined request was declined, never after successful registration.
    state.idleBound=actions->rates && actions->rates(provider,YR_RATE_DUMP|YR_RATE_IDLE,TypeRate)==1;
    state.dumpBound=state.idleBound || (actions->rates && actions->rates(provider,YR_RATE_DUMP,TypeRate)==1);
    state.warpBound=actions->struct_size>=offsetof(YR_ActionsV1,warp)+sizeof(actions->warp) &&
        actions->warp && actions->warp(provider,WarpEffect)==1;
    bool retirement=false;
    if (carrier) {
        if (actions->after_logic(provider,CargoAfter)!=1) return false;
        state.carrier=carrier;
        state.cargo.modules=modules;
        state.cargo.actions=actions;
        // The host owns registration until disconnect. A short table or
        // declined registration retains the existing CARGO_RETIRED path.
        if (actions->struct_size>=sizeof(YR_RetirementActionsV1)) {
            const auto* tail=static_cast<const YR_RetirementActionsV1*>(
                registry->find(registry->context,YR_ACTIONS_SERVICE,1,sizeof(YR_RetirementActionsV1)));
            if (tail && &tail->base==carrier && tail->watch_retirement)
                retirement=tail->watch_retirement(provider,Retired)==1;
        }
    }
    if (actions->struct_size>=sizeof(YR_QuickActionsV1)) {
        const auto* full=static_cast<const YR_QuickActionsV1*>(
            registry->find(registry->context,YR_ACTIONS_SERVICE,1,sizeof(YR_QuickActionsV1)));
        if (full && &full->base.base.base==actions && full->quick_quote) state.quickActions=full;
    }
    if (actions->struct_size>=sizeof(YR_ProjectileActionsV1)) {
        const auto* full=static_cast<const YR_ProjectileActionsV1*>(
            registry->find(registry->context,YR_ACTIONS_SERVICE,1,sizeof(YR_ProjectileActionsV1)));
        if (full && &full->base.base.base.base==actions && full->bind_trajectory && full->shot_metrics)
            state.projectileActions=full;
    }
    state.jamRetire=retirement;
    state.api=actions;
    constexpr uint32_t refSize=offsetof(YR_TechnoReaderV1,read)+sizeof(YR_TechnoReaderV1::read);
    const auto* reader=YRpp::FindV1<YR_TechnoReaderV1>(registry,YR_TECHNO_READER_SERVICE,refSize);
    if (reader && reader->read) state.reader=reader;
    state.entries=YRpp::FindV1<YR_IniKeysV1>(registry,YR_INI_KEYS_SERVICE);
    const auto* events=YRpp::FindV1<YR_BEventsV1>(registry,YR_B_EVENTS_SERVICE);
    constexpr uint32_t limit=offsetof(YR_BOperationsV1,asset)+sizeof(YR_BOperationsV1::asset);
    const auto* ops=YRpp::FindV1<YR_BOperationsV1>(registry,YR_B_OPERATIONS_SERVICE,limit);
    const auto* bounce=YRpp::FindV1<YR_BBounceV1>(registry,YR_BOUNCE_SERVICE);
    if (bounce && bounce->surface && bounce->impact) state.bounce=bounce;
    if (events && events->subscribe && events->unsubscribe) {
        state.events=events;
        state.badges.keys=state.entries;
        // A host without pre-tick support can still accept legacy credit.
        state.animDamage.policy=events->subscribe(YR_B_ANIM_POLICY,0,provider,AnimationDamageEvent,&state);
        state.animDamage.hit=events->subscribe(YR_B_ANIM_HIT,0,provider,AnimationDamageEvent,&state);
        state.badge=events->subscribe(YR_B_BADGE,0,provider,Insignia,&state);
        state.animAction=events->subscribe(YR_B_ANIM_ACTION,0,provider,MapActionPolicy,&state);
        state.buildAction=events->subscribe(YR_B_BUILD_ACTION,0,provider,MapActionPolicy,&state);
        const auto campaign=[](void* user,const YR_BEventV1* e,YR_BReplyV1* out)->int32_t {
            if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out))
                return YR_B_PASS;
            auto& data=static_cast<State*>(user)->missionUI;
            if (e->stage==YR_B_LOAD_SETTINGS && data.load) return data.loading(*e,*out);
            if (e->stage==YR_B_CAMPAIGN && data.campaign) return data.apply(*e,*out,local.showBriefing);
            return YR_B_PASS;
        };
        state.missionUI.load=events->subscribe(YR_B_LOAD_SETTINGS,0,provider,campaign,&state);
        state.missionUI.campaign=events->subscribe(YR_B_CAMPAIGN,0,provider,campaign,&state);
        state.lines.handle=events->subscribe(YR_B_PARALLEL_LINE,0,provider,
            [](void* user,const YR_BEventV1* e,YR_BReplyV1* out)->int32_t {
                if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
                    e->stage!=YR_B_PARALLEL_LINE) return YR_B_PASS;
                return static_cast<State*>(user)->lines.choose(*e,*out);
            },&state);
        state.teamDelay.handle=events->subscribe(YR_B_TEAM_DELAY,0,provider,
            [](void* user,const YR_BEventV1* e,YR_BReplyV1* out)->int32_t {
                if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
                    e->stage!=YR_B_TEAM_DELAY) return YR_B_PASS;
                return static_cast<State*>(user)->teamDelay.choose(*e,*out);
            },&state);
        state.recruit.match=events->subscribe(YR_B_RECRUIT_MATCH,0,provider,RecruitmentDecision,&state);
        state.recruit.check=events->subscribe(YR_B_RECRUIT_CHECK,0,provider,RecruitmentDecision,&state);
        state.recruit.release=events->subscribe(YR_B_RECRUIT,0,provider,RecruitmentDecision,&state);
        state.repairEntry=events->subscribe(YR_B_REPAIR_ENTRY,0,provider,BuildingEntry,&state);
        state.naturalEntry=events->subscribe(YR_B_NATURAL,0,provider,BuildingEntry,&state);
        if (carrier) {
            const auto* refs=YRpp::FindV1<YR_ReferencesV1>(registry,YR_REFERENCES_SERVICE);
            if (refs && refs->save_house && refs->bind_house) {
                state.cadence.refs=refs;
                state.cadence.handle=events->subscribe(YR_B_SUPER_CYCLE,0,provider,SuperCycle,&state);
            }
        }
        constexpr uint32_t countBytes=offsetof(YR_BOperationsV1,prerequisite)+sizeof(YR_BOperationsV1::prerequisite);
        const auto* counts=YRpp::FindV1<YR_BOperationsV1>(registry,YR_B_OPERATIONS_SERVICE,countBytes);
        if (state.api && state.api->catalog) {
            if (counts && counts->prerequisite) {
                state.supers.counts=counts;
                state.supers.eligible=events->subscribe(YR_B_SW_ELIGIBLE,0,provider,SuperPlans::availability,&state);
                if (state.supers.eligible)
                    state.supers.dependency=events->subscribe(YR_B_SUPER_DEPENDENCY,0,provider,SuperPlans::availability,&state);
            }
            constexpr uint32_t sampleSize=offsetof(YR_BOperationsV1,air_sample)+sizeof(YR_BOperationsV1::air_sample);
            const auto* tracker=YRpp::FindV1<YR_BOperationsV1>(registry,YR_B_OPERATIONS_SERVICE,sampleSize);
            if (tracker && tracker->air_sample) {
                state.supers.sample=tracker->air_sample;
                state.supers.pick=events->subscribe(YR_B_SW_PICK,0,provider,AirCluster::pick,&state);
            }
            state.supers.pulse=events->subscribe(YR_B_PULSE_SLOT,0,provider,SuperPlans::pulseSlot,&state);
            state.supers.plan=events->subscribe(YR_B_SW_PLAN,0,provider,SuperPlans::decide,&state);
            state.supers.next=events->subscribe(YR_B_SUCCESSORS,0,provider,SuperPlans::decide,&state);
        }
        state.fall=events->subscribe(YR_B_FALL_DAMAGE,0,provider,FallDamage,&state);
        if (!state.fall) return false;
        state.runs.policy=events->subscribe(YR_B_ORDER_POLICY,0,provider,Strafe,&state);
        if (!state.runs.policy) return false;
        state.recoil=events->subscribe(YR_B_RECOIL,0,provider,WeaponClock,&state);
    state.sequence=events->subscribe(YR_B_SEQUENCE,0,provider,WeaponClock,&state);
        state.timer=events->subscribe(YR_B_WEAPON_TIME,0,provider,WeaponClock,&state);
        if (state.reader) state.burstControl=events->subscribe(YR_B_BURST_CONTROL,0,provider,Rhythm::Event,&state);
        state.history.enabled=retirement && state.reader && ops && ops->asset && actions->catalog;
        if (state.history.enabled) state.delay.handle=events->subscribe(YR_B_PRE_FIRE,0,provider,PreShot::Gate,&state);
        state.rotation=events->subscribe(YR_B_ROTATION,0,provider,Mounts::Event,&state);
        state.mountDraw=events->subscribe(YR_B_MOUNT_DRAW,0,provider,Mounts::Event,&state);
        state.infantryRate=events->subscribe(YR_B_INFANTRY_RATE,0,provider,Rhythm::Event,&state);
        state.reloadTime=events->subscribe(YR_B_RELOAD_DURATION,0,provider,Rhythm::Event,&state);
        state.searchScore=events->subscribe(YR_B_SEARCH,0,provider,ScoreEvent,&state);
        state.followSpace=YRpp::FindV1<YR_SpaceV1>(registry,YR_SPACE_SERVICE);
        if (state.reader && state.followSpace && state.followSpace->range && ops &&
            ops->struct_size>=offsetof(YR_BOperationsV1,tactics)+sizeof(ops->tactics) && ops->tactics)
            state.followRoute=events->subscribe(YR_B_FOLLOW_ROUTE,0,provider,AttackMoveFollow,&state);
        state.attackRange.handle=events->subscribe(YR_B_DISTANCE,0,provider,AttackRange::Decide,&state);
        state.secondary.handle=events->subscribe(YR_B_FALLBACK,0,provider,Secondary::Decide,&state);
        if (carrier && retirement && ops && ops->actor) {
            state.descent.edge=events->subscribe(YR_B_DESCENT,0,provider,Falling::Edge,&state);
            if (state.descent.edge)
                state.descent.query=events->subscribe(YR_B_FALL_TARGETS,0,provider,Falling::Query,&state);
        }
        state.weaponFilter.area=events->subscribe(YR_B_AREA_POINT,0,provider,WeaponFilter::AreaPoint,&state);
        state.weaponFilter.eligible=events->subscribe(YR_B_ELIGIBLE,0,provider,WeaponFilter::Acquire,&state);
        state.guardScan.handle=events->subscribe(YR_B_GUARD_MODE,0,provider,GuardScan::Guard,&state);
        if(state.reader) {
            state.weaponChoice.techno=events->subscribe(YR_B_WEAPON,0,provider,ForceWeapon::Choose,&state);
            state.weaponChoice.point=events->subscribe(YR_B_WEAPON_POINT,0,provider,ForceWeapon::Choose,&state);
        }
        state.initialScan=events->subscribe(YR_B_SCAN_INITIAL,0,provider,ScanEvent,&state);
        state.scanDelay=events->subscribe(YR_B_SCAN_DELAY,0,provider,ScanEvent,&state);
        if (carrier && ops && ops->actor && ops->asset) {
            state.runs.prepare=events->subscribe(YR_B_AIR_RUN,0,provider,Strafe,&state);
            state.runs.result=events->subscribe(YR_B_AIR_RUN_RESULT,0,provider,Strafe,&state);
            if (!state.runs.prepare || !state.runs.result) return false;
        }
        if (carrier && ops && ops->asset && ops->effect_layer) {
            state.published=events->subscribe(YR_B_LAYER_PUBLISHED,0,provider,ScaleEvent,&state);
            if (state.published) {
                state.timing=events->subscribe(YR_B_TARGET_TIMING,0,provider,ScaleEvent,&state);
                state.pivot=events->subscribe(YR_B_PIVOT,0,provider,ScaleEvent,&state);
                state.voxel=events->subscribe(YR_B_VOXEL,0,provider,ScaleEvent,&state);
                state.shadow=events->subscribe(YR_B_SHADOW,0,provider,ScaleEvent,&state);
                state.part=events->subscribe(YR_B_PART_SHADOW,0,provider,ScaleEvent,&state);
                if (!state.timing || !state.pivot || !state.voxel || !state.shadow || !state.part) return false;
            }
        }
        // Local AE laser trails need committed layer publication, independent
        // of synchronized carrier/model scaling support or asset constructors.
        if (!state.published && ops && ops->effect_layer)
            state.published=events->subscribe(YR_B_LAYER_PUBLISHED,0,provider,ScaleEvent,&state);
        state.layer=events->subscribe(YR_B_LAYER_CHANGE,0,provider,LayerDecision,&state);
        state.edit=events->subscribe(YR_B_LAYER_INPUT,0,provider,LayerDecision,&state);
        if (!state.layer || !state.edit) return false;
        state.plane=events->subscribe(YR_B_DROP_PLANE,0,provider,SpecialDecision,&state);
        state.special=events->subscribe(YR_B_SPECIAL_RULE,0,provider,SpecialDecision,&state);
        if (state.reader) state.grindAudio=events->subscribe(YR_B_GRIND_AUDIO,0,provider,GrindAudio,&state);
        if (ops && ops->asset) state.alertPreview=events->subscribe(YR_B_ALERT_PREVIEW,0,provider,CombatAlert,&state);
        state.battle.casualty=events->subscribe(YR_B_LOCAL_LOSS,0,provider,BattleCue,&state);
        if (state.battle.casualty) state.battle.cue=events->subscribe(YR_B_LOCAL_CUE,0,provider,BattleCue,&state);
        state.readyVoice=events->subscribe(YR_B_READY_VOICE,0,provider,ReadyVoice,&state);
        state.rebuildNode=events->subscribe(YR_B_NODE,0,provider,RebuildDecision,&state);
        if (state.rebuildNode)
            state.upgradeNode=events->subscribe(YR_B_UPGRADE_NODE,0,provider,RebuildDecision,&state);
        state.economy=events->subscribe(YR_B_ECONOMY,0,provider,EconomyDecision,&state);
        state.fallSpeed=events->subscribe(YR_B_UNIT_RULE,0,provider,DropDecision,&state);
        state.revealRadius=events->subscribe(YR_B_REVEAL_RADIUS,0,provider,SightDecision,&state);
        state.sightShare=events->subscribe(YR_B_SIGHT_SHARE,0,provider,SightDecision,&state);
        if (state.reader) { // ReadHouse also serves local ANIM_DRAW independently of SIGHT_SHARE.
            constexpr auto bytes=offsetof(YR_TechnoReaderV1,read_house)+sizeof(YR_TechnoReaderV1::read_house);
            const auto* houses=YRpp::FindV1<YR_TechnoReaderV1>(registry,YR_TECHNO_READER_SERVICE,bytes);
            if (houses==state.reader) state.sightHouse=houses->read_house;
        }
        if (ops && ops->asset) state.areaView=events->subscribe(YR_B_AREA_VIEW,0,provider,ImpactView,&state);
        if (ops && ops->asset) state.hitCredits=events->subscribe(YR_B_HIT_CREDITS,0,provider,HitCredits,&state);
        if (ops && ops->asset) state.frenzyHit=events->subscribe(YR_B_HIT_POLICY,0,provider,FrenzyHit,&state);
        if (!state.plane || !state.special || !state.fallSpeed) return false;
        state.pod=events->subscribe(YR_B_POD_RULE,0,provider,DropDecision,&state);
        state.chute=events->subscribe(YR_B_CHUTE,0,provider,DropDecision,&state);
        if (!state.pod || !state.chute) return false;
        state.rocket=events->subscribe(YR_B_ROCKET,0,provider,AirDecision,&state);
        state.art=events->subscribe(YR_B_ATTACHED_ART,0,provider,AirDecision,&state);
        if (!state.rocket || !state.art) return false;
        state.edge=events->subscribe(YR_B_AIR_EDGE,0,provider,AirDecision,&state);
        state.spawn=events->subscribe(YR_B_AIR_SPAWN,0,provider,AirDecision,&state);
        if (!state.edge || !state.spawn) return false;
        state.draw=events->subscribe(YR_B_AIR_DRAW,0,provider,AirDecision,&state);
        if (state.reader) state.stance.handle=events->subscribe(YR_B_STANCE,0,provider,StanceDecision,&state);
        if (state.reader) state.structure=events->subscribe(YR_B_AUTO_STRUCTURE,0,provider,StructureDecision,&state);
        if (state.reader) state.bar=events->subscribe(YR_B_BAR_LOCAL,0,provider,Bar,&state);
        if (state.reader || (ops && ops->asset && ops->effect_layer)) {
            state.icons=events->subscribe(YR_B_VISIBLE_ART_LAYERED,0,provider,VisibleDisplay,&state);
            state.layeredArt=state.icons!=0;
            if (!state.icons) state.icons=events->subscribe(YR_B_VISIBLE_ART,0,provider,VisibleDisplay,&state);
        }
        if (state.reader) {
            state.marker=events->subscribe(YR_B_MARKER_WITH_DETAILS,0,provider,Marker,&state);
            state.markerDetails=state.marker!=0;
            if (!state.marker) state.marker=events->subscribe(YR_B_MARKER,0,provider,Marker,&state);
        }
        // Register SETTLED independently of local preferences. Only offline
        // notices can activate receipts, never an input to simulation.
        state.incomeReceipt=events->subscribe(YR_B_SETTLED,0,provider,IncomeSettled,&state);
        state.damageReceipt=events->subscribe(YR_B_DAMAGED,0,provider,ObserveDamage,&state);
        if (state.incomeReceipt && state.marker && reader &&
            reader->struct_size>=offsetof(YR_TechnoReaderV1,read_session)+sizeof(reader->read_session) &&
            reader->read && reader->read_session && reader->read_owner) {
            const auto* localEvents=YRpp::FindV1<YR_LocalEventsV1>(registry,YR_LOCAL_EVENTS_SERVICE);
            if (localEvents && localEvents->subscribe)
                state.receipts.watching=localEvents->subscribe(localEvents->context,
                    YR_NOTICE_SESSION|YR_NOTICE_OBJECT,IncomeLifetime,&state)==1;
        }
        state.notice=events->subscribe(YR_B_NOTICE,0,provider,DispatchNotice,&state);
        state.ui=events->subscribe(YR_B_UI_OPTION,0,provider,LocalOption,&state);
        state.cameoArt=events->subscribe(YR_B_CAMEO,0,provider,CameoArt,&state);
        state.cardCounts=state.cameoArt ? PhobosDisplay::CountCallback(counts) : nullptr;
        state.rememberRadar=events->subscribe(YR_B_REMEMBER_RADAR,0,provider,RememberRadar,&state);
        state.ringVisibility=events->subscribe(YR_B_RING,0,provider,RadialVisibility,&state);
        if (state.ringVisibility && state.marker) state.input.displayReady|=PhobosClient::Range;
    }
    if (state.events && ops && ops->asset) {
        state.signals.rule=events->subscribe(YR_B_OVERLOAD,0,provider,Signals::Overload,&state);
        state.signals.sound=events->subscribe(YR_B_OVERLOAD_SOUND,0,provider,Signals::Overload,&state);
        state.voice=events->subscribe(YR_B_VOICE,0,provider,Voice,&state);
        state.ops=ops;
        if (ops->struct_size>=sizeof(YR_BCritOperationsV1)) {
            const auto* critOps=static_cast<const YR_BCritOperationsV1*>(
                registry->find(registry->context,YR_B_OPERATIONS_SERVICE,1,sizeof(YR_BCritOperationsV1)));
            if (critOps && &critOps->base.base==ops && critOps->crit_chance && critOps->set_critical_rule && critOps->critical_context) {
                state.critOps=critOps;
                state.hitOrders.criticalRules=critOps->set_critical_rule;
            }
        }
        state.mapEffects.map=events->subscribe(YR_B_MAP_IMPACT,0,provider,MapDecision,&state);
        state.mapEffects.shape=events->subscribe(YR_B_BLAST_SHAPE,0,provider,MapDecision,&state);
        state.ammoEffects.depth=events->subscribe(YR_B_BLAST_DEPTH,0,provider,AmmoDecision,&state);
        state.ammoEffects.field=events->subscribe(YR_B_FIELD_AMMO,0,provider,AmmoDecision,&state);
        state.ammoEffects.direct=events->subscribe(YR_B_IMPACT_AMMO,0,provider,AmmoDecision,&state);
        state.extras.center=events->subscribe(YR_B_BOMB_CENTER,0,provider,ExtraDecision,&state);
        state.extras.marker=events->subscribe(YR_B_BOMB_MARKER,0,provider,ExtraDecision,&state);
        state.extras.ambient=events->subscribe(YR_B_AMBIENT,0,provider,ExtraDecision,&state);
        state.extras.death=events->subscribe(YR_B_DEATH_GATE,0,provider,ExtraDecision,&state);
        state.projectiles.split=events->subscribe(YR_B_SPLIT_TARGETS,0,provider,ProjectileDecision,&state);
        state.flightRules=events->subscribe(YR_B_FLIGHT_RULES,0,provider,FlightRules,&state);
        state.endpoint=events->subscribe(YR_B_VISUAL_ENDPOINT,0,provider,ScatterEndpoint,&state);
        state.projectiles.fragment=events->subscribe(YR_B_FRAGMENT,0,provider,ProjectileDecision,&state);
        state.projectiles.parentFx=events->subscribe(YR_B_AIRBURST_FX,0,provider,ProjectileDecision,&state);
        state.projectiles.effects=events->subscribe(YR_B_SECONDARY,0,provider,ProjectileDecision,&state);
        state.hitOrders.handler=events->subscribe(YR_B_TRIGGER_PLAN,0,provider,HitOrderDecision,&state);
        state.hitOrders.extraStage=events->subscribe(YR_B_EXTRA_WARHEADS,0,provider,ExtraWarheadProgram,&state);
        state.shots.damage=events->subscribe(YR_B_SHOT_DAMAGE,0,provider,Shots::Damage,&state);
        if (state.hitOrders.handler)
            state.hitOrders.killed=events->subscribe(YR_B_KILL,0,provider,RecordKill,&state);
        state.revenge.enabled=state.hitOrders.killed && retirement && ops->actor;
        state.flh.muzzle=events->subscribe(YR_B_MUZZLE,0,provider,MuzzleDecision,&state);
        state.carrierHit.seat=events->subscribe(YR_B_SEAT_HIT,0,provider,CarrierDecision,&state);
        state.carrierHit.jet=events->subscribe(YR_B_JET_PROFILE,0,provider,CarrierDecision,&state);
        state.intercepts.contact=events->subscribe(YR_B_INTERCEPT,0,provider,InterceptDecision,&state);
        state.worldBlast.world=events->subscribe(YR_B_WORLD_HIT,0,provider,WorldDecision,&state);
        if (retirement && carrier && state.timing && state.cadence.refs && ops && ops->actor && ops->asset) {
            auto& post=state.postHit;
            post.refs=state.cadence.refs;
            post.loadout=events->subscribe(YR_B_DEATH_LOADOUT,0,provider,PostDecision,&state);
            if (ops->struct_size>=offsetof(YR_BOperationsV1,step)+sizeof(ops->step) && ops->step) {
                post.result=events->subscribe(YR_B_DISPLACE_RESULT,0,provider,PostDecision,&state);
                if (post.result) post.move=events->subscribe(YR_B_DISPLACE,0,provider,PostDecision,&state);
            }
        }
        if (retirement && state.reader &&
            state.reader->struct_size>=offsetof(YR_TechnoReaderV1,read_session)+sizeof(state.reader->read_session) &&
            state.reader->read_session) {
            const auto* v=YRpp::FindV1<YR_ReferencesV1>(registry,YR_REFERENCES_SERVICE);
            if (Radiation::available(ops,v)) {
                auto& a=state.radiation;
                a.refs=v;
                a.light=events->subscribe(YR_B_FIELD_LIGHT,0,provider,FieldDecision,&state);
                // Local tile lighting cannot gate the synchronized field.
                a.query=events->subscribe(YR_B_FIELD_LEVEL,0,provider,FieldDecision,&state);
                if (a.query) a.emit=events->subscribe(YR_B_FIELD_EMIT,0,provider,FieldDecision,&state);
            }
        }
        state.impacts.impact=events->subscribe(YR_B_IMPACT_STYLE,0,provider,ImpactDecision,&state);
        state.impacts.flash=events->subscribe(YR_B_FLASH,0,provider,LocalFlash,&state);
        state.provoke=events->subscribe(YR_B_PROVOKE,0,provider,ProvokeDecision,&state);
        state.warheads.rock=events->subscribe(YR_B_ROCK,0,provider,WarheadDecision,&state);
        state.warheads.temporal=events->subscribe(YR_B_TEMPORAL_STEP,0,provider,WarheadDecision,&state);
        state.warheads.signedArmor=events->subscribe(YR_B_SIGNED_ARMOR,0,provider,WarheadDecision,&state);
        if (retirement && state.reader && carrier)
            state.grindResult=events->subscribe(YR_B_GRIND_RESULT,0,provider,GrindResult,&state);
        state.protection=events->subscribe(YR_B_PROTECTION,0,provider,Protection,&state);
        auto& fx=state.effects;
        const auto* full=YRpp::FindV1<YR_TechnoReaderV1>(registry,YR_TECHNO_READER_SERVICE,
            offsetof(YR_TechnoReaderV1,read_session)+sizeof(YR_TechnoReaderV1::read_session));
        if (full && full==reader) fx.session=full->read_session;
        fx.key=events->subscribe(YR_B_BEACON_KEY,0,provider,EffectOption,&state);
        fx.slot=events->subscribe(YR_B_BEACON_SLOT,0,provider,EffectOption,&state);
        fx.disk=events->subscribe(YR_B_DISK_RADIUS,0,provider,EffectOption,&state);
        fx.bolt=events->subscribe(YR_B_BOLT_STYLE,0,provider,EffectOption,&state);
        fx.reaim=events->subscribe(YR_B_REAIM,0,provider,EffectOption,&state);
        fx.drift=events->subscribe(YR_B_DRIFT_LIMIT,0,provider,EffectOption,&state);
        fx.attached=events->subscribe(YR_B_ANIM_SYSTEM,0,provider,EffectOption,&state);
        auto& ground=state.ground;
        ground.overlay=events->subscribe(YR_B_OVERLAY,0,provider,GroundEvent,&state);
        ground.cycle=events->subscribe(YR_B_TERRAIN_CYCLE,0,provider,DispatchCycle,&state);
        ground.crumble=events->subscribe(YR_B_CRUMBLE,0,provider,GroundEvent,&state);
        ground.fallSound=events->subscribe(YR_B_CRUMBLE_SOUND,0,provider,GroundEvent,&state);
        ground.destroy=events->subscribe(YR_B_BREAK_ANIM,0,provider,GroundEvent,&state);
        ground.sound=events->subscribe(YR_B_BREAK_SOUND,0,provider,GroundEvent,&state);
        ground.minimap=events->subscribe(YR_B_MINIMAP,0,provider,GroundEvent,&state);
        state.deathChoice=events->subscribe(YR_B_DEATH_ART,0,provider,DeathArt::Event,&state);
        state.playback=events->subscribe(YR_B_DEPLOY_ART,0,provider,DeathArt::Event,&state);
        state.expiry=events->subscribe(YR_B_EXPIRY_FX,0,provider,DeathArt::Event,&state);
        state.landing=events->subscribe(YR_B_DEBRIS_IMPACT,0,provider,Landing::Event,&state);
        state.extraShadow=events->subscribe(YR_B_EXTRA_SHADOW,0,provider,Landing::Event,&state);
        state.animLayer=events->subscribe(YR_B_LAYER,0,provider,Landing::Event,&state);
        state.crater=events->subscribe(YR_B_CRATER,0,provider,Landing::Event,&state);
        state.badgePosition=events->subscribe(YR_B_BADGE_POSITION,0,provider,Badge::Event,&state);
        state.tint=events->subscribe(YR_B_TINT,0,provider,Light::Event,&state);
        state.colorize=events->subscribe(YR_B_COLORIZE,0,provider,Light::Event,&state);
        state.localArt=events->subscribe(YR_B_ART_LOCAL,0,provider,Light::Event,&state);
        state.smudgeStamp=events->subscribe(YR_B_SMUDGE_STAMP,0,provider,Light::Event,&state);
        state.lightStyle=events->subscribe(YR_B_LIGHT_STYLE,0,provider,Light::Event,&state);
        state.sequenceRate=events->subscribe(YR_B_SEQUENCE_RATE,0,provider,Sequence::Event,&state);
        state.turretFrame=events->subscribe(YR_B_TURRET_FRAME,0,provider,Sequence::Event,&state);
        state.turretImage=events->subscribe(YR_B_TURRET_IMAGE,0,provider,Sequence::Event,&state);
        state.wake=events->subscribe(YR_B_WAKE,0,provider,ActorArt::Event,&state);
        if (state.reader) state.promotion=events->subscribe(YR_B_RANK_EFFECT,0,provider,ActorArt::Event,&state);
        state.waterSequence=events->subscribe(YR_B_WATER_SEQUENCE,0,provider,ActorArt::Event,&state);
        state.sparkle=events->subscribe(YR_B_SPARKLES,0,provider,ActorArt::Event,&state);
        state.debrisDelay=events->subscribe(YR_B_TRAILER_DELAY,0,provider,ActorArt::Event,&state);
        state.models.image=events->subscribe(YR_B_UNIT_ART,0,provider,Model::decide,&state);
        state.models.moved=events->subscribe(YR_B_LAYER_MOVED,0,provider,Model::moved,&state);
        state.models.layers=events->subscribe(YR_B_SHADOW_LAYERS,0,provider,Model::decide,&state);
        state.models.shp=events->subscribe(YR_B_SHP,0,provider,ScaleEvent,&state);
        state.input.click=events->subscribe(YR_B_CLICK,0,provider,LocalClick,&state);
        state.input.keys=events->subscribe(YR_B_KEY,0,provider,LocalSelection,&state);
        state.input.pointer=events->subscribe(YR_B_POINTER,0,provider,LocalCharacter,&state);
        state.input.visual=events->subscribe(YR_B_DEFAULT_VISUAL,0,provider,LocalCharacter,&state);
        auto& visual=state.visuals;
        visual.draw=events->subscribe(YR_B_ANIM_DRAW,0,provider,VisualEvent,&state);
        visual.extend=events->subscribe(YR_B_EXTEND_FRAME,0,provider,VisualEvent,&state);
        visual.sprite=events->subscribe(YR_B_SPRITE,0,provider,VisualEvent,&state);
        visual.anchor=events->subscribe(YR_B_ANCHOR,0,provider,VisualEvent,&state);
        // Limbo retention is simulated even when local drawing declines.
        visual.keep=events->subscribe(YR_B_KEEP_ANIM,0,provider,VisualEvent,&state);
        state.fireOwner=events->subscribe(YR_B_FIRE_OWNER,0,provider,FireOwner,&state);
        state.sow=events->subscribe(YR_B_SOW,0,provider,SowDecision,&state);
        
        state.oreRamp=events->subscribe(YR_B_ORE_RAMP,0,provider,OreRuleDecision,&state);
        state.oreColor=events->subscribe(YR_B_ORE_COLOR,0,provider,OreRuleDecision,&state);
        state.oreThreshold=events->subscribe(YR_B_ORE_THRESHOLD,0,provider,OreThreshold,&state);
        state.delivery=events->subscribe(YR_B_DELIVERY,0,provider,DeliveryDecision,&state);
        state.parasiteExit=events->subscribe(YR_B_PARASITE_EXIT,0,provider,ReleaseDecision,&state);
        if (ops->struct_size>=offsetof(YR_BOperationsV1,target_facts)+sizeof(ops->target_facts) &&
            ops->target_facts && ops->actor) {
            state.releaseHit=events->subscribe(YR_B_HIT_RELEASE,0,provider,ReleaseDecision,&state);
            state.changeHit=events->subscribe(YR_B_HIT_CHANGE,0,provider,ReleaseDecision,&state);
        }
        if (carrier && ops->actor) {
            const auto* refs=YRpp::FindV1<YR_ReferencesV1>(registry,YR_REFERENCES_SERVICE,
                offsetof(YR_ReferencesV1,bind)+sizeof(YR_ReferencesV1::bind));
            if (state.reader && refs && refs->track && refs->track(1u<<(YR_REF_ANIM-1))==1) {
                if (refs->find) state.motionArt.refs=refs;
                if (state.delay.handle && refs->find && refs->persist && refs->bind) state.delay.refs=refs;
                state.veinPulse=events->subscribe(YR_B_CELL_PULSE_DIRECT,0,provider,VeinPulse,&state);
                state.veinDirect=state.veinPulse!=0;
                if (!state.veinDirect)
                    state.veinPulse=events->subscribe(YR_B_CELL_PULSE,0,provider,VeinPulse,&state);
            }
            if (refs && refs->find && refs->persist && refs->bind && refs->track &&
                refs->track(1u<<(YR_REF_BULLET-1))==1) {
                state.shotRetire=events->subscribe(YR_B_RETIRE,0,provider,ReturnLife,&state);
                if (state.shotRetire) state.shotBirth=events->subscribe(YR_B_CREATE,0,provider,ReturnLife,&state);
                if (state.shotBirth) state.ordnance=events->subscribe(YR_B_ORDNANCE,0,provider,ReturnShot,&state);
                if (state.ordnance) state.refs=refs;
            }
        }
        state.controlRule=events->subscribe(YR_B_CONTROL_RULE,0,provider,ControlEvent,&state);
        if (retirement && state.refs && state.refs->struct_size>=sizeof(YR_ReferencesV1) &&
            state.refs->save_house && state.refs->bind_house && state.reader) {
            state.controlChange=events->subscribe(YR_B_CONTROL_CHANGE,0,provider,ControlEvent,&state);
            if (state.controlChange) state.controlBudget=events->subscribe(YR_B_CONTROL_BUDGET,0,provider,ControlEvent,&state);
        }
        auto& projectile=state.projectiles;
        projectile.cluster=events->subscribe(YR_B_CLUSTER_RANGE,0,provider,ProjectileDecision,&state);
        projectile.beam=events->subscribe(YR_B_BEAM,0,provider,ProjectileDecision,&state);
        projectile.shrapnel=events->subscribe(YR_B_SHRAPNEL,0,provider,ProjectileDecision,&state);
        projectile.palette=events->subscribe(YR_B_PROJECTILE_PALETTE,0,provider,ProjectileDecision,&state);
        projectile.scheme=events->subscribe(YR_B_VOXEL_PALETTE,0,provider,ProjectileDecision,&state);
        projectile.gravity=events->subscribe(YR_B_GRAVITY,0,provider,ProjectileDecision,&state);
        projectile.altitude=events->subscribe(YR_B_RESOURCE,0,provider,ProjectileDecision,&state);
        projectile.home=events->subscribe(YR_B_HOME,0,provider,ProjectileDecision,&state);
        projectile.terminal=events->subscribe(YR_B_TERMINAL,0,provider,ProjectileDecision,&state);
        projectile.aim=events->subscribe(YR_B_AIM,0,provider,ProjectileDecision,&state);
        projectile.ray=events->subscribe(YR_B_RAY,0,provider,ProjectileDecision,&state);
        projectile.obstacle=events->subscribe(YR_B_OBSTACLE,0,provider,ProjectileDecision,&state);
        projectile.pitch=events->subscribe(YR_B_PITCH,0,provider,ProjectileDecision,&state);
        projectile.dispersion=events->subscribe(YR_B_DISPERSION,0,provider,ProjectileDecision,&state);
        projectile.instant=events->subscribe(YR_B_INSTANT,0,provider,ProjectileDecision,&state);
        state.pathStep=events->subscribe(YR_B_PATH,0,provider,DirectFlight,&state);
        if (state.pathStep) state.initial=events->subscribe(YR_B_INITIAL,0,provider,DirectFlight,&state);
        state.trailPaint=events->subscribe(YR_B_RENDER,0,provider,TrailEvent,&state);
        if (state.trailPaint) {
            if (state.ui && state.receipts.watching)
                state.subtitles.attach(YRpp::FindV1<YR_ControlsV1>(registry,YR_CONTROLS_SERVICE,
                    PhobosDisplay::Subtitles::Prefix));
            state.trailMotion=events->subscribe(YR_B_MOTION,0,provider,TrailEvent,&state);
        }
        if (retirement) {
            const bool harvest=state.reader && ops->actor && ops->surface &&
                ops->struct_size>=offsetof(YR_BOperationsV1,harvest_cell)+sizeof(ops->harvest_cell) && ops->harvest_cell;
            const bool animate=carrier && state.delivery && modules->persist && actions->catalog;
            if (animate || harvest)
                state.mealMotion=events->subscribe(YR_B_MOTION_PLAN,0,provider,MotionArt::Dispatch,&state);
            if (animate && state.mealMotion && state.motionArt.refs)
                state.motionArt.receipt=events->subscribe(YR_B_MOTION_RESULT,0,provider,MotionArt::Receipt,&state);
            if (state.mealMotion && harvest) {
                state.quote=events->subscribe(YR_B_HARVEST_QUOTE,0,provider,OreQuote,&state);
                if (!state.quote && !animate) {events->unsubscribe(state.mealMotion);state.mealMotion=0;}
            }
        }
        if (state.shotRetire) {
            state.trailPath=events->subscribe(YR_B_PATH_RESULT,0,provider,TrailEvent,&state);
            state.trailPlan=events->subscribe(YR_B_TRAIL_PLAN,0,provider,MotionArt::FreeStep,&state);
            if (state.trailPlan && state.motionArt.refs)
                state.trailResult=events->subscribe(YR_B_TRAIL_RESULT,0,provider,MotionArt::Receipt,&state);
        }
        if (state.trailPath && state.initial && state.refs && ops->surface &&
            ops->struct_size>=offsetof(YR_BOperationsV1,tactics)+sizeof(ops->tactics) && ops->tactics)
            state.checkFlight=events->subscribe(YR_B_FLIGHT,0,provider,DirectFlight,&state);
        if (state.checkFlight && state.shotRetire)
            projectile.lost=events->subscribe(YR_B_LOST,0,provider,ReturnLife,&state);
        // A pure aura scenario can have no watched carriers. Without the
        // permanent ID callback, only the legacy cargo paths are safe.
        if (retirement && ops->actor && ops->struct_size>=sizeof(YR_BOrderedLayersV1) &&
            ops->override_target && ops->target_facts) {
            const auto* layers=static_cast<const YR_BOrderedLayersV1*>(
                registry->find(registry->context,YR_B_OPERATIONS_SERVICE,1,sizeof(YR_BOrderedLayersV1)));
            if (layers && &layers->base==ops && layers->ordered_layer) {
                auto& t=state.taunts;
                t.writes=events->subscribe(YR_B_TARGET_WRITE,0,provider,TauntEvent,&state);
                if (t.writes) t.changes=events->subscribe(YR_B_LAYER_INDEX,0,provider,TauntEvent,&state);
                if (t.changes) t.api=layers;
                else if (t.writes) {events->unsubscribe(t.writes);t.writes=0;}
            }
        }
    }
    return true;
}
void Disconnect(State& state) noexcept {
    localMeal.clear();
    const auto remove=[&](uint64_t& handle) {
        const uint64_t id=handle;
        handle=0;
        if (id && state.events) state.events->unsubscribe(id);
    };
    local={};blink={};
    remove(state.cameoArt);state.cardCounts=nullptr;
    remove(state.ringVisibility);state.radial={};
    remove(state.rememberRadar);state.recall={};
    state.subtitles.attach(nullptr);
    remove(state.incomeReceipt);state.receipts={};
    remove(state.damageReceipt);state.damageLabels={};state.damageRevision=0;
    remove(state.notice);state.entries=nullptr;state.client={};
    state.jamClock.clear();state.jamRetire=false;
    remove(state.taunts.changes);remove(state.taunts.writes);
    state.taunts.api=nullptr;state.taunts.clear();
    remove(state.runs.result);
    remove(state.runs.prepare);
    remove(state.rotation);remove(state.mountDraw);
    remove(state.burstControl);remove(state.infantryRate);remove(state.reloadTime);
    remove(state.timer);remove(state.sequence);remove(state.recoil);remove(state.scanDelay);remove(state.initialScan);remove(state.searchScore);remove(state.followRoute);state.followSpace=nullptr;remove(state.runs.policy);
    remove(state.upgradeNode);remove(state.rebuildNode);
    remove(state.attackRange.handle);
    remove(state.secondary.handle);
    remove(state.descent.query);remove(state.descent.edge);
    state.descent.clear();state.descent.bound=state.descent.enabled=false;
    remove(state.weaponFilter.area);
    remove(state.weaponFilter.eligible);
    remove(state.guardScan.handle);
    remove(state.weaponChoice.techno);remove(state.weaponChoice.point);
    remove(state.stance.handle);state.stance.api=nullptr;
    remove(state.economy);remove(state.structure);remove(state.icons);remove(state.bar);remove(state.marker);
    state.markerDetails=false;
    remove(state.part);remove(state.shadow);remove(state.voxel);
    remove(state.pivot);remove(state.timing);remove(state.published);
    remove(state.edit);
    remove(state.layer);
    remove(state.plane);
    remove(state.special);
    remove(state.controlBudget);remove(state.controlChange);remove(state.controlRule);state.control.clear();
    state.badges.clear();state.badges.keys=nullptr;
    remove(state.animDamage.hit);remove(state.animDamage.policy);
    remove(state.badge);state.insignia.clear();
    remove(state.animAction);remove(state.buildAction);
    remove(state.missionUI.load);remove(state.missionUI.campaign);
    remove(state.lines.handle);state.lines.clear();
    remove(state.teamDelay.handle);
    remove(state.recruit.match);remove(state.recruit.check);remove(state.recruit.release);
    state.recruit.clear();state.teamReady=false;state.teams.clear();
    remove(state.repairEntry);remove(state.naturalEntry);
    remove(state.cadence.handle);
    state.cadence.refs=nullptr;
    remove(state.supers.pick);state.supers.sample=nullptr;
    remove(state.supers.pulse);
    remove(state.supers.dependency);remove(state.supers.eligible);
    state.supers.counts=nullptr;
    state.notifications.cues.clear();
    remove(state.supers.plan);remove(state.supers.next);
    remove(state.protection);remove(state.oreThreshold);remove(state.oreRamp);remove(state.oreColor);remove(state.fireOwner);remove(state.delivery);remove(state.releaseHit);remove(state.changeHit);remove(state.parasiteExit);
    remove(state.mapEffects.map);remove(state.mapEffects.shape);
    remove(state.ammoEffects.depth);remove(state.ammoEffects.field);remove(state.ammoEffects.direct);
    remove(state.extras.center);remove(state.extras.marker);remove(state.extras.ambient);remove(state.extras.death);
    remove(state.projectiles.parentFx);
    remove(state.projectiles.split);remove(state.projectiles.fragment);remove(state.projectiles.effects);
    remove(state.endpoint);remove(state.flightRules);
    remove(state.battle.cue);remove(state.battle.casualty);state.battle.reset();
    state.revenge.enabled=false;
    remove(state.hitOrders.killed);
    state.hitOrders.reset();
    remove(state.hitOrders.handler);remove(state.hitOrders.extraStage);
    remove(state.shots.damage);
    remove(state.delay.handle);
    remove(state.flh.muzzle);
    remove(state.carrierHit.seat);remove(state.carrierHit.jet);
    remove(state.intercepts.contact);
    remove(state.radiation.emit);remove(state.radiation.query);remove(state.radiation.light);
    state.radiation.refs=nullptr;state.radiation.reset();
    remove(state.postHit.loadout);remove(state.postHit.move);remove(state.postHit.result);
    state.postHit.refs=nullptr;state.postHit.reset();
    remove(state.worldBlast.world);
    remove(state.impacts.flash);remove(state.impacts.impact);
    state.impacts.reset();
    remove(state.provoke);
    remove(state.warheads.signedArmor);remove(state.warheads.temporal);remove(state.warheads.rock);
    remove(state.frenzyHit);remove(state.fallSpeed);
    auto& projectile=state.projectiles;
    remove(projectile.obstacle);remove(projectile.ray);remove(projectile.aim);remove(projectile.terminal);
    remove(projectile.instant);remove(projectile.dispersion);remove(projectile.pitch);
    remove(projectile.scheme);remove(projectile.palette);remove(projectile.shrapnel);
    remove(projectile.beam);remove(projectile.cluster);
    remove(projectile.home);remove(projectile.altitude);remove(projectile.gravity);
    remove(projectile.lost);remove(state.checkFlight);remove(state.initial);remove(state.pathStep);
    remove(state.grindResult);state.grindBook.clear();
    remove(state.grindAudio);remove(state.sow);
    remove(state.alertPreview);state.alerts={};remove(state.readyVoice);state.createdSounds.clear();state.globalVoice=state.voiceConfigured=false;
    state.grinderSounds.clear();state.soundsIndexed=false;
    remove(state.revealRadius);remove(state.sightShare);state.sight={};state.radar={};
    remove(state.veinPulse);remove(state.hitCredits);remove(state.areaView);
    auto& fx=state.effects;
    remove(fx.key);remove(fx.slot);remove(fx.disk);remove(fx.bolt);
    remove(fx.reaim);remove(fx.drift);remove(fx.attached);
    fx.session=nullptr;fx.reset();
    auto& ground=state.ground;
    remove(ground.overlay);remove(ground.cycle);remove(ground.crumble);remove(ground.fallSound);
    remove(ground.destroy);remove(ground.sound);remove(ground.minimap);ground.reset();
    state.reports.clear();
    remove(state.deathChoice);remove(state.playback);remove(state.expiry);state.deathArt={};state.wreckage={};
    remove(state.landing);remove(state.extraShadow);remove(state.animLayer);remove(state.crater);state.landings={};
    remove(state.badgePosition);state.badgeOptions={};
    remove(state.tint);remove(state.colorize);remove(state.localArt);remove(state.smudgeStamp);remove(state.lightStyle);state.lighting={};
    remove(state.sequenceRate);remove(state.turretFrame);remove(state.turretImage);state.sequences={};
    remove(state.wake);remove(state.promotion);remove(state.waterSequence);
    remove(state.sparkle);remove(state.debrisDelay);state.actors={};
    remove(state.models.moved);remove(state.models.image);remove(state.models.layers);remove(state.models.shp);state.models.reset();
    remove(state.input.click);
    remove(state.input.keys);remove(state.input.pointer);remove(state.input.visual);state.input.reset();
    remove(state.visuals.keep);remove(state.visuals.anchor);remove(state.visuals.sprite);
    remove(state.visuals.extend);remove(state.visuals.draw);state.visuals.reset();
    remove(state.quote);remove(state.motionArt.receipt);remove(state.mealMotion);
    remove(state.trailResult);remove(state.trailPlan);
    remove(state.trailPath);remove(state.trailMotion);remove(state.trailPaint);
    remove(state.ordnance);remove(state.shotBirth);remove(state.shotRetire);remove(state.pod);
    remove(state.chute);
    remove(state.art);
    remove(state.rocket);
    remove(state.draw);
    remove(state.spawn);
    remove(state.edge);
    remove(state.signals.rule);remove(state.signals.sound);
    const auto handle=state.voice;
    state.voice=0;
    if (handle && state.events) state.events->unsubscribe(handle);
    const auto ui=state.ui;
    state.ui=0;
    if (ui && state.events) state.events->unsubscribe(ui);
    const auto fall=state.fall;
    state.fall=0;
    if (fall && state.events) state.events->unsubscribe(fall);
    state={};
}
}
