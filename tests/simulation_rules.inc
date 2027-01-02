// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_a_actions_api.h"
#include "yrpp_a_sync_api.h"
#include "../src/anim_damage.h"
#include "local_events_api.h"
#include "yrpp_b_api.h"
#include "selection_art.h"
#include "../src/ai_initial.inc"
#include "../src/ai_succession.h"
#include "ini_keys.h"
#include "yrpp_a_refs_api.h"
#include "ini_keys.h"
#include "sim_save_fixture.h"

static void CheckSimulationRules(void* state,const YR_ServiceHooksV1* hooks,const YR_ExtensionApiV2& api,const PhobosHudRulesV1& hud,const YR_AttachEffectV1* attach,const YR_DisguiseViewV1* audience) {
    #include "ai_initial.inc"
    static YR_SimModuleV1 module{};
    static YR_ParameterQueryV1 query{};
    static YR_WarpQueryV1 warp{};
    static YR_ModulesV1 modules{sizeof(modules)};
    static YR_ModuleSyncV1 sync{sizeof(sync)};
    static YR_ModuleInputV1 reloadKey{};
    static YR_ModuleInputV1 repairInput{};
    static int repairSubmits{};
    static bool noRepairHud{};
    static bool plainMarkerOnly{};
    static unsigned declineLocal{},declineNotices{};
    static bool declineLighting{},minimalArt{};
    static bool acceptRepair{};
    static int queuedReload{},wroteAmmo{},explosions{},lastFlags{},reads{};
    static int reloadMutation{};
    static YR_BMagazineV1 magazine{};
    static YR_QuickActionsV1 quickTable{};
    static auto& retirement=quickTable.base;
    static YR_QuickQuoteFnV1 cashQuote{};
    static auto& extended=retirement.base;
    static YR_RetiredV1 onRetire{};
    static int registrations{};
    static auto& actions=extended.base;
    static YR_CargoWatchV1 watch{};
    static YR_AfterLogicV1 after{};
    static uint64_t (__cdecl *word)(void*){};
    static int payments{};
    static bool reject{},retire{};
    actions.struct_size=sizeof(actions);
    actions.after_logic=[](uint64_t key,YR_AfterLogicV1 cb)->int32_t {
        if (key!=module.key || !cb) return 0;
        after=cb;
        return 1;
    };
    extended.watch_cargo=[](YR_CargoWatchV1 cb)->int32_t {
        Verify(after && cb,"watch only after after_logic");
        watch=cb;
        return 1;
    };
    actions.read_seats=[](const YR_TechnoRefV1* carrier,YR_SeatInfoV1* rows,uint32_t cap,uint32_t* n)->int32_t {
        *n=1;
        if (!rows && !cap) return 1;
        if (cap!=1) return 0;
        *rows={{carrier->generation,44,55,0},6,7,4,35,1,0,0};
        return 1;
    };
    actions.transport=[](uint64_t token,const YR_TransportRequestV1* r)->int32_t {
        Verify(r && token==37 && r->member.id==55 && r->carrier.id==34 &&
            r->member.generation==r->carrier.generation && r->action==YR_CARGO_SETTLE,
            "live carrier, token and passenger at commit");
        if (reject) return 0;
        ++payments;
        if (retire) {
            YR_CargoNoticeV1 dead{sizeof(dead),YR_CARGO_RETIRED};
            dead.actor.id=r->carrier.id;
            watch(module.user,&dead);
            after(module.user,token,7);
        }
        return 1;
    };
    modules.persist=[](const YR_TechnoRefV1* ref,YR_SavedActorV1* out)->int32_t {
        *out={ref->id,ref->kind};
        return 1;
    };
    static bool looping{},p08Art{};
    static int p08DenyLocal{};
    static YR_BCallbackV1 scanInitial{},scanDelay{},scoreHook{};
    static YR_BCallbackV1 p05Fallback{};
    static YR_BCallbackV1 p05Edge{},p05Query{};
    static YR_BCallbackV1 p05Eligible{},p05Area{};
    static YR_BCallbackV1 p05Range{},p05Techno{},p05Point{},p05Guard{};
    static YR_BCallbackV1 clocks[8]{};

    static int placementCalls{};
    static YR_BCallbackV1 damageHit{},damagePolicy{};
    static YR_BCallbackV1 badgeDraw{};
    static YR_BCallbackV1 parallelLine{};
    static YR_BCallbackV1 repairEntry{},naturalEntry{},teamDelay{};
    static YR_BCallbackV1 recruitMatch{},recruitCheck{},recruitRelease{};
    static YR_BCallbackV1 swCycle{},loadSettings{},campaign{},animAction{},buildAction{};
    static YR_BCallbackV1 swPick{};
    static YR_BCallbackV1 pulseSlot{};
    static YR_BCallbackV1 swPlan{},swNext{},swEligible{},swDependency{};
    static int sinkOn=-1,squidOn=-1;
    static YR_JetTiltV1 motionTilt{};
    static int phase{},calls{},board{},sink{},tilt{},scatter=-1,trace=-1;
    static int climb=-1,descent=-1,jet=-1,predict=-1,ignore=-1,keep=-1;
    static uint32_t survivors{};
    static YR_CabinV1 cabin{};
    static YR_BCallbackV1 mapEffectsHooks[2]{};
    static YR_BCallbackV1 ammoEffectsHooks[3]{};
    static YR_BCallbackV1 extrasHooks[4]{};
    static YR_BCallbackV1 childrenHooks[4]{};
    static YR_BCallbackV1 cueHooks[2]{};
    static YR_BCallbackV1 hitOrdersHooks[2]{};
    static YR_BCallbackV1 flhHooks[1]{};
    static YR_BCallbackV1 carrierHitHooks[2]{},terrainHooks[3]{},terminalHook{},lostHook{};
    static YR_BCallbackV1 interceptsHooks[1]{};
    static YR_BCallbackV1 worldBlastHooks[1]{},radHooks[3]{};
    static YR_BCallbackV1 postHooks[3]{};
    static YR_BCallbackV1 nodePolicy{},upgradePolicy{};
    static bool noUpgrade{};
    static YR_BCallbackV1 provoke{};
    static bool enableSuppression=true;
    static YR_BCallbackV1 shotBonus{},preShot{};
    static YR_BCallbackV1 overloadHooks[2]{};
    static YR_BCallbackV1 voice{},fall{},ui{},air[52]{},projectileHooks[11]{},warheadHooks[3]{},impactHooks[2]{},oreThreshold{},oreRamp{},oreColor{},sow{};
    static YR_BCallbackV1 visual[YR_B_VISIBLE_ART+1]{};
    static int visualCount{};
    static YR_BCallbackV1 stanceQuery{};
    static YR_BCallbackV1 sightRadius{},sightShare{},createdVoice{},previewAlert{};
    static YR_BCallbackV1 grindResult{};
    static YR_BCallbackV1 mealMotion{};
    static bool refuseMeal{},refusePaint{},refuseQuote{},refuseAnimDraw{};
    static bool declineDirect{},boundDirect{};
    static YR_CrewQueryV1 crew{};
    static int countries{};
    actions.crew=[](uint64_t id,YR_CrewQueryV1 q)->int32_t {
        if (id!=module.key || !q) return 0;
        crew=q;
        return 1;
    };
    static int bindings{},indexed{};
    static int cloakFlags{},animLoads{};
    static bool weighted{};
    actions.cloak=[](const YR_CloakV1* p)->int32_t {
        cloakFlags=p->flags;
        weighted=p->enter_count==3 && p->enter[0]==1 && !p->enter[1] && p->enter[2]==1 &&
            p->exit_count==1 && !p->exit[0];
        return 1;
    };
    actions.catalog=[](int kind,int slot,char* out,uint32_t cap)->int32_t {
        if (kind==YR_TYPE_PARTICLE || kind==YR_TYPE_SYSTEM) {
            if (slot<0) return 1;
            return std::snprintf(out,cap,"%s",kind==YR_TYPE_PARTICLE ? "Gas":"Jet")>0;
        }
        if (kind==YR_CATALOG_OVERLAY) {
            if (slot<0) return 1;
            return std::snprintf(out,cap,"Wall")>0;
        }

        if (kind==YR_TYPE_TERRAIN) {
            if (slot==-1) return 3;
            if (slot==2) return std::snprintf(out,cap,"SAPLING")>0;
            return std::snprintf(out,cap,"%s",slot ? "TREE":"ROCK")>0;
        }
        if (kind==YR_TYPE_ANIM) {
            if (slot==-1) {++animLoads;return 2;}
            return std::snprintf(out,cap,"%s",slot ? "B":"A")>0;
        }

        if (kind==YR_CATALOG_TIBERIUM) {
            if (slot<0) return 3;
            return std::snprintf(out,cap,"Ore%d",slot)>0;
        }
        if (kind==YR_CATALOG_TEAM) {
            if (slot==-1) return 2;
            return std::snprintf(out,cap,"%s",slot ? "MAPTEAM":"TEAM")>0;
        }
        if (kind==YR_TYPE_BUILDING && phase==8) {
            if (slot==-1) return 2;
            return std::snprintf(out,cap,"%s",slot ? "LAB":"HQ")>0;
        }
        if (kind==YR_TYPE_SUPER) {
            if (slot==-1) return 3;
            return std::snprintf(out,cap,"%s",slot==0 ? "PROMOTE":slot==1 ? "RESET":"INVALID")>0;
        }
        if (kind==YR_TYPE_WARHEAD) {
            if (slot==-1) return phase==8 ? 11 : 2;
            if (slot>=5) {
                constexpr const char* wh[]{"ReturnOnly","ReturnWater","BothSS","BothTS","BothST","BothTT"};
                return slot<11 && std::snprintf(out,cap,"%s",wh[slot-5])>0;
            }
            if (slot>=3) return std::snprintf(out,cap,"%s",slot==3 ? "POWER" : "SELF")>0;
            if (slot==2) return std::snprintf(out,cap,"SWAP")>0;
            return std::snprintf(out,cap,"%s",slot ? "Blast":"Mark")>0;
        }
        if (kind==YR_TYPE_WEAPON) {
            if (slot==-1) return phase==8 ? 2:1;
            if (slot==1) return std::snprintf(out,cap,"SHORT")>0;
            return std::snprintf(out,cap,"Gun")>0;
        }
        if (kind==YR_TYPE_BULLET) {
            if (slot==-1) return phase==8 ? (looping ? 33:32) : 2;
            if (phase==8 && looping && slot==32) return std::snprintf(out,cap,"<none>")>0;
            if (slot>=29) return std::snprintf(out,cap,"ROUND%d",slot-29)>0;
            if (slot>=26) return std::snprintf(out,cap,"FALL%d",slot-26)>0;
            if (slot>=22) return std::snprintf(out,cap,"VPATH%d",slot-22)>0;
            if (slot>=17) return std::snprintf(out,cap,"DIRECT%d",slot-17)>0;
            if (slot>=10) return std::snprintf(out,cap,"ARC%d",slot-10)>0;
            if (slot>=8) return std::snprintf(out,cap,"%s",slot==8 ? "CUT" : "FOLLOW")>0;
            if (slot>=6) return std::snprintf(out,cap,"%s",slot==6 ? "CHASE" : "CRUISE")>0;
            if (slot>=3) return std::snprintf(out,cap,"%s",slot==3 ? "RAIN" : slot==4 ? "GLIDE" : "RISE")>0;
            return std::snprintf(out,cap,"%s",slot==2 ? "DART" : slot ? "ordinary" : "BOMB")>0;
        }
        if (kind==YR_CATALOG_SOUND) {
            if (slot<0) return 1;
            return std::snprintf(out,cap,"MILL")>0;
        }
        if (kind==YR_CATALOG_COUNTRY) {
            if (slot==-1) {++countries;return phase==7 ? -1 : 2;}
            return std::snprintf(out,cap,"%s",slot ? "BadCountry" : "House")>0;
        }
        if (slot==-1) {++indexed;return kind==0 ? 2 : 1;}
        return std::snprintf(out,cap,"%s",kind==0 ? (slot ? "E2":"E1") : kind==1 ? "T" : "J")>0;
    };
    static int defaultHit{},markHit{},blastHit{};
    actions.hit_rule=[](int index,uint32_t mode,uint32_t keep)->int32_t {
        const int code=int(mode*10+keep);
        if (index==-1) defaultHit=code;
        if (!index) markHit=code;
        if (index==1) blastHit=code;
        return 1;
    };
    actions.boarding_heal=[](int kind,int slot,uint32_t enable)->int32_t {
        Verify(kind==YR_TECHNO_INFANTRY && (slot==0 || slot==1),"ambulance target kind");
        bindings=bindings*10+(enable ? 1 : 3)+slot;
        return 1;
    };
    static YR_BEventsV1 events{sizeof(events)};
    static YR_BOrderedLayersV1 ordered{{sizeof(YR_BOperationsV1)}};
    static auto& ops=ordered.base;
    static int unsubs{};
    static int plans{};
    static int airPlans{};
    actions.spawn_slots=[](const YR_SpawnSlotsV1* p)->int32_t {
        if (p && (p->flags&YR_SPAWN_INTERCEPT_DEATH)) {
            Verify(p->struct_size==sizeof(*p) && p->initial==1 && p->delay==0 && !p->count &&
                p->flags==(YR_SPAWN_INTERCEPT_DEATH|YR_SPAWN_PROMOTE|YR_SPAWN_ATTACK_NOW|
                    YR_SPAWN_RECOVER_TURRET|YR_SPAWN_TURRET_FACING|YR_SPAWN_RECALL_GREEN|YR_SPAWN_BURST_OFFSETS),
                "missile, promotion, FLH and recall without building-only power");
            ++airPlans;
            return 1;
        }
        Verify(p && p->struct_size==sizeof(*p) && p->initial==0 && p->delay==4 &&
            p->count==3 && p->aircraft[0]==0 && p->aircraft[1]==-1 && p->aircraft[2]==0 &&
            p->flags==(YR_SPAWN_PROMOTE|YR_SPAWN_ATTACK_NOW|YR_SPAWN_POWER_LOSS|YR_SPAWN_RECALL_GREEN|YR_SPAWN_BURST_OFFSETS),
            "spawn order, native hole, initial zero and carrier flags");
        ++plans;
        return 1;
    };
    actions.cabin=[](const YR_CabinV1* p)->int32_t {cabin=*p;return 1;};
    events.subscribe=[](uint32_t stage,int32_t,uint64_t key,YR_BCallbackV1 cb,void* user)->uint64_t {
        if (((declineNotices&1) && stage==YR_B_ALERT_PREVIEW) ||
            ((declineNotices&2) && stage==YR_B_BEACON_KEY) ||
            ((declineNotices&4) && stage==YR_B_BEACON_SLOT) ||
            ((declineNotices&8) && stage==YR_B_OVERLOAD_SOUND) ||
            ((declineNotices&16) && stage==YR_B_VOICE) ||
            ((declineNotices&32) && stage==YR_B_KEY) ||
            ((declineNotices&64) && stage==YR_B_POINTER) ||
            ((declineNotices&128) && stage==YR_B_DEFAULT_VISUAL)) return 0;
        if (declineLighting && (stage==YR_B_LIGHT_STYLE || stage==YR_B_TINT)) return 0;
        if (((declineLocal&65536) && stage==YR_B_DISK_RADIUS) ||
            ((declineLocal&131072) && stage==YR_B_BOLT_STYLE) ||
            ((declineLocal&2048) && stage==YR_B_CAMPAIGN) ||
            ((declineLocal&4096) && stage==YR_B_READY_VOICE) ||
            ((declineLocal&8192) && stage==YR_B_SIGHT_SHARE) ||
            ((declineLocal&16384) && stage==YR_B_GRIND_AUDIO) ||
            ((declineLocal&32768) && stage==YR_B_AIR_DRAW) ||
            ((declineLocal&32) && stage==YR_B_CAMEO) ||
            ((declineLocal&64) && stage==YR_B_REMEMBER_RADAR) ||
            ((declineLocal&128) && stage==YR_B_RING) ||
            ((declineLocal&256) && stage==YR_B_NOTICE) ||
            ((declineLocal&512) && stage==YR_B_ART_LOCAL) ||
            ((declineLocal&1024) && stage==YR_B_COLORIZE) ||
            ((declineLocal&1) && stage==YR_B_BAR_LOCAL) ||
            ((declineLocal&2) && stage==YR_B_VISIBLE_ART) ||
            ((declineLocal&4) && stage==YR_B_BADGE) ||
            ((declineLocal&8) && stage==YR_B_RENDER) ||
            ((declineLocal&16) && (stage==YR_B_MARKER_WITH_DETAILS || stage==YR_B_MARKER))) return 0;

        if (stage==YR_B_VISIBLE_ART_LAYERED) return 0; // legacy provider fallback
        if (stage==YR_B_ANIM_HIT) {
            if (phase!=8) return 0;
            Verify(!damageHit && key==module.key && user==module.user,"F040 single credit registration");
            damageHit=cb;return 13501;
        }
        if (stage==YR_B_ANIM_POLICY) {
            if (phase!=8 || placementCalls==3) return 0;
            Verify(!damagePolicy && key==module.key && user==module.user,"F040 single policy registration");
            damagePolicy=cb;return 13502;
        }
        if (stage==YR_B_BADGE) {
            if (phase!=8) return 0;
            Verify(!badgeDraw,"single badge subscription");badgeDraw=cb;return 515;
        }
        if (stage==YR_B_PARALLEL_LINE) {
            if (phase!=8) return 0;
            parallelLine=cb;return 513;
        }
        if (stage==YR_B_ANIM_ACTION || stage==YR_B_BUILD_ACTION) {
            if (phase!=8) return 0;
            if (stage==YR_B_ANIM_ACTION) {animAction=cb;return 511;}
            buildAction=cb;return 512;
        }
        if (stage==YR_B_LOAD_SETTINGS || stage==YR_B_CAMPAIGN) {
            if (phase!=8) return 0;
            if (stage==YR_B_LOAD_SETTINGS) {loadSettings=cb;return 509;}
            campaign=cb;return 510;
        }
        if (stage==YR_B_RECRUIT_MATCH || stage==YR_B_RECRUIT_CHECK || stage==YR_B_RECRUIT) {
            if (phase!=8) return 0;
            if (stage==YR_B_RECRUIT_MATCH) {recruitMatch=cb;return 9501;}
            if (stage==YR_B_RECRUIT_CHECK) {recruitCheck=cb;return 9502;}
            recruitRelease=cb;return 9503;
        }
        if (stage==YR_B_TEAM_DELAY) {
            if (phase!=8) return 0;
            teamDelay=cb;return 508;
        }
        if (stage==YR_B_REPAIR_ENTRY || stage==YR_B_NATURAL) {
            if (phase!=8) return 0;
            if (stage==YR_B_REPAIR_ENTRY) {repairEntry=cb;return 506;}
            naturalEntry=cb;return 507;
        }
        if (stage==YR_B_SW_PICK) {
            Verify(phase==8,"air tracker prefix required");
            swPick=cb;return 517;
        }
        if (stage==YR_B_PULSE_SLOT) {
            if (phase!=8) return 0;
            pulseSlot=cb;return 516;
        }
        if (stage==YR_B_SUPER_CYCLE) {
            Verify(phase==8,"only persistent module can schedule");
            swCycle=cb;return 505;
        }
        if (stage==YR_B_SHOT_DAMAGE) {if (phase!=8) return 0;shotBonus=cb;return 8333;}
        if (stage==YR_B_PRE_FIRE) {if (phase!=8) return 0;preShot=cb;return 8334;}
        if (stage==YR_B_OVERLOAD || stage==YR_B_OVERLOAD_SOUND) {
            if (phase!=8) return 0;
            const int i=stage==YR_B_OVERLOAD ? 0:1;
            overloadHooks[i]=cb;return 8331+i;
        }
        if (stage==YR_B_ROTATION || stage==YR_B_MOUNT_DRAW) {
            if (phase!=8) return 0;
            const int n=stage==YR_B_ROTATION ? 6:7;
            clocks[n]=cb;return 8301+n;
        }
        if (stage==YR_B_BURST_CONTROL || stage==YR_B_INFANTRY_RATE || stage==YR_B_RELOAD_DURATION) {
            if (phase!=8) return 0;
            const int n=stage==YR_B_BURST_CONTROL ? 3:stage==YR_B_INFANTRY_RATE ? 4:5;
            clocks[n]=cb;return 8301+n;
        }
        if (stage==YR_B_RECOIL || stage==YR_B_SEQUENCE || stage==YR_B_WEAPON_TIME) {
            if (phase!=8) return 0;
            const int n=stage==YR_B_RECOIL ? 0 : stage==YR_B_SEQUENCE ? 1 : 2;
            clocks[n]=cb;return 8301+n;
        }
        if(stage==YR_B_DESCENT || stage==YR_B_FALL_TARGETS) {
            if(phase!=8) return 0;
            if(stage==YR_B_DESCENT) {p05Edge=cb;return 8511;}
            p05Query=cb;return 8512;
        }
        if(stage==YR_B_FALLBACK) {
            if(phase!=8) return 0;
            Verify(cb && !p05Fallback,"one fallback");
            p05Fallback=cb;return 8514;
        }
        if(stage==YR_B_AREA_POINT) {
            if(phase!=8) return 0;
            Verify(cb && !p05Area,"one area callback");
            p05Area=cb;return 8513;
        }
        if(stage==YR_B_ELIGIBLE) {
            if(phase!=8) return 0;
            Verify(cb && !p05Eligible,"one acquisition filter");
            p05Eligible=cb;return 8509;
        }
        if(stage==YR_B_GUARD_MODE) {
            if(phase!=8) return 0;
            p05Guard=cb;return 8508;
        }
        if(stage==YR_B_WEAPON || stage==YR_B_WEAPON_POINT) {
            if(phase!=8) return 0;
            if(stage==YR_B_WEAPON) {p05Techno=cb;return 8506;}
            p05Point=cb;return 8507;
        }
        if (stage==YR_B_DISTANCE) {
            if (phase!=8) return 0;
            p05Range=cb;return 8505;
        }
        if (stage==YR_B_SCAN_INITIAL || stage==YR_B_SCAN_DELAY || stage==YR_B_SEARCH) {
            if (phase!=8) return 0;
            if (stage==YR_B_SEARCH) {scoreHook=cb;return 8401;}
            if (stage==YR_B_SCAN_INITIAL) {scanInitial=cb;return 801;}
            scanDelay=cb;return 802;
        }
        if (stage==YR_B_SW_ELIGIBLE || stage==YR_B_SUPER_DEPENDENCY) {
            Verify(phase==8,"prerequisite operation must be available");
            if (stage==YR_B_SW_ELIGIBLE) {swEligible=cb;return 503;}
            swDependency=cb;return 504;
        }
        if (stage==YR_B_SW_PLAN || stage==YR_B_SUCCESSORS) {
            if (phase!=8) return 0;
            Verify(key==module.key && user==module.user,"super plan provider");
            if (stage==YR_B_SW_PLAN) {swPlan=cb;return 501;}
            swNext=cb;return 502;
        }
        if (stage==YR_B_DAMAGED || stage==YR_B_SETTLED || stage==YR_B_REMEMBER_RADAR || stage==YR_B_RING || stage==YR_B_CAMEO || stage==YR_B_SHP || stage==YR_B_UNIT_ART || stage==YR_B_SHADOW_LAYERS ||
            stage==YR_B_DEATH_ART || stage==YR_B_DEPLOY_ART || stage==YR_B_EXPIRY_FX ||
            stage==YR_B_CRATER || stage==YR_B_LAYER || stage==YR_B_EXTRA_SHADOW || stage==YR_B_DEBRIS_IMPACT ||
            stage==YR_B_BADGE_POSITION ||
            stage==YR_B_TINT || stage==YR_B_COLORIZE || stage==YR_B_ART_LOCAL || stage==YR_B_LIGHT_STYLE || stage==YR_B_MOTION_RESULT ||
            stage==YR_B_SEQUENCE_RATE || stage==YR_B_TURRET_FRAME || stage==YR_B_TURRET_IMAGE ||
            stage==YR_B_WAKE || stage==YR_B_WATER_SEQUENCE || stage==YR_B_SPARKLES ||
            stage==YR_B_RANK_EFFECT || stage==YR_B_TRAILER_DELAY ||
            stage==YR_B_NOTICE || stage==YR_B_KEY || stage==YR_B_CLICK || stage==YR_B_POINTER || stage==YR_B_DEFAULT_VISUAL ||
            stage==YR_B_OVERLAY || stage==YR_B_TERRAIN_CYCLE || stage==YR_B_CRUMBLE ||
            stage==YR_B_CRUMBLE_SOUND || stage==YR_B_BREAK_SOUND || stage==YR_B_BREAK_ANIM ||
            stage==YR_B_MINIMAP || stage==YR_B_BEACON_KEY || stage==YR_B_BEACON_SLOT || stage==YR_B_REAIM ||
            stage==YR_B_DRIFT_LIMIT || stage==YR_B_ANIM_SYSTEM || stage==YR_B_BOLT_STYLE ||
            stage==YR_B_DISK_RADIUS || stage==YR_B_ANIM_DRAW || stage==YR_B_EXTEND_FRAME || stage==YR_B_SPRITE ||
            stage==YR_B_ANCHOR || stage==YR_B_KEEP_ANIM) {
            if (phase!=8 || (refuseAnimDraw && stage==YR_B_ANIM_DRAW)) return 0;
            Verify(!visual[stage] && key==module.key && user==module.user,"visual registration");
            visual[stage]=cb;++visualCount;return 10000+stage;
        }
        if (stage==YR_B_CONTROL_RULE || stage==YR_B_CONTROL_CHANGE || stage==YR_B_CONTROL_BUDGET) {
            if (phase!=8) return 0;
            const int i=stage==YR_B_CONTROL_RULE ? 41 : stage==YR_B_CONTROL_CHANGE ? 42 : 43;
            air[i]=cb;return i+20;
        }
        if (stage==YR_B_ALERT_PREVIEW) {if (phase!=8) return 0;previewAlert=cb;return 8204;}
        if (stage==YR_B_READY_VOICE) {if (phase!=8) return 0;createdVoice=cb;return 8203;}
        if (stage==YR_B_REVEAL_RADIUS) {if (phase!=8) return 0;sightRadius=cb;return 8201;}
        if (stage==YR_B_SIGHT_SHARE) {if (phase!=8) return 0;sightShare=cb;return 8202;}
        if (stage==YR_B_CLUSTER_RANGE || stage==YR_B_BEAM || stage==YR_B_SHRAPNEL ||
            stage==YR_B_PROJECTILE_PALETTE || stage==YR_B_VOXEL_PALETTE) {
            if (phase!=8) return 0;
            const int n=stage==YR_B_CLUSTER_RANGE ? 6 : stage==YR_B_BEAM ? 7 : stage==YR_B_SHRAPNEL ? 8 :
                stage==YR_B_PROJECTILE_PALETTE ? 9 : 10;
            projectileHooks[n]=cb;return n==10 ? 419 : 400+n;
        }
        if (stage==YR_B_MAP_IMPACT) {if (phase!=8) return 0;mapEffectsHooks[0]=cb;return 430;}
        if (stage==YR_B_BLAST_SHAPE) {if (phase!=8) return 0;mapEffectsHooks[1]=cb;return 431;}
        if (stage==YR_B_BLAST_DEPTH) {if (phase!=8) return 0;ammoEffectsHooks[0]=cb;return 440;}
        if (stage==YR_B_FIELD_AMMO) {if (phase!=8) return 0;ammoEffectsHooks[1]=cb;return 441;}
        if (stage==YR_B_IMPACT_AMMO) {if (phase!=8) return 0;ammoEffectsHooks[2]=cb;return 442;}
        if (stage==YR_B_BOMB_CENTER) {if (phase!=8) return 0;extrasHooks[0]=cb;return 450;}
        if (stage==YR_B_BOMB_MARKER) {if (phase!=8 || stage==p08DenyLocal) return 0;extrasHooks[1]=cb;return 451;}
        if (stage==YR_B_AMBIENT) {if (phase!=8) return 0;extrasHooks[2]=cb;return 452;}
        if (stage==YR_B_DEATH_GATE) {if (phase!=8) return 0;extrasHooks[3]=cb;return 453;}
        if (stage==YR_B_AIRBURST_FX) {if (phase!=8) return 0;childrenHooks[3]=cb;return 463;}
        if (stage==YR_B_SPLIT_TARGETS) {if (phase!=8) return 0;childrenHooks[0]=cb;return 460;}
        if (stage==YR_B_FRAGMENT) {if (phase!=8) return 0;childrenHooks[1]=cb;return 461;}
        if (stage==YR_B_SECONDARY) {if (phase!=8) return 0;childrenHooks[2]=cb;return 462;}
        if (stage==YR_B_LOCAL_LOSS || stage==YR_B_LOCAL_CUE) {
            if (phase!=8 || stage==p08DenyLocal) return 0;
            int index=stage==YR_B_LOCAL_CUE;cueHooks[index]=cb;return 472+index;
        }
        if (stage==YR_B_KILL) {if (phase!=8) return 0;Verify(!hitOrdersHooks[1] && cb,"single kill observation");hitOrdersHooks[1]=cb;return 471;}
        if (stage==YR_B_TRIGGER_PLAN) {if (phase!=8) return 0;hitOrdersHooks[0]=cb;return 470;}
        if (stage==YR_B_MUZZLE) {if (phase!=8) return 0;flhHooks[0]=cb;return 480;}
        if (stage==YR_B_RAY || stage==YR_B_OBSTACLE || stage==YR_B_AIM) {
            if (phase!=8) return 0;
            int k=stage==YR_B_AIM ? 2 : stage==YR_B_OBSTACLE;
            Verify(!terrainHooks[k],"one terrain handler per stage");
            terrainHooks[k]=cb;return 7050+k;
        }
        if (stage==YR_B_SEAT_HIT) {if (phase!=8) return 0;carrierHitHooks[0]=cb;return 490;}
        if (stage==YR_B_JET_PROFILE) {if (phase!=8) return 0;carrierHitHooks[1]=cb;return 491;}
        if (stage==YR_B_INTERCEPT) {if (phase!=8) return 0;interceptsHooks[0]=cb;return 500;}
        if (stage==YR_B_DEATH_LOADOUT || stage==YR_B_DISPLACE || stage==YR_B_DISPLACE_RESULT) {
            if (phase!=8) return 0;
            int index=stage==YR_B_DEATH_LOADOUT ? 0:stage==YR_B_DISPLACE ? 1:2;
            Verify(!postHooks[index],"W97 one callback per post hit stage");
            postHooks[index]=cb;return 475+index;
        }
        if (stage==YR_B_FIELD_EMIT || stage==YR_B_FIELD_LEVEL || stage==YR_B_FIELD_LIGHT) {
            if (phase!=8 || stage==p08DenyLocal) return 0;
            int i=stage==YR_B_FIELD_EMIT ? 0 : stage==YR_B_FIELD_LEVEL ? 1 : 2;
            radHooks[i]=cb;return 8520+i;
        }
        if (stage==YR_B_WORLD_HIT) {if (phase!=8) return 0;Verify(!worldBlastHooks[0],"one world hit handler");worldBlastHooks[0]=cb;return 8510;}
        if (stage==YR_B_IMPACT_STYLE || stage==YR_B_FLASH) {
            if (phase!=8 || stage==p08DenyLocal) return 0;
            const int n=stage==YR_B_FLASH;
            impactHooks[n]=cb;return 420+n;
        }
        if (stage==YR_B_NODE) {
            if (phase!=8) return 0;
            Verify(!nodePolicy && cb,"unique base node policy");
            nodePolicy=cb;return 10562;
        }
        if (stage==YR_B_UPGRADE_NODE) {
            if (phase!=8 || noUpgrade) return 0;
            Verify(!upgradePolicy && cb,"unique upgrade policy");
            upgradePolicy=cb;return 10563;
        }
        if (stage==YR_B_PROVOKE) {
            if (phase!=8) return 0;
            Verify(!provoke && cb && key==module.key && user==module.user,"one provoke subscriber");
            provoke=cb;return 10561;
        }
        if (stage==YR_B_ROCK || stage==YR_B_TEMPORAL_STEP || stage==YR_B_SIGNED_ARMOR) {
            if (phase!=8) return 0;
            const int n=stage==YR_B_ROCK ? 0 : stage==YR_B_TEMPORAL_STEP ? 1 : 2;
            warheadHooks[n]=cb;return 410+n;
        }
        if (stage==YR_B_GRAVITY || stage==YR_B_RESOURCE || stage==YR_B_HOME ||
            stage==YR_B_DISPERSION || stage==YR_B_PITCH || stage==YR_B_INSTANT) {
            if (phase!=8) return 0;
            const int n=stage==YR_B_GRAVITY ? 0 : stage==YR_B_RESOURCE ? 1 : stage==YR_B_HOME ? 2 :
                stage==YR_B_DISPERSION ? 3 : stage==YR_B_PITCH ? 4 : 5;
            projectileHooks[n]=cb;return 400+n;
        }
        if (stage==YR_B_SOW) {if (phase!=8) return 0;sow=cb;return 152;}

        if (stage==YR_B_ORE_RAMP) {if (phase!=8) return 0;oreRamp=cb;return 150;}
        if (stage==YR_B_ORE_COLOR) {if (phase!=8) return 0;oreColor=cb;return 151;}
        if (stage==YR_B_ORE_THRESHOLD) {if (phase!=8) return 0;oreThreshold=cb;return 149;}
        if (stage==YR_B_AREA_VIEW) {if (phase!=8) return 0;air[51]=cb;return 71;}
        if (stage==YR_B_GRIND_RESULT) {if (phase!=8) return 0;grindResult=cb;return 154;}
        if (stage==YR_B_GRIND_AUDIO) {if (phase!=8) return 0;air[50]=cb;return 70;}
        if (stage==YR_B_CELL_PULSE_DIRECT || stage==YR_B_CELL_PULSE) {
            if (phase!=8 || (stage==YR_B_CELL_PULSE_DIRECT && declineDirect)) return 0;
            Verify(!air[49],"F026 subscribe exactly once");
            boundDirect=stage==YR_B_CELL_PULSE_DIRECT;
            air[49]=cb;return 69;
        }
        if (stage==YR_B_HIT_CREDITS) {if (phase!=8) return 0;air[48]=cb;return 68;}
        if (stage==YR_B_MOTION_PLAN) {
            if (phase!=8 || refuseMeal) return 0;
            Verify(!mealMotion,"N117 one synchronized motion listener");
            mealMotion=cb;return 8155;
        }
        if (stage==YR_B_HARVEST_QUOTE) {if (phase!=8 || refuseQuote) return 0;air[47]=cb;return 67;}
        if (stage==YR_B_ECONOMY) {if (phase!=8) return 0;air[46]=cb;return 66;}
        if (stage==YR_B_PROTECTION) {if (phase!=8) return 0;air[45]=cb;return 65;}
        if (stage==YR_B_FIRE_OWNER) {if (phase!=8) return 0;air[44]=cb;return 64;}
        if (stage==YR_B_DELIVERY) {if (phase!=8) return 0;air[40]=cb;return 60;}
        if (stage==YR_B_HIT_RELEASE || stage==YR_B_HIT_CHANGE || stage==YR_B_PARASITE_EXIT) {
            if (phase!=8) return 0;
            const int i=stage==YR_B_HIT_RELEASE ? 37 : stage==YR_B_HIT_CHANGE ? 38 : 39;
            air[i]=cb;return i+20;
        }
        if (stage==YR_B_HIT_POLICY) {if (phase!=8) return 0;air[36]=cb;return 56;}
        if (stage==YR_B_FLIGHT) {if (phase!=8) return 0;air[35]=cb;return 55;}
        if (stage==YR_B_LOST) {if (phase!=8) return 0;lostHook=cb;return 7054;}
        if (stage==YR_B_TERMINAL) {if (phase!=8) return 0;terminalHook=cb;return 7053;}
        if (stage==YR_B_INITIAL || stage==YR_B_PATH) {
            if (phase!=8) return 0;
            const int i=stage==YR_B_INITIAL ? 33 : 34;
            air[i]=cb;return i+20;
        }
        if (stage==YR_B_RENDER || stage==YR_B_MOTION || stage==YR_B_PATH_RESULT) {
            if (phase!=8) return 0;
            if (stage==YR_B_RENDER && refusePaint) return 0;
            if (stage==YR_B_PATH_RESULT && minimalArt) return 0;
            const int i=stage==YR_B_RENDER ? 30 : stage==YR_B_MOTION ? 31 : 32;
            air[i]=cb;return i+20;
        }
        if (stage==YR_B_CREATE) {air[28]=cb;return 48;}
        if (stage==YR_B_RETIRE) {air[29]=cb;return 49;}
        if (stage==YR_B_STANCE) {
            if (phase!=8) return 0;
            Verify(!stanceQuery && key==module.key && user==module.user,"single stance subscription");
            stanceQuery=cb;return 12011;
        }
        if (stage==YR_B_AUTO_STRUCTURE) {if (phase!=8) return 0;air[27]=cb;return 47;}
        if (stage==YR_B_ORDNANCE) {air[26]=cb;return 46;}
        if (stage==YR_B_BAR_LOCAL) {if (phase!=8) return 0;air[24]=cb;return 44;}
        if (stage==YR_B_VISIBLE_ART) {if (phase!=8) return 0;air[25]=cb;return 45;}
        if (stage==YR_B_TARGET_WRITE) {air[22]=cb;return 42;}
        if (stage==YR_B_LAYER_INDEX) {air[23]=cb;return 43;}
        if (stage==YR_B_ORDER_POLICY) {air[7]=cb;return 27;}
        if (stage==YR_B_AIR_RUN) {air[8]=cb;return 28;}
        if (stage==YR_B_AIR_RUN_RESULT) {air[9]=cb;return 29;}
        if (stage==YR_B_LAYER_PUBLISHED) {air[15]=cb;return 35;}
        if (stage==YR_B_TARGET_TIMING) {air[16]=cb;return 36;}
        if (stage==YR_B_PIVOT) {air[17]=cb;return 37;}
        if (stage==YR_B_VOXEL) {air[18]=cb;return 38;}
        if (stage==YR_B_SHADOW) {air[19]=cb;return 39;}
        if (stage==YR_B_MARKER_WITH_DETAILS) {
            if (plainMarkerOnly) return 0;
            if (phase!=8) return 0;
            air[21]=cb;return 41;
        }
        if (stage==YR_B_MARKER) {air[21]=cb;return 41;}
        if (stage==YR_B_PART_SHADOW) {air[20]=cb;return 40;}
        if (stage==YR_B_LAYER_INPUT) {air[14]=cb;return 34;}
        if (stage==YR_B_LAYER_CHANGE) {air[13]=cb;return 33;}
        if (stage==YR_B_DROP_PLANE) {air[10]=cb;return 30;}
        if (stage==YR_B_SPECIAL_RULE) {air[11]=cb;return 31;}
        if (stage==YR_B_UNIT_RULE) {air[12]=cb;return 32;}
        if (stage==YR_B_POD_RULE) {air[5]=cb;return 25;}
        if (stage==YR_B_CHUTE) {air[6]=cb;return 26;}
        if (stage==YR_B_ROCKET) {air[3]=cb;return 23;}
        if (stage==YR_B_ATTACHED_ART) {air[4]=cb;return 24;}
        if (stage==YR_B_AIR_EDGE || stage==YR_B_AIR_SPAWN || stage==YR_B_AIR_DRAW) {
            int i=stage==YR_B_AIR_EDGE ? 0 : stage==YR_B_AIR_SPAWN ? 1 : 2;
            air[i]=cb;
            return 20+i;
        }
        if (stage==YR_B_UI_OPTION && key==module.key && user==module.user) {
            if (noRepairHud) return 0;
            ui=cb;return 19;
        }
        if (stage==YR_B_FALL_DAMAGE && key==module.key && user==module.user) {
            if (phase==6) return 0;
            fall=cb;
            return 18;
        }
        // This legacy host intentionally lacks these optional callbacks. A
        // nonzero token would replace voice and bypass the impact-plan fallback.
        if (stage==YR_B_TRAIL_PLAN || stage==YR_B_TRAIL_RESULT ||
            stage==YR_B_EXTRA_WARHEADS || stage==YR_B_FLIGHT_RULES || stage==YR_B_FOLLOW_ROUTE ||
            stage==YR_B_LAYER_MOVED || stage==YR_B_VISUAL_ENDPOINT || stage==YR_B_SMUDGE_STAMP) return 0;
        Verify(stage==YR_B_VOICE && key==module.key && user==module.user,"local voice subscription");
        voice=cb;
        return 17;
    };
    // Count accepted subscriptions rather than freezing the optional callback
    // total. The mock's unsubscribe branches still reject duplicate removals.
    static auto subscribeMock=events.subscribe;
    static int acceptedSubscriptions{};
    events.subscribe=[](uint32_t stage,int32_t priority,uint64_t key,YR_BCallbackV1 cb,void* user)->uint64_t {
        const auto token=subscribeMock(stage,priority,key,cb,user);
        if (token) ++acceptedSubscriptions;
        return token;
    };
    events.unsubscribe=[](uint64_t handle)->int32_t {
        if (handle==12011 && stanceQuery) {stanceQuery=nullptr;return 1;}
        if (handle>=10000 && handle<=10000+YR_B_VISIBLE_ART && visual[handle-10000]) {
            visual[handle-10000]=nullptr;--visualCount;return 1;
        }
        if (handle==10562 && nodePolicy) {nodePolicy=nullptr;++unsubs;return 1;}
        if (handle==10563 && upgradePolicy) {upgradePolicy=nullptr;++unsubs;return 1;}
        if (handle==10561 && provoke) {provoke=nullptr;++unsubs;return 1;}
        if (handle==8204 && previewAlert) {previewAlert=nullptr;++unsubs;return 1;}
        if (handle==8203 && createdVoice) {createdVoice=nullptr;++unsubs;return 1;}
        if (handle==8201 && sightRadius) {sightRadius=nullptr;++unsubs;return 1;}
        if (handle==8202 && sightShare) {sightShare=nullptr;++unsubs;return 1;}
        if (handle>=430 && handle<432 && mapEffectsHooks[handle-430]) {
            mapEffectsHooks[handle-430]=nullptr;++unsubs;return 1;
        }
        if (handle>=440 && handle<443 && ammoEffectsHooks[handle-440]) {
            ammoEffectsHooks[handle-440]=nullptr;++unsubs;return 1;
        }
        if (handle>=450 && handle<454 && extrasHooks[handle-450]) {
            extrasHooks[handle-450]=nullptr;++unsubs;return 1;
        }
        if (handle>=460 && handle<464 && childrenHooks[handle-460]) {
            childrenHooks[handle-460]=nullptr;++unsubs;return 1;
        }
        if (handle>=472 && handle<474 && cueHooks[handle-472]) {
            cueHooks[handle-472]=nullptr;++unsubs;return 1;
        }
        if (handle>=470 && handle<472 && hitOrdersHooks[handle-470]) {
            hitOrdersHooks[handle-470]=nullptr;++unsubs;return 1;
        }
        if (handle>=480 && handle<481 && flhHooks[handle-480]) {
            flhHooks[handle-480]=nullptr;++unsubs;return 1;
        }
        if (handle==7054 && lostHook) {lostHook=nullptr;++unsubs;return 1;}
        if (handle==7053 && terminalHook) {terminalHook=nullptr;++unsubs;return 1;}
        if (handle>=7050 && handle<=7052 && terrainHooks[handle-7050]) {
            terrainHooks[handle-7050]=nullptr;++unsubs;return 1;
        }
        if (handle>=490 && handle<492 && carrierHitHooks[handle-490]) {
            carrierHitHooks[handle-490]=nullptr;++unsubs;return 1;
        }
        if (handle>=500 && handle<501 && interceptsHooks[handle-500]) {
            interceptsHooks[handle-500]=nullptr;++unsubs;return 1;
        }
        if (handle>=475 && handle<478 && postHooks[handle-475]) {
            postHooks[handle-475]=nullptr;++unsubs;return 1;
        }
        if (handle>=8520 && handle<=8522 && radHooks[handle-8520]) {
            radHooks[handle-8520]=nullptr;++unsubs;return 1;
        }
        if (handle==8510 && worldBlastHooks[0]) {
            worldBlastHooks[0]=nullptr;++unsubs;return 1;
        }
        if (handle>=420 && handle<422 && impactHooks[handle-420]) {
            impactHooks[handle-420]=nullptr;++unsubs;return 1;
        }
        if (handle>=410 && handle<413 && warheadHooks[handle-410]) {
            warheadHooks[handle-410]=nullptr;++unsubs;return 1;
        }
        if (handle==419 && projectileHooks[10]) {projectileHooks[10]=nullptr;++unsubs;return 1;}
        if (handle>=400 && handle<410 && projectileHooks[handle-400]) {
            projectileHooks[handle-400]=nullptr;++unsubs;return 1;
        }
        if (handle==152 && sow) {sow=nullptr;++unsubs;return 1;}
        if (handle==8155 && mealMotion) {mealMotion=nullptr;++unsubs;return 1;}
        if (handle==154 && grindResult) {grindResult=nullptr;++unsubs;return 1;}
        if (handle==150 && oreRamp) {oreRamp=nullptr;++unsubs;return 1;}
        if (handle==151 && oreColor) {oreColor=nullptr;++unsubs;return 1;}
        if (handle==149 && oreThreshold) {oreThreshold=nullptr;++unsubs;return 1;}
        if (handle>=20 && handle<=71 && air[handle-20]) {air[handle-20]=nullptr;++unsubs;return 1;}
        if (handle==8333 && shotBonus) {shotBonus=nullptr;return 1;}
        if (handle==8334 && preShot) {preShot=nullptr;return 1;}
        if (handle>=8331 && handle<=8332 && overloadHooks[handle-8331]) {overloadHooks[handle-8331]=nullptr;return 1;}
        if (handle>=8301 && handle<=8308 && clocks[handle-8301]) {clocks[handle-8301]=nullptr;return 1;}
        if(handle==8511 && p05Edge) {p05Edge=nullptr;return 1;}
        if(handle==8512 && p05Query) {p05Query=nullptr;return 1;}
        if(handle==8514 && p05Fallback) {p05Fallback=nullptr;return 1;}
        if(handle==8513 && p05Area) {p05Area=nullptr;return 1;}
        if(handle==8509 && p05Eligible) {p05Eligible=nullptr;return 1;}
        if(handle==8508 && p05Guard) {p05Guard=nullptr;return 1;}
        if(handle==8506 && p05Techno) {p05Techno=nullptr;return 1;}
        if(handle==8507 && p05Point) {p05Point=nullptr;return 1;}
        if(handle==8505 && p05Range) {p05Range=nullptr;return 1;}
        if(handle==8401 && scoreHook) {scoreHook=nullptr;return 1;}
        if (handle==801 && scanInitial) {scanInitial=nullptr;return 1;}
        if (handle==802 && scanDelay) {scanDelay=nullptr;return 1;}

        if (handle==13501 && damageHit) {damageHit=nullptr;return 1;}
        if (handle==13502 && damagePolicy) {damagePolicy=nullptr;return 1;}
        if (handle==515 && badgeDraw) {badgeDraw=nullptr;++unsubs;return 1;}
        if (handle==513 && parallelLine) {parallelLine=nullptr;++unsubs;return 1;}
        if (handle==511 && animAction) {animAction=nullptr;++unsubs;return 1;}
        if (handle==512 && buildAction) {buildAction=nullptr;++unsubs;return 1;}
        if (handle==509 && loadSettings) {loadSettings=nullptr;++unsubs;return 1;}
        if (handle==510 && campaign) {campaign=nullptr;++unsubs;return 1;}
        if (handle==9501 && recruitMatch) {recruitMatch=nullptr;++unsubs;return 1;}
        if (handle==9502 && recruitCheck) {recruitCheck=nullptr;++unsubs;return 1;}
        if (handle==9503 && recruitRelease) {recruitRelease=nullptr;++unsubs;return 1;}
        if (handle==508 && teamDelay) {teamDelay=nullptr;++unsubs;return 1;}
        if (handle==506 && repairEntry) {repairEntry=nullptr;++unsubs;return 1;}
        if (handle==507 && naturalEntry) {naturalEntry=nullptr;++unsubs;return 1;}
        if (handle==517 && swPick) {swPick=nullptr;++unsubs;return 1;}
        if (handle==516 && pulseSlot) {pulseSlot=nullptr;++unsubs;return 1;}
        if (handle==505 && swCycle) {swCycle=nullptr;++unsubs;return 1;}
        if (handle==503 && swEligible) {swEligible=nullptr;++unsubs;return 1;}
        if (handle==504 && swDependency) {swDependency=nullptr;++unsubs;return 1;}
        if (handle==501 && swPlan) {swPlan=nullptr;++unsubs;return 1;}
        if (handle==502 && swNext) {swNext=nullptr;++unsubs;return 1;}
        if (handle==19 && ui) {ui=nullptr;++unsubs;return 1;}
        if (handle==18 && fall) {fall=nullptr;++unsubs;return 1;}
        Verify(handle==17 && voice,"voice removal");
        ++unsubs;
        voice=nullptr;
        return 1;
    };
    static bool alive=true;
    static int layerState=YR_B_LIVE_LAYER,layerReads=0;
    ops.effect_layer=[](const YR_TechnoRefV1*,int index,YR_BLayerV1* out)->int32_t {
        ++layerReads;
        if (layerState<0) return 0;
        if (index==-1) {out->count=2;return 1;}
        Verify(out->struct_size==sizeof(YR_BLayerInfoV1) || out->struct_size==sizeof(YR_BLayerArmorV1) ||
            out->struct_size==sizeof(YR_BLayerIdentityV1),"extended layer projection");
        out->count=2;
        auto& info=*reinterpret_cast<YR_BLayerInfoV1*>(out);
        info.state=layerState;
        strcpy_s(info.base.name,"Aura");
        return 1;
    };
    static int mission=3,rank=2;
    static uint32_t ownerFlags=0;
    ops.actor=[](const YR_TechnoRefV1*,int slot,YR_BActorV1* out)->int32_t {
        Verify(out && out->struct_size==sizeof(*out) && slot==-1,"actor query after launch");
        out->strength=alive ? 30 : 0;
        out->mission=mission;
        return 1;
    };
    static int landingDefault=2;
    ops.asset=[](uint64_t generation,int kind,const char* name,int id)->int32_t {
        if (!name) {
            if (!generation) return -1;
            if (kind==YR_TYPE_BULLET && id>=70 && id<=101) return id-70;
            if (kind==YR_TYPE_WEAPON && (id==80 || id==81)) return id-80;
            if (kind==YR_TYPE_WARHEAD && (id>=90 && id<=94)) return id-90;
            return -1;
        }
        if (generation==19 && kind==YR_TYPE_WARHEAD && !strcmp(name,"PulseWH")) return 7;
        if (kind==YR_TYPE_BULLET && !strcmp(name,"<none>"))
            return generation==19 ? (id==-1 ? landingDefault : 2) : -1;
        if (kind==YR_TYPE_SYSTEM) return generation==19 && !strcmp(name,"Jet") ? 5 : -1;
        if (kind==YR_TYPE_ANIM) return generation==19 && !strcmp(name,"LAND") ? 12 : -1;
        if (generation==19 && kind==YR_TYPE_WEAPON && id==-1 && !strcmp(name,"P06BLADE")) return 4;
        if (kind==YR_TYPE_WEAPON && id==-1) return generation==19 && !strcmp(name,"MILLGUN") ? 0 : -1;
        Verify(kind==YR_B_VOC_TYPE && id==-1,"audio only");
        return generation==19 && !strcmp(name,"PICK") ? 47 : -1;
    };
    modules.subscribe=[](const YR_SimModuleV1* value)->int32_t {
        ++calls;
        Verify(value && value->struct_size>=sizeof(module) && value->key && value->config && value->schema &&
            value->configure && value->dispatch && value->event_mask==((sync.submit_selection ? 4u:0u)|(phase==8 && sync.submit ? 2u:0u)) &&
            (phase==8 ? (value->schema==Save24::Schema && value->state_size==Save24::Bytes &&
            value->save && value->restore && value->validate && value->clear) : !value->state_size),"module shape");
        module=*value;
        return phase!=2;
    };
    sync.enable=[](const YR_SyncOptionsV1* v)->int32_t {
        Verify(v && v->provider==module.key && v->configuration==module.config && v->wire_mask==module.event_mask &&
            bool(v->input)==bool(v->wire_mask),"sync owner");
        reloadKey=repairInput=v->input;
        if (v->wire_mask)
            std::printf("module schema=%u bytes=%u config=%016llX wire=%u\n",module.schema,module.state_size,
                static_cast<unsigned long long>(v->configuration),v->wire_mask);
        word=v->state_word;
        return phase!=3;
    };
    actions.parameters=[](uint64_t key,uint32_t mask,YR_ParameterQueryV1 fn)->int32_t {
        Verify(key==module.key && (mask&(1u<<(YR_PARAM_DIG_END_TICKS-1))) && fn,"parameter registration");
        query=fn;
        return phase!=4;
    };
    static int berthRequests{},weedTransfers{};
    static bool declineWeed{};
    actions.reserve_dock=[](uint32_t enabled)->int32_t {
        Verify(enabled==1,"reserve idle only");++berthRequests;return 1;
    };
    actions.quick_unload=[](YR_QuickReceiptV1 receipt,void* user)->int32_t {
        Verify(receipt && user==module.user,"quick binding");
        if (declineWeed) return 0;
        ++weedTransfers;return 1;
    };
    static YR_RateQueryV1 dumpRate{};
    static bool onlyDump{};
    static int rateCalls{};
    actions.rates=[](uint64_t key,uint32_t mask,YR_RateQueryV1 fn)->int32_t {
        if (phase!=8 || key!=module.key || !fn) return 0;
        ++rateCalls;
        if (mask!=(onlyDump ? YR_RATE_DUMP : YR_RATE_DUMP|YR_RATE_IDLE)) return 0;
        dumpRate=fn;return 1;
    };
    actions.warp=[](uint64_t key,YR_WarpQueryV1 fn)->int32_t {
        if (phase!=8 || key!=module.key) return 0;
        warp=fn;return 1;
    };
    static bool oldBoardKeys{},rejectDistance{};
    static int waterExit=-1,buildingEnter=-1,buildingExit=-1;
    actions.fast_board=[](int value)->int32_t {
        if (rejectDistance) return 0;
        board=value;
        return 1;
    };
    static int startHP{},fixed=-1,slave=-1,moveDisguise=-1;
    static double lowHP{},highHP{};
    static YR_TransitionQueryV1 autoChange{};
    static uint32_t changeMask{};
    static bool refuseChange{};
    actions.transitions=[](uint32_t mask,YR_TransitionQueryV1 cb,void* context)->int32_t {
        Verify(cb && mask && context==module.user,"conversion binding");
        changeMask=mask;autoChange=cb;return !refuseChange;
    };
    actions.initial_health=[](int hp,double low,double high)->int32_t {
        startHP=hp;lowHP=low;highHP=high;return 1;
    };
    static int terrainCount=-2,vehicleMask=-1;
    actions.disguises=[](int kind,int id,const int* terrain,int count)->int32_t {
        if (kind==YR_TECHNO_UNIT) {
            Verify((count<1 && !terrain) ||
                (count==3 && terrain && terrain[0]==1 && terrain[1]==0 && terrain[2]==1),"stable terrain weights");
            terrainCount=count;vehicleMask=id;
            return 1;
        }
        Verify(kind==YR_TECHNO_INFANTRY && !terrain && count==-1,"fixed disguise only");
        fixed=id;return 1;
    };
    actions.slave_release=[](uint32_t mode)->int32_t {slave=mode;return 1;};
    static YR_CrushLevelsV1 p05Crush{};
    static bool p05ShortCrush=false;
    static int p05CrushCalls=0;
    actions.crush=[](const YR_CrushV1* v)->int32_t {
        ++p05CrushCalls;
        if(!v || v->struct_size<sizeof(*v)) return 0;
        if(v->flags&YR_CRUSH_LEVELS) {
            if(p05ShortCrush || v->struct_size!=sizeof(p05Crush)) return 0;
            std::memcpy(&p05Crush,v,sizeof(p05Crush));
        } else p05Crush.motion=*v;
        return 1;
    };
    static int p05OmniCalls=0,p05OmniWeapon=-1;
    static uint32_t p05OmniFlags=0;
    actions.omni_aim=[](int weapon,uint32_t flags)->int32_t {
        ++p05OmniCalls;p05OmniWeapon=weapon;p05OmniFlags=flags;return 1;
    };
    actions.movement=[](uint32_t key,int value)->int32_t {
        if (oldBoardKeys && (key==YR_MOVE_AMPHIBIOUS_UNLOAD || key==YR_MOVE_BUILDING_ENTER ||
            key==YR_MOVE_BUILDING_EXIT)) return 0;
        if (key==YR_MOVE_AMPHIBIOUS_UNLOAD) waterExit=value;
        if (key==YR_MOVE_BUILDING_ENTER) buildingEnter=value;
        if (key==YR_MOVE_BUILDING_EXIT) buildingExit=value;
        if (key==YR_MOVE_DISGUISE_SPEED) moveDisguise=value;
        if (key==YR_MOVE_FLIGHT_CLIMB) climb=value;
        if (key==YR_MOVE_FLIGHT_DESCENT) descent=value;
        if (key==YR_MOVE_JET_SPEED_TYPE) jet=value;
        if (key==YR_MOVE_JET_PREDICT) predict=value;
        if (key==YR_MOVE_JET_IGNORE_BUILDINGS) ignore=value;
        if (key==YR_MOVE_JET_NO_STOP) keep=value;
        if (key==YR_MOVE_SINKABLE) sinkOn=value;
        if (key==YR_MOVE_SQUID_SINK) squidOn=value;
        if (key==YR_MOVE_SINK_SPEED) sink=value;
        if (key==YR_MOVE_ATTACK_SCATTER) scatter=value;
        if (key==YR_MOVE_TRACE_MISSILE) trace=value;
        return 1;
    };
    actions.survivors=[](uint32_t flags)->int32_t {survivors=flags;return 1;};
    actions.jet_tilt=[](const YR_JetTiltV1* v)->int32_t {
        motionTilt=v ? *v : YR_JetTiltV1{};
        tilt=v && v->speed==0.5f && v->rotation==1;
        return 1;
    };
    static int opened,closed,created,linked,lastMode;
    static bool rejectOpen;
    static YR_ControlsV1 captions{sizeof(captions)};
    captions.create=[](void*,const YR_ControlDescV1* d)->uint64_t {
        return d && (d->kind==YR_UI_PANEL || d->kind==YR_UI_LABEL) ? ++created : 0;
    };
    captions.open=[](void*,YR_Control,uint32_t mode)->int32_t {
        if (rejectOpen) return 0;
        ++opened;lastMode=mode;return 1;
    };
    captions.close=[](void*,YR_Control id)->int32_t {
        Verify(id!=0,"X143 no close all");
        ++closed;return 1;
    };
    captions.set_parent=[](void*,YR_Control id,YR_Control parent)->int32_t {
        ++linked;return id>parent && parent!=0;
    };
    captions.set_view=[](void*,YR_Control,const YR_ControlViewV1* d)->int32_t {
        return d && d->opacity<=100;
    };
    static YR_LocalCallbackV1 receiptLife{};
    static void* receiptContext{};
    static YR_LocalEventsV1 receiptsService{sizeof(receiptsService),nullptr,
        [](void*,uint32_t mask,YR_LocalCallbackV1 cb,void* context)->int32_t {
            if (mask!=(YR_NOTICE_SESSION|YR_NOTICE_OBJECT)) return 0;
            receiptLife=cb;receiptContext=context;return 1;
        }};
    static YR_TechnoReaderV1 reader{sizeof(reader)};
    reader.read_session=[](YR_SessionInfoV1* out)->int32_t {out->generation=19;return YR_TECHNO_OK;};
    reader.read_condition=[](const YR_TechnoRefV1*,int type,YR_ActorConditionV1* out)->int32_t {
        out->rank=rank;
        return type==19 && rank>=0 ? YR_TECHNO_OK : YR_TECHNO_EXPIRED;
    };
    reader.read_owner=[](const YR_TechnoRefV1*,YR_OwnerInfoV1* out)->int32_t {
        out->flags=ownerFlags;
        return YR_TECHNO_OK;
    };
    reader.read=[](const YR_TechnoRefV1* obj,int,YR_TechnoSnapshotV1* out)->int32_t {
        if (obj->generation!=19) return YR_TECHNO_EXPIRED;
        out->strength=10;out->type_index=obj->id;
        return YR_TECHNO_OK;
    };
    static YR_ReferencesV1 objects{sizeof(objects)};
    static bool rebound=true;
    static uint64_t shotRegistration=567;
    objects.persist=[](const YR_ObjectRefV1* key,YR_SavedObjectV1* out)->int32_t {
        if (key->registration!=shotRegistration) return 0;
        *out={YR_REF_BULLET,14,key->id};return 1;
    };
    objects.bind=[](const YR_SavedObjectV1* key,YR_ObjectRefV1* out)->int32_t {
        if (!rebound || key->ordinal!=14 || key->identity!=301) return 0;
        *out={19,shotRegistration,key->identity,key->kind};return 1;
    };
    objects.save_house=[](YR_WorldHouseV1 h,YR_SavedHouseV1* r)->int32_t {
        *r={h.slot,h.id};return h.generation==19;
    };
    objects.bind_house=[](const YR_SavedHouseV1* h,YR_WorldHouseV1* r)->int32_t {
        *r={19,h->slot,h->id};return h->id==60;
    };
    objects.track=[](uint32_t mask)->int32_t {return mask==1 || (phase==8 && mask==(1u<<(YR_REF_ANIM-1)));};
    static uint64_t trailInstance=98;
    objects.find=[](uint32_t kind,int id,YR_ObjectRefV1* out)->int32_t {
        if (kind==YR_REF_ANIM && id==2007) {*out={19,trailInstance,id,kind};return 1;}
        if (id!=301 || kind!=YR_REF_BULLET) return 0;
        *out={19,shotRegistration,id,kind};return 1;
    };
    static int houseRepairKeys;
    static bool visitingHouseKeys;
    static const YR_IniKeysV1 entries{sizeof(entries),[](void* context,uint32_t layer,const char* section,YR_EntryVisitV1 emit,void* u) {
        if (context==&houseRepairKeys && !strcmp(section,"Houses")) {
            Verify(layer==YR_INI_MAP && !visitingHouseKeys,"house section is map only");
            ++houseRepairKeys;
            visitingHouseKeys=true;
            char scratch[32]{};
            for (const auto* key:{"B","9","0","truncated","next"}) {
                std::snprintf(scratch,sizeof(scratch),"%s",key);
                emit(u,scratch);
            }
            visitingHouseKeys=false;
            return;
        }
        if (!strcmp(section,"SignalType") || !strcmp(section,"SignalPlain")) {
            emit(u,"VoiceWeapon3Attack");emit(u,"VoiceEliteWeapon1Attack");emit(u,"VoiceWeapon7Attack");
            emit(u,"VoiceWeapon1AttackBad");emit(u,"VoiceWeapon0Attack");
        }
        if (!strcmp(section,"Carrier")) {
            emit(u,"InsigniaType.Passengers2");
            emit(u,"InsigniaFrame.Weapon2.Elite");
        }
        if (!strcmp(section,"RadiationTypes") && layer==YR_INI_RULES) emit(u,"0");
        if (!strcmp(section,"InsigniaTypes")) {
            emit(u,"0");
            if(layer==YR_INI_MAP) emit(u,"1");
        }
        if (!strcmp(section,"BadgeTank") && layer==YR_INI_RULES) {
            emit(u,"InsigniaFrame.Weapon2.Elite");emit(u,"Insignia.Passengers2");
        }
        if (!strcmp(section,"VoxelAnims") && layer==YR_INI_RULES) emit(u,"0");
        if (!strcmp(section,"Sides")) {
            if (layer==YR_INI_RULES) {emit(u,"A1");emit(u,"B1");}
            if (layer==YR_INI_MAP) {emit(u,"b1");emit(u,"C1");}
        } else if (!strcmp(section,"Colors") && layer==YR_INI_RULES) {
            emit(u,"Red");emit(u,"Gold");emit(u,"Blue");
        }
    }};
    YR_ServicesV1 registry{sizeof(registry),1,nullptr,nullptr,
        [](void*,const char* name,uint32_t ver,uint32_t n)->const void* {
            if (ver!=1) return nullptr;
            if (phase==8 && !strcmp(name,YR_CONTROLS_SERVICE) && n<=sizeof(captions)) return &captions;
            if (phase==8 && !strcmp(name,YR_LOCAL_EVENTS_SERVICE) && n<=sizeof(receiptsService)) return &receiptsService;
            if (phase==8 && !minimalArt && !strcmp(name,YR_INI_KEYS_SERVICE) && n<=sizeof(entries)) return &entries;
            if (phase==8 && !strcmp(name,YR_REFERENCES_SERVICE) && n<=sizeof(objects)) return &objects;
            if (!strcmp(name,YR_TECHNO_READER_SERVICE) && n<=sizeof(reader)) return &reader;
        if (!strcmp(name,YR_B_EVENTS_SERVICE) && n<=sizeof(events)) return &events;
            if (!strcmp(name,YR_B_OPERATIONS_SERVICE) && n<=ops.struct_size) return &ops;
            if (!strcmp(name,YR_MODULES_SERVICE) && n<=sizeof(modules)) return &modules;
            if (!strcmp(name,YR_MODULE_SYNC_SERVICE) && phase && n<=sync.struct_size) return &sync;
            if (!strcmp(name,YR_ACTIONS_SERVICE) && n<=actions.struct_size) return &extended;
            return nullptr;
        }};
    for (phase=0;phase<5;++phase) {
        calls=0;
        actions.struct_size=phase==1 ? offsetof(YR_ActionsV1,jet_tilt) : sizeof(actions);
        Verify(bool(hooks->connect(state,&registry))==(phase>=3) && calls==(phase>=2),
            "module preflight, declined subscribe, sync and query failures");
        hooks->disconnect(state);
    }
    phase=6;
    sync.struct_size=offsetof(YR_ModuleSyncV1,submit_selection);
    Verify(hooks->connect(state,&registry) && !fall && !voice,"declined simulation callback");
    sync.struct_size=sizeof(sync);
    hooks->disconnect(state);
    phase=5;
    Verify(!hooks->connect(state,&registry) && query,"module activation");
    YR_SidebarConfigV2 cfg{"",nullptr,[](void*,uint32_t layer,const char* section,const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer==YR_INI_AI) {
            Verify(!strcmp(section,"TEAM") || !strcmp(section,"MAPTEAM"),"team catalog section");
            if (!strcmp(key,"SetRecruitableOnLiberate")) return 0;
            Verify(!strcmp(key,"ParaDropAircraft"),"only team IDs from AI layer");
            return std::snprintf(buf,cap,"J");
        }
        if (phase==8) {
            const char* opt=nullptr;
            if (layer==YR_INI_RULES && !strcmp(section,"General") && !strcmp(key,"ExpandTurretRotation")) opt="yes";
            if (layer==YR_INI_RULES && !strcmp(section,"AudioVisual") && !strcmp(key,"Turret.IdleRotate")) opt="yes";
            if (layer==YR_INI_RULES && !strcmp(section,"MJBSHIP")) {
                // Omit BodyOrientationSymmetric to exercise the original default.
                if (!strcmp(key,"Turret.BodyFoundation") || !strcmp(key,"Turret.BodyOrientation")) opt="yes";
                if (!strcmp(key,"Turret.BodyOrientationAngle")) opt="90";
                if (!strcmp(key,"Turret.Restriction")) opt="120";
            }
            if (layer==YR_INI_MAP && !strcmp(section,"P06BAD") && !strcmp(key,"Turret.IdleRotate")) opt="no";
            if (layer==YR_INI_RULES && !strcmp(section,"P06TYPE") && !strcmp(key,"RecountBurst")) opt="yes";
            if (layer==YR_INI_RULES && !strcmp(section,"General") && !strcmp(key,"InTransportInfantryAmmoFix")) opt="yes";
            if (layer==YR_INI_RULES && !strcmp(section,"Gun")) {
                if (!strcmp(key,"DelayedFire.Duration")) opt="3,5";
                if (!strcmp(key,"DelayedFire.Animation")) opt="LAND";
                if (!strcmp(key,"DelayedFire.AnimOffset")) opt="30,-20,70";
                if (!strcmp(key,"DelayedFire.PauseFiringSequence") || !strcmp(key,"DelayedFire.SkipInTransport") ||
                    !strcmp(key,"DelayedFire.RemoveAnimOnNoDelay")) opt="yes";
                if (!strcmp(key,"FeedbackWeapon")) opt="MILLGUN";
                if (!strcmp(key,"AddtionalDamage.GattlingValue") || !strcmp(key,"ResetGattlingValue")) opt="yes";
                if (!strcmp(key,"AddtionalDamage.GattlingValue.Mult")) opt="1.5";
            }
            if (layer==YR_INI_RULES && !strcmp(section,"MILLGUN") && !strcmp(key,"Damage")) opt="-12";
            if (layer==YR_INI_RULES && !strcmp(section,"SHORT") && !strcmp(key,"FeedbackWeapon")) opt="P06BLADE";
            if (layer==YR_INI_RULES && !strcmp(section,"P06BLADE") && !strcmp(key,"FireInTransport")) opt="no";
            if (layer==YR_INI_RULES && !strncmp(section,"P06Slot",7)) {
                if (!strcmp(key,"MultiWeapon")) opt="yes";
                if (!strcmp(key,"WeaponCount")) opt="7";
                if (!strcmp(key,"MultiWeapon.SelectCount")) opt="4";
                if (!strcmp(key,"MultiWeapon.IsSecondary")) opt="2,4";
                if (!strcmp(section,"P06SlotForce") && !strcmp(key,"ForceWeapon.Units")) opt="5";
                if (!strcmp(section,"P06SlotGat") && !strcmp(key,"IsGattling")) opt="yes";
            }
            if (layer==YR_INI_MAP && !strcmp(section,"P06Slot") && !strcmp(key,"MultiWeapon.IsSecondary")) opt="1,188";
            if (layer==YR_INI_RULES && !strcmp(section,"RevengeType")) {
                if (!strcmp(key,"RevengeWeapon")) opt="P06Blade";
                if (!strcmp(key,"RevengeWeapon.AffectsHouse")) opt="enemy";
            }
            if (layer==YR_INI_RULES && !strcmp(section,"P06Blade") && !strcmp(key,"Damage")) opt="41";
            if (layer==YR_INI_RULES && (!strcmp(section,"POWER") || !strcmp(section,"Blast") || !strcmp(section,"Mark"))) {
                if (!strcmp(key,"SuppressRevengeWeapons")) opt="yes";
                if (!strcmp(key,"SuppressRevengeWeapons.Types")) {
                    if (!strcmp(section,"Blast")) opt="other,P06BLADE";
                    if (!strcmp(section,"Mark")) opt="Other";
                }
            }
            if (layer==YR_INI_RULES && !strcmp(section,"SignalPlain")) {
                if (!strcmp(key,"WeaponCount")) opt="4";
                if (!strcmp(key,"VoiceWeapon3Attack")) opt="PICK";
            }
            if (layer==YR_INI_RULES && !strcmp(key,"Overload.DeathSound")) {
                if (!strcmp(section,"SignalSilent")) opt="<none>";
                if (!strcmp(section,"SignalUnknown")) opt="PICK"; // voice asset, absent from catalog
            }
            if (layer==YR_INI_RULES && !strcmp(section,"SignalTail")) {
                if (!strcmp(key,"Overload.Count")) opt="2";
                if (!strcmp(key,"Overload.Frames")) opt="37,4";
                if (!strcmp(key,"Overload.Damage")) opt="0,12";
            }
            if (layer==YR_INI_RULES && !strcmp(section,"SignalType")) {
                if (!strcmp(key,"MultiWeapon")) opt="yes";
                if (!strcmp(key,"WeaponCount")) opt="4";
                if (!strcmp(key,"VoiceWeapon3Attack") || !strcmp(key,"VoiceEliteWeapon1Attack") ||
                    !strcmp(key,"VoiceWeapon7Attack")) opt="PICK";
                if (!strcmp(key,"Overload.DeathSound")) opt="mill";
                if (!strcmp(key,"Overload.Count")) opt="2,1,5,9";
                if (!strcmp(key,"Overload.Frames")) opt="20,10";
                if (!strcmp(key,"Overload.Damage")) opt="0,5,9";
                if (!strcmp(key,"Overload.ParticleSys")) opt="Jet";
                if (!strcmp(key,"Overload.ParticleSysCount")) opt="0";
            }
            if (layer==YR_INI_MAP && !strcmp(section,"SignalType") && !strcmp(key,"Overload.Damage")) opt="7,bad";
            if (layer==YR_INI_RULES && !strcmp(section,"CombatDamage") && !strcmp(key,"Overload.ParticleSysCount")) opt="9";
            if (layer==YR_INI_RULES && !strcmp(section,"ReloadA")) {
                if (!strcmp(key,"CanManualReload")) opt="yes";
                if (!strcmp(key,"CanManualReload.DetonateWarhead")) opt="PulseWH";
                if (!strcmp(key,"CanManualReload.DetonateConsume")) opt="2";
            }
            if (layer==YR_INI_MAP && !strcmp(section,"ReloadB")) {
                if (!strcmp(key,"CanManualReload") || !strcmp(key,"CanManualReload.WhenFull") ||
                    !strcmp(key,"ReloadInTransport")) opt="yes";
                if (!strcmp(key,"CanManualReload.ResetROF")) opt="no";
            }
            if (!strcmp(section,"P06RIG") || !strcmp(section,"P06BAD")) {
                if (layer==YR_INI_ART) {
                    if (!strcmp(key,"Voxel") || !strcmp(key,"BarrelOverTurret")) opt="yes";
                    if (!strcmp(key,"ExtraTurretCount")) opt="2";
                    if (!strcmp(key,"ExtraBarrelCount")) opt=!strcmp(section,"P06BAD") ? "100":"1";
                    if (!strcmp(key,"TurretOffset")) opt="8,1,0";
                    if (!strcmp(key,"ExtraTurretOffset0")) opt="11,-7,8";
                    if (!strcmp(key,"ExtraTurretOffset1")) opt="-9,18,7";
                    if (!strcmp(key,"BarrelOffset")) opt="4";
                    if (!strcmp(key,"ExtraBarrelOffset0")) opt="-5";
                    if (!strcmp(key,"BurstPerTurret")) opt="2";
                }
                if (layer==YR_INI_RULES && !strcmp(key,"Speed")) opt="0";
                if (layer==YR_INI_RULES && !strcmp(key,"Turret.ExtraAngle")) opt="90";
                if (layer==YR_INI_RULES && !strcmp(key,"Turret.Restriction")) opt="45";
                if (layer==YR_INI_MAP && !strcmp(key,"TurretResponse") && !strcmp(section,"P06BAD")) opt="yes";
            }
            if (layer==YR_INI_ART && !strcmp(section,"P06ART")) {
                if (!strcmp(key,"FireUp")) opt="3";
                if (!strcmp(key,"FireUp.ResetInRetarget") || !strcmp(key,"IsAnimDelayedBurst") ||
                    !strcmp(key,"SecondaryFireSequenceLandOnly")) opt="no";
            }
            if (!strcmp(section,"P06TYPE")) {
                if (layer==YR_INI_RULES && !strcmp(key,"Image")) opt="P06ART";
                if (layer==YR_INI_RULES && !strcmp(key,"VeteranAbilities")) opt="ROF, reload, FIREPOWER";
                if (layer==YR_INI_MAP && !strcmp(key,"EliteAbilities")) opt="EMPTY_RELOAD";
                if (!strcmp(key,"VeteranReload")) opt=layer==YR_INI_RULES ? "50%":"nan";
            }
            if (!strcmp(section,"General") && layer==YR_INI_RULES && !strcmp(key,"VeteranReload")) opt="2";
            if (opt) return std::snprintf(buf,cap,"%s",opt);
        }
        if (phase==8 && layer==YR_INI_ART) {
            if (!strcmp(section,"PORTART")) {
                if (!strcmp(key,"AlternateFLH.OnTurret")) return std::snprintf(buf,cap,"no");
                if (!strcmp(key,"AlternateFLH.ApplyVehicle")) return std::snprintf(buf,cap,"yes");
                if (!strcmp(key,"AlternateFLH0")) return std::snprintf(buf,cap,"0,0,0");
                if (!strcmp(key,"AlternateFLH5")) return std::snprintf(buf,cap,"7,-9,17");
                if (!strcmp(key,"AlternateFLH6")) return std::snprintf(buf,cap,"-32768,5,32767");
                if (!strcmp(key,"AlternateFLH8")) return std::snprintf(buf,cap,"8,8,8");
                if (!strcmp(key,"PrimaryFireFLH.Burst0")) return std::snprintf(buf,cap,"1,2,3");
                if (!strcmp(key,"ElitePrimaryFireFLH.Burst0")) return std::snprintf(buf,cap,"5,-2,10");
                if (!strcmp(key,"PrimaryFireFLH.Burst1")) return std::snprintf(buf,cap,"7,-3,8");
                if (!strcmp(key,"PronePrimaryFireFLH")) return std::snprintf(buf,cap,"-6,12,2");
                if (!strcmp(key,"DeployedPrimaryFireFLH")) return std::snprintf(buf,cap,"5,0,2");
                if (!strcmp(key,"PronePrimaryFireFLH.Burst0")) return std::snprintf(buf,cap,"3,4,5");
                if (!strcmp(key,"PronePrimaryFireFLH.Burst1")) return std::snprintf(buf,cap,"7,2,bad");
            }
            if (!strcmp(section,"FLHMULTI") && !strcmp(key,"Weapon4FLH.Burst0")) return std::snprintf(buf,cap,"4,0,8");
            if (!strcmp(section,"FLHLIMIT")) {
                if (!strncmp(key,"Weapon126FLH.Burst",18)) {
                    const int index=std::atoi(key+18);
                    if (index<=4096 || index==4098) return std::snprintf(buf,cap,"13,-8,23");
                }
                if (!strcmp(key,"Weapon127FLH.Burst0")) return std::snprintf(buf,cap,"2,3,4");
                if (!strcmp(key,"EliteWeapon127FLH.Burst0")) return std::snprintf(buf,cap,"-2,-3,4");
                if (!strcmp(key,"ProneWeapon127FLH.Burst0")) return std::snprintf(buf,cap,"15,2,9");
                if (!strcmp(key,"DeployedWeapon127FLH.Burst0")) return std::snprintf(buf,cap,"27,-2,1");
                if (!strcmp(key,"EliteDeployedWeapon127FLH.Burst1")) return std::snprintf(buf,cap,"19,-7,2");
                Verify(strcmp(key,"Weapon128FLH.Burst0")!=0,"never bind the out-of-range slot");
            }
            if (!strcmp(section,"FLHZERO") && !strcmp(key,"PrimaryFireFLH.Burst0"))
                return std::snprintf(buf,cap,"93,0,0");
            if (!strcmp(section,"R0ART") && !strcmp(key,"ZAdjust")) return std::snprintf(buf,cap,"-70");
            const char* v="";
            if (!strcmp(section,"Skater") && !strcmp(key,"Sequence")) v="CustomSeq";
            if (!strcmp(section,"Skater") && !strcmp(key,"WalkFrameFirst")) v="no";
            if (!strcmp(section,"CustomSeq")) {
                if (!strcmp(key,"SecondaryProneRate")) v="0";
                if (!strcmp(key,"SecondaryProneNormalized")) v="no";
                if (!strcmp(key,"ReadyRate")) v="-1";
                if (!strcmp(key,"Idle1Normalized")) v="yes";
            }
            if (!strcmp(section,"B") && !strcmp(key,"Warhead.Detonate")) v="yes";
            if (!strcmp(section,"Skater") && !strcmp(key,"OnlyUseLandSequences")) v="yes";
            if (!strcmp(section,"A")) {
                if (!strcmp(key,"Flamer") || !strcmp(key,"Scorch")) v="yes";
                if (!strcmp(key,"SmallFireAnims")) v="B,A";
                if (!strcmp(key,"SmallFireDistances")) v="0.25,0.75";
                if (!strcmp(key,"LargeFireAnims")) v="A";
                if (!strcmp(key,"DetachedReport")) v="MILL";
                if (!strcmp(key,"Damage.DealtByInvoker") || !strcmp(key,"AltPalette.ApplyLighting")) v="yes";
                if (!strcmp(key,"Translucency.Keyframe0.Value")) v="0";
                if (!strcmp(key,"Translucency.Keyframe0.Percentage")) v="0%";
                if (!strcmp(key,"Translucency.Keyframe1.Value")) v="75";
                if (!strcmp(key,"Translucency.Keyframe1.Absolute")) v="8";
                if (!strcmp(key,"Translucency.Keyframe1.Percentage")) v="90%";
                if (!strcmp(key,"Translucency.Interpolation")) v="linear";
                if (!strcmp(key,"WakeAnim")) v="B,A";
                if (!strcmp(key,"SplashAnims")) v="B,A,B";
                if (!strcmp(key,"ExtraShadow") || !strcmp(key,"Crater.DestroyTiberium")) v="no";
                if (!strcmp(key,"Layer.UseObjectLayer") || !strcmp(key,"SplashAnims.PickRandom")) v="yes";
                if (!strcmp(key,"AttachedSystem")) v="Jet";
                if (!strcmp(key,"VisibleToObserver")) v="no";
                if (!strcmp(key,"RenderIfOutOfScreen")) v="yes";
                if (!strcmp(key,"Tiled.Interval")) v="17";
                if (!strcmp(key,"Tiled.AlignToCenter")) v="yes";
                if (!strcmp(key,"Translucency")) v="50";
                if (!strcmp(key,"Translucency.Cloaked")) v="75";
                if (!strcmp(key,"AttachedAnimPosition")) v="Ground";
                if (!strcmp(key,"XDrawOffset")) v="-11";
                if (!strcmp(key,"CustomPalette")) v="r~~~.pal";
            }
            if (!strcmp(section,"B")) {
                if (!strcmp(key,"VisibleTo")) v="team";
                if (!strcmp(key,"RestrictVisibilityIfCloaked")) v="yes";
                if (!strcmp(key,"CustomPalette")) v="../a.pal";
                if (!strcmp(key,"Tiled.Interval")) v="-1";
            }
            if (!strcmp(section,"T")) {
                if (!strcmp(key,"DefaultVisualCharacter")) v="1";
                if (!strcmp(key,"DefaultVisualCharacterToEnemy")) v="4";
                if (!strcmp(key,"LaserTrail0.Type")) v="Ribbon";
                if (!strcmp(key,"LaserTrail0.FLH")) v="1,2,3";
                if (!strcmp(key,"LaserTrail0.IsOnTurret")) v="yes";
            }
            if (!strcmp(section,"ScaledOnly") && !strcmp(key,"Voxel.Scale")) v="1.25";
            if (!strcmp(section,"Visual")) {
                if (!strcmp(key,"Voxel.Scale")) v="150%";
                if (!strcmp(key,"Voxel.Scale.Max")) v="1.25";
                if (!strcmp(key,"SHP.Scale")) v="0.625";
                if (!strcmp(key,"TurretOffset")) v="4,-7,13";
                if (!strcmp(key,"TurretShadow")) v="yes";
                if (!strcmp(key,"ShadowIndices")) v="0,2,2";
                if (!strcmp(key,"ShadowIndices.Frame")) v="-1,1,4";
            }
            if (!strcmp(section,"TreeArt") && !strcmp(key,"Palette")) v="woods";
            if (!strcmp(section,"Wall")) {
                if (!strcmp(key,"Palette")) v="rock";
                if (!strcmp(key,"PaletteRemap")) v="no";
                if (!strcmp(key,"ZAdjust")) v="-24";
            }
            if (!strcmp(section,"RefArt") && !strcmp(key,"Refinery.UseNormalActiveAnim")) v="yes";
            if (!strcmp(key,"HideIfNoOre.Threshold")) v=!strcmp(section,"A") ? "-25":"7x";
            if (!strcmp(section,"B") && !strcmp(key,"CreateUnit")) v="E1";
            if (!strcmp(section,"B") && !strcmp(key,"CreateUnit.Owner")) v="neutral";
            if (!strcmp(section,"BOMB") && !strcmp(key,"LaserTrail.Types")) v="Ribbon";
            if (!strcmp(section,"Ribbon")) {
                if (!strcmp(key,"DrawType")) v="Laser";
                if (!strcmp(key,"SegmentLength")) v="16";
                if (!strcmp(key,"IgnoreVertical")) v="yes";
                if (!strcmp(key,"Thickness")) v="1";
                if (!strcmp(key,"Color")) v="255,0,0";
                if (!strcmp(key,"FadeDuration")) v="8";
            }
            return std::snprintf(buf,cap,"%s",v);
        }
        Verify(layer==YR_INI_RULES || layer==YR_INI_MAP,"only shared simulation layers");
        if (phase==8 && !strcmp(section,"SAPLING") && layer==YR_INI_RULES &&
            (!strcmp(key,"SpawnsTiberium") || !strcmp(key,"HasDamagedFrames"))) return std::snprintf(buf,cap,"yes");
        if (phase==8 && (!strcmp(section,"TREE") || !strcmp(section,"ROCK"))) {
            const bool tree=!strcmp(section,"TREE");
            if (layer==YR_INI_MAP && !strcmp(key,"SpawnsTiberium.Type") && tree) return std::snprintf(buf,cap,"1");
            if (layer==YR_INI_RULES) {
                if (!strcmp(key,"SpawnsTiberium")) return std::snprintf(buf,cap,"yes");
                if (tree && !strcmp(key,"SpawnsTiberium.Range")) return std::snprintf(buf,cap,"2");
                if (tree && !strcmp(key,"SpawnsTiberium.GrowthStage")) return std::snprintf(buf,cap,"2,7");
                if (tree && !strcmp(key,"SpawnsTiberium.CellsPerAnim")) return std::snprintf(buf,cap,"3,2");
                if (tree && !strcmp(key,"SpawnsTiberium.Particle")) return std::snprintf(buf,cap,"gAS");
                if (tree && !strcmp(key,"HasDamagedFrames")) return std::snprintf(buf,cap,"yes");
            }
        }
        if (phase==8 && !strncmp(section,"Ore",3)) {
            const bool map=layer==YR_INI_MAP;
            const char* text="";
            if (!strcmp(key,"AllowRamps")) text=section[3]=='0' ? (map ? "yes":"no") : section[3]=='1' ? "no":"?";
            if (!strcmp(key,"MinimapColor")) text=section[3]=='0' ? (map ? "1, 254, 0":"0,0,0") :
                section[3]=='1' ? (map ? "0,-1,0":"0,0,0") : "0,0,256";
            return std::snprintf(buf,cap,"%s",text);
        }
        const char* value="";
        // Neither malformed map value may overwrite the rules-layer
        // team mask or the per-weapon explicit "none" with -1.
        if (phase==8 && layer==YR_INI_MAP) {
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"IvanIconVisibility"))
                return std::snprintf(buf,cap,"owner,bad");
            if (!strcmp(section,"Gun") && !strcmp(key,"IvanBomb.Visibility"))
                return std::snprintf(buf,cap,"enemy,bad");
        }
        // Deliberately different lists per layer. The existing world,
        // return, parasite, superweapon, debris and kill assertions below
        // require replacement, not concatenation or partial application.
        if (phase==8 && layer==YR_INI_MAP) {
            if (!strcmp(section,"POWER")) {
                if (!strcmp(key,"DetonateOnAllMapObjects.AffectsTarget")) return std::snprintf(buf,cap,"units,aircraft");
                if (!strcmp(key,"DetonateOnAllMapObjects.AffectsHouse")) return std::snprintf(buf,cap,"enemies");
            }
            if (!strcmp(section,"ReturnWater") && !strcmp(key,"ReturnWarhead.AffectsTarget"))
                return std::snprintf(buf,cap,"units,water");
            if (!strcmp(section,"SELF")) {
                if (!strcmp(key,"DetonateOnAllMapObjects.AffectTypes")) return std::snprintf(buf,cap,"t,Jet,NoTrees");
                if (!strcmp(key,"DetonateOnAllMapObjects.IgnoreTypes")) return std::snprintf(buf,cap,"t,,Jet");
                if (!strcmp(key,"DebrisMinimums")) return std::snprintf(buf,cap,"2");
                if (!strcmp(key,"DebrisMaximums")) return std::snprintf(buf,cap,"3,5");
            }
            if (!strcmp(section,"SWAP") && !strcmp(key,"LaunchSW")) return std::snprintf(buf,cap,"PROMOTE,reset");
            if (!strcmp(section,"SOME") && !strcmp(key,"SuppressKillWeapons.Types")) return std::snprintf(buf,cap,"gun");
            if (!strcmp(section,"Mark") && !strcmp(key,"Parasite.CullingTarget")) return std::snprintf(buf,cap,"units, aircraft");
        }
        if (phase==8 && p08Art) {
            const bool overlay=layer==YR_INI_MAP;
            if (!strcmp(section,"General") && !strcmp(key,"Conventional.IgnoreUnits")) value="yes";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"WarheadAnimZAdjust")) value="-41";
            if (!strcmp(section,"CombatDamage") && !strcmp(key,"SplashList")) value=overlay ? "B,A":"A,B";
            if (!strcmp(section,"Mark")) {
                if (!strcmp(key,"AnimList")) value=overlay ? "A,missing":"B";
                if (!strcmp(key,"AnimList.ScatterMax")) value="0.25";
                if (!strcmp(key,"SplashList.CreateAll")) value="yes";
                if (!strcmp(key,"SplashList.ScatterMax")) value="0.5";
                if (!strcmp(key,"SplashList.CreationInterval")) value="1";
            }
            if (!strcmp(section,"Blast")) {
                if (!strcmp(key,"Conventional.IgnoreUnits")) value="no";
                if (!strcmp(key,"AnimList")) value="B";
                if (!strcmp(key,"AnimList.ScatterMin")) value="0.0625";
                if (!strcmp(key,"SplashList")) value="missing";
                if (!strcmp(key,"SplashList.CreateAll")) value="yes";
            }
        }
        if (phase==8 && layer==YR_INI_MAP && !strcmp(section,"Mark") && !strcmp(key,"Parasite.DisableParticleSystem")) value="no";
        if (phase==8 && layer==YR_INI_RULES) {
            if (!strcmp(section,"CombatDamage") && !strcmp(key,"Parasite.DisableParticleSystem")) value="yes";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"Parasite.GrappleAnim")) value="B";
            if (!strcmp(section,"SWAP")) {
                if (!strcmp(key,"KillWeapon")) value="Gun";
                if (!strcmp(key,"KillWeapon.AffectsHouse")) value="enemies";
                if (!strcmp(key,"KillWeapon.AffectsTarget")) value="units,aircraft";
                if (!strcmp(key,"KillWeapon.OnFirer")) value="SHORT";
                if (!strcmp(key,"KillWeapon.OnFirer.AffectsTarget")) value="units";
            }
            if ((!strcmp(section,"SOME") || !strcmp(section,"ALLBLOCK")) && !strcmp(key,"SuppressKillWeapons")) value="yes";
            if (!strcmp(section,"SOME") && !strcmp(key,"SuppressKillWeapons.Types")) value="SHORT";
            if (!strcmp(section,"CombatDamage")) {
                if (!strcmp(key,"BattleAdvantage.Enabled")) value="yes";
                if (!strcmp(key,"BattleAdvantage.IntensityUpperThreshold")) value="30";
                if (!strcmp(key,"BattleAdvantage.IntensityLowerThreshold")) value="10";
                if (!strcmp(key,"BattleAdvantage.OverwhelmingDecayRate")) value="1";
                if (!strcmp(key,"BattleAdvantage.OverwhelmingUpperThreshold")) value="30";
                if (!strcmp(key,"BattleAdvantage.OverwhelmingLowerThreshold")) value="10";
            }
            if (!strcmp(section,"SOME") && !strcmp(key,"BattleAdvantage.OverwhelmingValue")) value="45";
            if (!strcmp(section,"House")) {
                if (!strcmp(key,"Music.Combat")) value="Front";
                if (!strcmp(key,"Music.Losing")) value="Retreat";
                if (!strcmp(key,"Music.Trumpet")) value="Victory";
            }
            if (looping && (!strcmp(section,"SWAP") || !strcmp(section,"Blast"))) {
                if (!strcmp(key,"DeathWeapon.Replace")) value="Gun";
                if (!strcmp(key,"DeathWeapon.Replace.Duration")) value=!strcmp(section,"SWAP") ? "5":"-1";
                if (!strcmp(key,"DeathWeapon.Replace.Owner")) value=!strcmp(section,"SWAP") ? "Invoker":"Target";
                if (!strcmp(key,"AnimList")) value="B,A";
                if (!strcmp(key,"SplashList")) value="A,B";
                if (!strcmp(key,"AnimList.CreationInterval")) value=!strcmp(section,"SWAP") ? "2":"1";
                if (!strcmp(key,"SplashList.CreationInterval")) value="3";
            }
            if (looping && !strcmp(section,"POWER")) {
                if (!strcmp(key,"KnockUp")) value="yes";
                if (!strcmp(key,"KnockUp.Range")) value="2";
                if (!strcmp(key,"KnockUp.Speed")) value="1";
            }
            if (looping && !strcmp(section,"SELF")) {
                if (!strcmp(key,"Traction")) value="yes";
                if (!strcmp(key,"Traction.Range")) value="1.5";
                if (!strcmp(key,"Traction.Speed")) value="0.5";
            }
            if (!strcmp(section,"SQD")) {
                if (!strcmp(key,"Secondary") || !strcmp(key,"EliteSecondary")) value="Tentacle";
                if (!strcmp(key,"ElitePrimary")) value="Tentacle2";
            }
            if (!strcmp(section,"P08EXTRA")) {
                if (!strcmp(key,"MultiWeapon")) value="yes";
                if (!strcmp(key,"WeaponCount")) value="4";
                if (!strcmp(key,"Weapon1") || !strcmp(key,"EliteWeapon3")) value="Tentacle";
                if (!strcmp(key,"Weapon3")) value="Sting";
                if (!strcmp(key,"EliteWeapon4")) value="Tentacle2";
            }
            if (!strcmp(section,"LEECH")) {
                if (!strcmp(key,"MultiWeapon")) value="yes";
                if (!strcmp(key,"WeaponCount")) value="1";
                if (!strcmp(key,"Weapon1")) value="Sting";
            }
            if (!strcmp(key,"Warhead")) {
                if (!strcmp(section,"Tentacle")) value="Mark";
                if (!strcmp(section,"Tentacle2")) value="SWAP";
                if (!strcmp(section,"Sting")) value="POWER";
            }
            if (!strcmp(section,"Mark")) {
                if (!strcmp(key,"Parasite")) value="yes";
                if (!strcmp(key,"Parasite.ParticleSystem")) value="Jet";
                if (!strcmp(key,"Parasite.CullingTarget")) value="infantry";
            }
            if (!strcmp(section,"SWAP")) {
                if (!strcmp(key,"Parasite")) value="yes";
                if (!strcmp(key,"Parasite.CullingTarget")) value="none";
                if (!strcmp(key,"Parasite.GrappleAnim")) value="<none>";
            }
            if (!strcmp(section,"POWER")) {
                if (!strcmp(key,"Parasite")) value="yes";
                if (!strcmp(key,"Parasite.CullingTarget")) value="all,broken";
                if (!strcmp(key,"Parasite.ParticleSystem")) value="missing";
                if (!strcmp(key,"Parasite.GrappleAnim")) value="A";
                if (!strcmp(key,"Parasite.DisableParticleSystem")) value="no";
            }
        }
        if (phase==8 && layer==YR_INI_MAP && !strcmp(section,"C1") && !strcmp(key,"IngameScore.LoseTheme")) value="End";
        if (phase==8 && layer==YR_INI_RULES) {
            if (!strcmp(section,"General")) {
                if (!strcmp(key,"FollowTargetSelf") || !strcmp(key,"ExtraTargeting")) value="yes";
                if (!strcmp(key,"PlayerGuardStationaryStray")) value="4";
                if (!strcmp(key,"DistributeTargetingFrame")) value="yes";
                if (!strcmp(key,"AINormalTargetingDelay")) value="5";
                if (!strcmp(key,"PlayerGuardAreaTargetingDelay")) value="23";
                if (!strcmp(key,"PlayerAttackMoveTargetingDelay")) value="30";
                if (!strcmp(key,"AIGuardModePursuit")) value="no";
            }
            if (!strcmp(section,"T")) {
                if (!strcmp(key,"PlayerGuardModeStray")) value="1.5";
                if (!strcmp(key,"PlayerAttackMoveTargetingDelay")) value="0";
                if (!strcmp(key,"PlayerGuardModePursuit")) value="no";
                if (!strcmp(key,"AIGuardModePursuit")) value="yes";
            }
            if (!strcmp(section,"Eng") && (!strcmp(key,"Engineer.CanAutoFire") ||
                !strcmp(key,"ExtraTargeting.Excluded"))) value="yes";
            if (!strcmp(section,"AudioVisual")) {
                if (!strcmp(key,"DrawInsignia.OnlyOnSelected")) value="yes";
                if (!strcmp(key,"DrawInsignia.UsePixelSelectionBracketDelta")) value="yes";
                if (!strcmp(key,"DrawInsignia.AdjustPos.BuildingsAnchor")) value="bottom";
                if (!strcmp(key,"VoxelLightSource")) value="1,-4,0";
                if (!strcmp(key,"IronCurtain.ExtraTintIntensity")) value="25%";
                if (!strcmp(key,"ForceShield.ExtraTintIntensity")) value="-0.5";
                if (!strcmp(key,"ColorAddUse8BitRGB")) value="yes";
            }
            if (!strcmp(section,"Blast")) {
                if (!strcmp(key,"CombatLightChance")) value="25%";
                if (!strcmp(key,"CombatLightDetailLevel")) value="2";
                if (!strcmp(key,"CLIsBlack")) value="yes";
            }
            if (!strcmp(section,"BadgeTank")) {
                if (!strcmp(key,"Insignia")) value="Badge";
                if (!strcmp(key,"InsigniaPalette.Elite")) value="ace.pal";
                if (!strcmp(key,"InsigniaFrames")) value="1,3,5";
                if (!strcmp(key,"Gunner") || !strcmp(key,"Passengers.BySize")) value="yes";
                if (!strcmp(key,"Passengers")) value="2";
                if (!strcmp(key,"Insignia.Passengers2")) value="Full";
                if (!strcmp(key,"InsigniaFrame.Weapon2.Elite")) value="9";
            }
            if (!strcmp(section,"WreckTest")) {
                if (!strcmp(key,"DebrisMinimums")) value="0,3";
                if (!strcmp(key,"DestroyAnim.Random")) value="no";
            }
            if (!strcmp(section,"Paint")) {
                if (!strcmp(key,"Tint.Color")) value="255,128,0";
                if (!strcmp(key,"Tint.Intensity")) value="0.125";
                if (!strcmp(key,"Tint.VisibleToHouses")) value="team";
            }
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"Sequence.Ready.DefaultRate")) value="7";
            if (!strcmp(section,"General") && !strcmp(key,"Wake.Grapple")) value="A";
            if (!strcmp(section,"General") && !strcmp(key,"ChronoSparkleBuildingDisplayPositions")) value="building,occupants,occupantslots";
            if (!strcmp(section,"VoxelAnims") && !strcmp(key,"0")) value="Debris1";
            if (!strcmp(section,"Debris1") && (!strcmp(key,"ExplodeOnWater") || !strcmp(key,"Warhead.Detonate"))) value="yes";
            if (!strcmp(section,"Debris1") && !strcmp(key,"Trailer.SpawnDelay")) value="6";
            if (!strcmp(section,"Skater")) {
                if (!strcmp(key,"Wake")) value="B";
                if (!strcmp(key,"MakesWake")) value="yes";
                if (!strcmp(key,"Promote.VeteranAnimation")) value="B,A,B";
            }
            if (!strcmp(section,"General") && !strcmp(key,"IgnoreCenterMinorRadarEvent")) value="yes";
            if (!strcmp(section,"General") && !strcmp(key,"SkirmishUnlimitedColors")) value="yes";
            if (!strcmp(section,"P11ORE") && !strcmp(key,"DisplayIncome")) value="yes";
            if (!strcmp(section,"SELF") && !strcmp(key,"HiddenDamageNumbers")) value="yes";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"MissingCameo")) value="empty.pcx";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"Cameo.OverlayShapes")) value="gray.shp";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"Cameo.OverlayFrames")) value="1,2,3,4";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"TimerBlinkColorScheme")) value="gOLD";
            if (!strcmp(section,"B1") && !strcmp(key,"IngameScore.WinTheme")) value="March";
            if (!strcmp(section,"General") && (!strcmp(key,"AutoRemoveEarliestBeacon") ||
                !strcmp(key,"AllowBeaconHotKeyInSinglePlayer"))) value="yes";
            if (!strcmp(section,"T") && !strcmp(key,"IgnoredByMouse.ToAlly")) value="yes";
            if (!strcmp(section,"T") && !strcmp(key,"SelectBox")) value="P11BOX";
            if (!strcmp(section,"T") && !strcmp(key,"DigitalDisplayTypes")) value="P11VAL";
            if (!strcmp(section,"P11VAL") && !strcmp(key,"InfoType")) value="Ammo";
            if (!strcmp(section,"P11BOX") && !strcmp(key,"Shape")) value="chosen.shp";
            if (!strcmp(section,"Wall") && !strcmp(key,"IgnoredByMouse")) value="yes";
            if (!strcmp(section,"General") && !strcmp(key,"AllowChatBoxInSinglePlayer")) value="yes";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"HeightShadowScaling")) value="yes";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"AirShadowBaseScale")) value="0.5";
            if (!strcmp(section,"Visual") && !strcmp(key,"Image.ConditionYellow")) value="T";
            if (!strcmp(section,"JetVisual") && !strcmp(key,"Image.ConditionRed")) value="J";
            if (!strcmp(section,"Loaded") || !strcmp(section,"BadLoad")) {
                if (!strcmp(key,"Image.Condition")) value="Storage";
                if (!strcmp(key,"Image.Thresholds")) value=!strcmp(section,"Loaded") ? "1.5,2.25":"2,2";
                if (!strcmp(key,"Image.Types")) value="T,T";
            }
            if (!strcmp(section,"TREE")) {
                if (!strcmp(key,"IsAnimated") || !strcmp(key,"HasDamagedFrames") ||
                    !strcmp(key,"HasCrumblingFrames")) value="yes";
                if (!strcmp(key,"AnimationLength")) value="3";
                if (!strcmp(key,"Image")) value="TreeArt";
                if (!strcmp(key,"DestroySound") || !strcmp(key,"CrumblingSound")) value="mill";
                if (!strcmp(key,"DestroyAnim")) value="B";
                if (!strcmp(key,"MinimapColor")) value="12,128,255";
            }
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"ConditionYellow.Terrain")) value="65%";
            if (!strcmp(section,"Gas") && !strcmp(key,"Gas.MaxDriftSpeed")) value="0";
            if (!strcmp(section,"Jet") && !strcmp(key,"AdjustTargetCoordsOnRotation")) value="no";
            if (!strcmp(section,"Gun")) {
                if (!strcmp(key,"Bolt.Arcs")) value="0";
                if (!strcmp(key,"Bolt.Duration")) value="50";
                if (!strcmp(key,"Bolt.Disable2")) value="yes";
                if (!strcmp(key,"Bolt.FollowFLH")) value="no";
                if (!strcmp(key,"DiskLaser.Radius")) value="521";
            }
            if (!strcmp(section,"General") && !strcmp(key,"KeepAnimOnLimbo")) value="yes";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"CombatAlert")) value="yes";
            if (!strcmp(section,"Mark") && !strcmp(key,"CombatAlert.Suppress")) value="no";
            if (!strcmp(section,"Blast") && !strcmp(key,"Nonprovocative")) value="yes";
            if (!strcmp(section,"POWER") && !strcmp(key,"SuppressRetaliation.AI"))
                value=enableSuppression ? "yes":"no";
            if (!strcmp(section,"Notice") && !strcmp(key,"CombatAlert.EVA")) value="EVA_Custom";
            if (!strcmp(section,"Notice") && !strcmp(key,"CombatAlert")) value="yes";
            if (!strcmp(section,"Jammer")) {
                if (!strcmp(key,"RadarJamHouses")) value="Team,Neutral";
                if (!strcmp(key,"RadarJamDelay")) value="5";
                if (!strcmp(key,"RadarJamAffect")) value="HQ,LAB";
                if (!strcmp(key,"RadarJamIgnore")) value="lab";
                if (!strcmp(key,"RadarInvisibleToHouse")) value="Owner,Allies,Neutral";
            }
            if (!strcmp(key,"RevealToAll.Radius")) {
                if (!strcmp(section,"Tower")) value="512";
                if (!strcmp(section,"Blind")) value="0";
                if (!strcmp(section,"Wide")) value="513";
            }
            if (!strcmp(key,"RevealHouses")) {
                if (!strcmp(section,"House")) value="Enemies";
                if (!strcmp(section,"AudioVisual")) value="Team";
                if (!strcmp(section,"Tower")) value="Owner";
                if (!strcmp(section,"Blind")) value="None";
                if (!strcmp(section,"Wide")) value="Neutral";
            }
            if (!strcmp(section,"CATCHER") && !strcmp(key,"Interceptor")) value="yes";
            if ((!strcmp(section,"ROUND1") || !strcmp(section,"ROUND2")) && !strcmp(key,"Interceptable")) value="yes";
            if (!strcmp(section,"ROUND0") && (!strcmp(key,"Inviso") || !strcmp(key,"SubjectToWater") ||
                !strcmp(key,"VerticalInitialFacing"))) value="yes";
            if (!strcmp(section,"ROUND1") && !strcmp(key,"VerticalInitialFacing")) value="no";
            if (!strcmp(section,"ROUND1") && !strcmp(key,"SubjectToLand")) value="yes";
            if (!strcmp(section,"ordinary") && !strcmp(key,"SubjectToWater")) value="no";
            if (!strcmp(section,"ROUND1") && !strcmp(key,"RetargetRadius")) value="-1";
            if ((!strcmp(section,"ordinary") || !strcmp(section,"DART")) && !strcmp(key,"RetargetRadius")) value="2";
            if (!strcmp(section,"ordinary") && !strcmp(key,"NoTargetLifeTime")) value="0";
            if (!strcmp(section,"ordinary") && !strcmp(key,"LifeDuration")) value="2";
            if (!strcmp(section,"ordinary") && !strcmp(key,"PeacefulVanish")) value="yes";
            if (!strcmp(section,"VPATH0") && !strcmp(key,"PeacefulVanish")) value="no";
            if (!strcmp(section,"DART") && !strcmp(key,"SubjectToLand")) value="bad";
            if (!strcmp(section,"ROUND2") && !strcmp(key,"SubjectToWater")) value="yes";
            if (!strcmp(section,"ROUND2") && !strcmp(key,"SubjectToWater.Detonate")) value="no";
            if (!strcmp(section,"ROUND2") && !strcmp(key,"Interceptable.DeleteOnIntercept")) value="yes";
            if (!strcmp(section,"ROUND2") && !strcmp(key,"Armor")) value="MissileArmor";
            if (!strcmp(section,"ROUND2") && !strcmp(key,"Interceptable.WeaponOverride")) value="MILLGUN";
            if (!strcmp(section,"SWAP") || !strcmp(section,"POWER")) {
                if (!strcmp(key,"PenetratesTransport.Level")) value="12";
                if (!strcmp(key,"PenetratesTransport.DamageAll")) value=!strcmp(section,"POWER") ? "no" : "yes";
                if (!strcmp(section,"POWER") && !strcmp(key,"PenetratesTransport.PassThrough")) value=".5";
                if (!strcmp(key,"PenetratesTransport.DamageMultiplier")) value=".5";
                if (!strcmp(section,"SWAP") && !strcmp(key,"PenetratesTransport.FatalRate")) value=".25";
            }
            if (!strcmp(section,"General") && !strcmp(key,"NotHuman.RandomDeathSequence")) value="yes";
            if (!strcmp(section,"NO_RANDOM") && !strcmp(key,"NotHuman.RandomDeathSequence")) value="no";
            if (!strcmp(section,"SWAP") && !strcmp(key,"NotHuman.DeathSequence")) value="9";
            if (!strcmp(section,"Blast") && !strcmp(key,"NotHuman.DeathSequence")) value="0";
            if (!strcmp(section,"Mark") && !strcmp(key,"NotHuman.DeathSequence")) value="3";
            if (!strcmp(section,"POWER") && !strcmp(key,"PreventCrewEscape")) value="yes";
            if (!strcmp(section,"SWAP") && !strcmp(key,"PreventPassengerEscape")) value="yes";
            if (!strcmp(section,"Blast") && !strcmp(key,"PreventOccupantEscape")) value="yes";
            if (!strcmp(section,"PROTECTED") && !strcmp(key,"PenetratesTransport.Level")) value="12";
            if (!strcmp(section,"FLHUNIT") && !strcmp(key,"Image")) value="PORTART";
            if (!strcmp(section,"FLHMULTI") && !strcmp(key,"WeaponCount")) value="4";
            if ((!strcmp(section,"FLHLIMIT") || !strcmp(section,"FLHZERO")) && !strcmp(key,"MultiWeapon")) value="yes";
            if (!strcmp(section,"FLHLIMIT") && !strcmp(key,"WeaponCount")) value="300";
            if (!strcmp(section,"FLHLIMIT") && !strcmp(key,"MultiWeapon.SelectCount")) value="1";
            if (!strcmp(section,"FLHZERO") && !strcmp(key,"WeaponCount")) value="0";
            if (!strcmp(section,"FLHMULTI") && !strcmp(key,"TurretCount")) value="1";
            if ((!strcmp(section,"ROUND1") || !strcmp(section,"ARC0") || !strcmp(section,"CHASE")) &&
                !strcmp(key,"LifeDuration")) value="5";
            if (!strcmp(section,"ROUND0")) {
                if (!strcmp(key,"AirburstWeapon")) value="Gun";
                if (!strcmp(key,"AirburstWeapon.UseFiringEffects") || !strcmp(key,"Shrapnel.UseWeaponTargeting") ||
                    !strcmp(key,"Splits.UseWeaponTargeting")) value="yes";
            }
            if (!strcmp(section,"ROUND1") || !strcmp(section,"ROUND2")) {
                if (!strcmp(key,"AirburstWeapon")) value="SHORT";
                if (!strcmp(key,"AirburstWeapon.UseFiringEffects")) value=!strcmp(section,"ROUND1") ? "yes" : "no";
            }
            if (!strcmp(section,"CombatDamage") && !strcmp(key,"IvanBombAttachToCenter")) value="yes";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"IvanIconVisibility")) value="team,neutral";
            if (!strcmp(section,"Gun") && !strcmp(key,"IvanBomb.Visibility")) value="none";
            if (!strcmp(section,"Gun") && !strcmp(key,"AmbientDamage.IgnoreTarget")) value="yes";
            if (!strcmp(section,"General") && !strcmp(key,"Explodes.KillPassengers")) value="no";
            if (!strcmp(section,"General") && !strcmp(key,"Explodes.DuringBuildup")) value="no";
            if (!strcmp(section,"CombatDamage")) {
                if (!strcmp(key,"VeinholeWarhead")) value="blast";
                if (!strcmp(key,"IronCurtain.EffectOnOrganics")) value="Invulnerable";
                if (!strcmp(key,"ForceShield.EffectOnOrganics")) value="kill";
                if (!strcmp(key,"ForceShield.KillOrganicsWarhead")) value="Blast";
                if (!strcmp(key,"AllowBerzerkOnAllies")) value="yes";
                if (!strcmp(key,"BerzerkMission")) value="Area Guard";
                if (!strcmp(key,"AutoTarget.InsignificantWhenMindControlled")) value="no";
            }
            if (!strcmp(section,"T") && !strcmp(key,"AttackMove.PursuitTarget")) value="yes";
            if (!strcmp(section,"T") && !strcmp(key,"OpenTopped.IgnoreRangefinding")) value="yes";
            if (!strcmp(section,"AudioVisual") && !strcmp(key,"RemoveMindControl.Silent")) value="yes";
            if (!strcmp(section,"T")) {
                if (!strcmp(key,"Convert.ResetMindControl") || !strcmp(key,"MultiMindControl.ReleaseVictim")) value="yes";
                if (!strcmp(key,"MindControl.IgnoreSize")) value="no";
                if (!strcmp(key,"MindControlSize")) value="3";
            }
            if (!strcmp(section,"Mark") && !strcmp(key,"MindControl.Anim")) value="B";
            if (!strcmp(section,"Blast") && !strcmp(key,"MindControl.Anim")) value="<none>";
            if (!strcmp(section,"DigArt")) {
                if (!strcmp(key,"OreGathering.Anims")) value="B,A,A";
                if (!strcmp(key,"OreGathering.Tiberiums")) value="2,0,3";
                if (!strcmp(key,"OreGathering.FramesPerDir")) value="5,15,8";
            }
            if (!strcmp(section,"Blast") && !strcmp(key,"MindControl.ThreatDelay")) value="10";
            if (!strcmp(section,"Worker") && !strcmp(key,"FiringByPassMovingCheck")) value="yes";
            if (!strcmp(section,"Gun") && !strcmp(key,"Anim.Update")) value="yes";
            if (!strcmp(section,"T") && !strcmp(key,"PsychicDetectable")) value="no";
            if (!strcmp(section,"Mark") && !strcmp(key,"PenetratesIronCurtain")) value="yes";
            if (!strcmp(section,"Mark") && !strcmp(key,"PenetratesForceShield")) value="no";
            if (!strcmp(section,"SWAP") && !strcmp(key,"PenetratesIronCurtain")) value="yes";
            if (!strcmp(section,"TankMask") || !strcmp(section,"Inherit")) {
                if (!strcmp(key,"DefaultDisguise")) value="T";
                if (!strcmp(key,"DefaultMirageDisguises")) value="Tree,ROCK,Tree";
            }
            if (!strcmp(section,"NoTrees") && !strcmp(key,"DefaultMirageDisguises")) value=",";
            if (!strcmp(section,"Undo") && !strcmp(key,"Convert.Undeploy")) value="E1";
            if (!strcmp(section,"SWAP") && (!strcmp(key,"RemoveMindControl") ||
                !strcmp(key,"RemoveMindControl.OnController"))) value="yes";
            if (!strcmp(section,"SWAP") && !strcmp(key,"RemoveMindControl.OnVictim")) value="no";
            if (!strcmp(section,"General") && !strcmp(key,"ChronoSpherePreDelay")) value="30";
            if (!strcmp(section,"T")) {
                if (!strcmp(key,"ChronoTrigger") || !strcmp(key,"KeepWarping") ||
                    !strcmp(key,"WarpInWeapon.UseDistanceAsDamage")) value="yes";
                if (!strcmp(key,"ChronoRangeMinimum")) value="512";
                if (!strcmp(key,"ChronoDelay")) value="10";
                if (!strcmp(key,"ChronoSphereDelay")) value="15";
                if (!strcmp(key,"ChronoDistanceFactor")) value="0";
                if (!strcmp(key,"ChronoMinimumDelay")) value="4";
                if (!strcmp(key,"KeepWarping.Distance")) value="8";
                if (!strcmp(key,"OpenTopped.WarpDistance")) value="6";
                if (!strcmp(key,"WarpOut")) value="A";
                if (!strcmp(key,"WarpIn")) value="B,A,B";
                if (!strcmp(key,"WarpAway")) value="B";
                if (!strcmp(key,"Chronoshift.WarpOut")) value="B";
                if (!strcmp(key,"WarpInWeapon") || !strcmp(key,"WarpOutWeapon")) value="Gun";
                if (!strcmp(key,"WarpInMinRangeWeapon")) value="SHORT";
            }
            if (!strcmp(section,"General") && (!strcmp(key,"FixRepairStepCost") ||
                !strcmp(key,"HarvesterScanAfterUnload"))) value="yes";
            if (!strcmp(key,"AIDefendBase.Ignore") && !strcmp(section,"StandDown")) value="yes";
            if (!strcmp(key,"AISellCapturedBuilding")) {
                if (!strcmp(section,"General")) value="no";
                if (!strcmp(section,"Auction")) value="yes";
            }
            if (!strcmp(section,"Grinder")) {
                if (!strcmp(key,"Grinding.AllowTypes")) value="E1,T";
                if (!strcmp(key,"Grinding.DisallowTypes")) value="T";
                if (!strcmp(key,"Grinding.Weapon")) value="MILLGUN";
                if (!strcmp(key,"Grinding.Weapon.RequiredCredits")) value="100";
                if (!strcmp(key,"Grinding.Sound")) value="Mill";
                if (!strcmp(key,"Grinding.PlayDieSound")) value="no";
            }
            if (!strcmp(section,"Organic")) {
                if (!strcmp(key,"IronCurtain.Effect")) value="Kill";
                if (!strcmp(key,"IronCurtain.KillWarhead")) value="mark";
                if (!strcmp(key,"ForceShield.Effect")) value="ignore";
            }
            if (!strcmp(section,"WeedDock")) {
                if (!strcmp(key,"Weeder")) value="yes";
                if (!strcmp(key,"HarvesterLoadRate")) value="7";
                if (!strcmp(key,"OreGathering.Anims")) value="A";
            }
            if (!strcmp(key,"Reveal")) {
                if (!strcmp(section,"Mark")) value="10";
                if (!strcmp(section,"Blast")) value="-4";
                if (!strcmp(section,"SWAP")) value="11";
            }
            if (!strcmp(key,"CreateGap")) {
                if (!strcmp(section,"Mark")) value="-3";
                if (!strcmp(section,"Blast")) value="40";
            }
            if (!strcmp(key,"TransactMoney")) {
                if (!strcmp(section,"Mark")) value="-70";
                if (!strcmp(section,"Blast")) value="90";
                if (!strcmp(section,"SWAP")) value="-2147483648";
            }
            if (!strcmp(section,"Eat") || !strcmp(section,"EatOff") || !strcmp(section,"EatEMP")) {
                if (!strcmp(key,"TiberiumEater.TransDelay")) value="0";
                if (!strcmp(key,"TiberiumEater.Cell0")) value="0, 0";
                if (!strcmp(key,"TiberiumEater.CashMultiplier")) value="0.5";
                if (!strcmp(key,"TiberiumEater.AmountPerCell")) value="3";
                if (!strcmp(section,"EatEMP") && !strcmp(key,"TiberiumEater.UnderEMP")) value="yes";
                if (!strcmp(section,"EatOff") && !strcmp(key,"TiberiumEater.Cell1")) value="1,0";
            }
            if (!strcmp(section,"General") && !strcmp(key,"Storage.TiberiumIndex")) value="0";
            if (!strcmp(section,"Ref") && !strcmp(key,"Refinery.UseStorage")) value="yes";
            if ((!strcmp(section,"Miner") || !strcmp(section,"CashOnly")) && !strcmp(key,"Harvester")) value="yes";
            if ((!strcmp(section,"Weeds") || !strcmp(section,"CashOnly")) && !strcmp(key,"HarvesterQuickUnloader")) value="yes";
            if (!strcmp(section,"Weeds") && !strcmp(key,"Weeder")) value="yes";
            if (!strcmp(section,"Ref") && !strcmp(key,"Image")) value="RefArt";
            if (!strcmp(section,"Miner2") && !strcmp(key,"HarvesterScanAfterUnload")) value="no";
            if (!strcmp(section,"Miner") || !strcmp(section,"Miner2")) {
                if (!strcmp(key,"Harvester.CanGuardArea")) value="yes";
                if (!strcmp(section,"Miner")) {
                    if (!strcmp(key,"Harvester.CanGuardArea.RequireTarget")) value="yes";
                    if (!strcmp(key,"HarvesterLoadRate")) value="4";
                    if (!strcmp(key,"HarvesterDumpRate")) value="0.0125";
                }
            }
            if (!strcmp(section,"P04Interval")) {
                if (!strcmp(key,"Ammo.AutoConvertType")) value="E2";
                if (!strcmp(key,"Ammo.AutoConvertMinimumAmount")) value="4";
                if (!strcmp(key,"Ammo.AutoConvertMaximumAmount")) value="2";
                if (!strcmp(key,"Convert.Health")) value="E2";
                if (!strcmp(key,"Convert.Health.BelowPercent")) value="50%";
            }
            if (!strcmp(section,"P04Site")) {
                if (!strcmp(key,"Ammo.AutoConvertType")) value="HQ";
                if (!strcmp(key,"Ammo.AutoConvertMaximumAmount")) value="0";
                if (!strcmp(key,"Convert.Health")) value="LAB";
                if (!strcmp(key,"Convert.Health.BelowPercent")) value="75%";
                if (!strcmp(key,"Convert.HumanToComputer")) value="HQ";
            }
            if (!strcmp(section,"Changer")) {
                if (!strcmp(key,"Ammo.AutoConvertType") || !strcmp(key,"Convert.HumanToComputer")) value="E1";
                if (!strcmp(key,"Convert.Health") || !strcmp(key,"Convert.ComputerToHuman")) value="E2";
                if (!strcmp(key,"Ammo.AutoConvertMinimumAmount")) value="1";
                if (!strcmp(key,"Ammo.AutoConvertMaximumAmount")) value="3";
                if (!strcmp(key,"Convert.Health.AbovePercent")) value="25%";
                if (!strcmp(key,"Convert.Health.BelowPercent")) value="0.6";
            }
            if (!strcmp(section,"Gun")) {
                if (!strcmp(key,"ExtraWarheads")) value="Blast,SWAP,Blast";
                if (!strcmp(key,"ExtraWarheads.DamageOverrides")) value="0,-6";
                if (!strcmp(key,"ExtraWarheads.FullDetonation")) value="yes,no";
            }
            if (!strcmp(section,"SHORT")) {
                if (!strcmp(key,"ExtraWarheads")) value="Blast";
                if (!strcmp(key,"ExtraWarheads.FullDetonation")) value="no";
                if (!strcmp(key,"ExtraWarheads.DetonationChances")) value="25%";
            }
            if (!strcmp(section,"PROMOTE") && !strcmp(key,"Detonate.Weapon")) value="Gun";
            if ((!strcmp(section,"PROMOTE") || !strcmp(section,"INVALID") || !strcmp(section,"RESET")) &&
                !strcmp(key,"Detonate.Warhead")) value="Blast";
            if (!strcmp(section,"RESET")) {
                if (!strcmp(key,"Detonate.Warhead.Full")) value="no";
                if (!strcmp(key,"Detonate.Damage")) value="-7";
                if (!strcmp(key,"Detonate.AtFirer")) value="yes";
            }
            if (!looping && !strcmp(section,"RESET")) {
                if (!strcmp(key,"SW.AITargeting")) value="AirCluster";
                if (!strcmp(key,"SW.AITargeting.AirCluster.Radius")) value="0";
                if (!strcmp(key,"EMPulse.WeaponIndex")) value="1";
                if (!strcmp(key,"SW.Next")) value="PROMOTE,Invalid";
                if (!strcmp(key,"SW.Next.RandomWeights0")) value="9,1";
                if (!strcmp(key,"SW.Next.RandomWeights")) value="1,1";
                if (!strcmp(key,"SW.Next.RandomWeights1")) value="1,0,1";
                if (!strcmp(key,"SW.Next.RollChances")) value="50%,1,0.25,1";
                if (!strcmp(key,"SW.Next.IgnoreInhibitors")) value="yes";
                if (!strcmp(key,"SW.Link")) value="PROMOTE";
                if (!strcmp(key,"SW.Link.Grant")) value="yes";
                if (!strcmp(key,"LimboDelivery.Types")) value="HQ,LAB,LAB";
                if (!strcmp(key,"LimboDelivery.IDs")) value="9,4,8";
                if (!strcmp(key,"LimboDelivery.RandomWeights")) value="1,1,1";
                if (!strcmp(key,"LimboDelivery.RollChances")) value="1,1";
            }
            if (!strcmp(section,"INVALID")) {
                if (!strcmp(key,"EMPulse.WeaponIndex")) value="127";
                if (!strcmp(key,"SW.Next")) value=looping ? "RESET,missing,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE,PROMOTE" : "RESET,missing";
                if (!strcmp(key,"SW.InitialReady")) value="yes";
                if (!strcmp(key,"LimboDelivery.Types")) value="LAB,HQ";
                if (!strcmp(key,"LimboDelivery.IDs")) value="0";
                if (!strcmp(key,"LimboDelivery.RandomWeights")) value="1,2";
                if (!strcmp(key,"SW.Link")) value="PROMOTE,INVALID";
                if (!strcmp(key,"SW.Link.Grant")) value="yes";
                if (!strcmp(key,"SW.Link.RandomWeights")) value="1,2";
            }
            if (!strcmp(section,"PROMOTE")) {
                if (!strcmp(key,"Music.Theme")) value="Target";
                if (!strcmp(key,"Music.Duration")) value="12";
                if (!strcmp(key,"Music.AffectedHouses")) value="Team";
                if (!strcmp(key,"Message.Activated.Owner")) value="TXT:Owner";
                if (!strcmp(key,"EVA.Activated.Allies")) value="Ally";
                if (!strcmp(key,"EVA.Activated.Enemies")) value="Enemy";
                if (!strcmp(key,"Message.LinkedSWAcquired")) value="TXT:Linked";
                if (!strcmp(key,"EVA.LinkedSWAcquired")) value="Linked";
                if (!strcmp(key,"SW.TechLevel")) value="4";
                if (!strcmp(key,"SW.AuxTechnos")) value="HQ,E2";
                if (!strcmp(key,"SW.NegTechnos")) value="T";
                if (!strcmp(key,"SW.AITargeting")) value="aircluster";
                if (!strcmp(key,"SW.AITargeting.AirCluster.Radius")) value="-1";
                if (!strcmp(key,"EMPulse.WeaponIndex")) value="126";
                if (!strcmp(key,"SW.Next")) value="reset,INVALID,reset";
                if (!strcmp(key,"SW.Link")) value="RESET";
                if (!strcmp(key,"SW.Link.Grant") || !strcmp(key,"SW.Link.Ready") ||
                    !strcmp(key,"SW.Link.Reset")) value="yes";
                if (!strcmp(key,"LimboDelivery.Types")) value="hq,LAB,HQ";
                if (!strcmp(key,"LimboDelivery.IDs")) value="0,7";
                if (!strcmp(key,"Convert0.To")) value="T";
                if (!strcmp(key,"Convert.To")) value="E2";
                if (!strcmp(key,"Convert.From")) value="E1";
                if (!strcmp(key,"Convert1.To")) value="E1";
                if (!strcmp(key,"Convert1.AffectedHouses")) value="all";
                if (!strcmp(key,"Convert1.AffectsHouse")) value="enemy";
                if (!strcmp(key,"Convert2.From")) value="E1";
                if (!strcmp(key,"Convert2.To")) value="E2";
                if (!strcmp(key,"Convert2.AffectsHouse")) value="neutral";
            }
            if (!strcmp(section,"RESET") && !strcmp(key,"Convert0.To")) value="E1";
            if (!strcmp(section,"INVALID") && !strcmp(key,"Convert.From")) value="unknown";
            if (!strcmp(section,"INVALID") && !strcmp(key,"Convert.To")) value="E2";
            if (!strcmp(section,"T")) {
                if (!strcmp(key,"VeteranAbilities")) value="CRITIMMUNE,CRITCHANCE";
                if (!strcmp(key,"VeteranCritChance")) value="2";
            }
            if (!strcmp(section,"Mark")) {
                if (!strcmp(key,"BuildingUndeploy")) value="yes";
                if (!strcmp(key,"Crit.Chance")) value="25%";
                if (!strcmp(key,"Crit.ExtraDamage")) value="19";
                if (!strcmp(key,"Crit.AffectsBelowPercent")) value="50%";
                if (!strcmp(key,"Crit.AffectsAbovePercent")) value="25%";
            }
            if (!strcmp(section,"CRITBLOCK") && !strcmp(key,"ImmuneToCrit")) value="yes";
            if (!strcmp(section,"ReturnOnly")) {
                if (!strcmp(key,"ReturnWarhead")) value="Blast";
                if (!strcmp(key,"ReturnWarhead.Damage")) value="18";
                if (!strcmp(key,"ReturnWarhead.Chance")) value="1";
                if (!strcmp(key,"ReturnWarhead.ApplyChancePerTarget")) value="yes";
                if (!strcmp(key,"Taunt")) value="yes";
            }
            if (!strcmp(section,"ReturnWater")) {
                if (!strcmp(key,"ReturnWarhead")) value="SWAP";
                if (!strcmp(key,"ReturnWarhead.Chance")) value="50%";
                if (!strcmp(key,"ReturnWarhead.Damage")) value="-12";
                if (!strcmp(key,"ReturnWarhead.AffectsHouse")) value="enemies";
                if (!strcmp(key,"ReturnWarhead.AffectsTarget")) value="all";
                if (!strcmp(key,"ReturnWarhead.FullDetonation")) value="no";
            }
            if (!strncmp(section,"Both",4) && std::strlen(section)==6) {
                if (!strcmp(key,"Crit.Chance")) value=".25";
                if (!strcmp(key,"Crit.ExtraDamage")) value="19";
                if (!strcmp(key,"Crit.ApplyChancePerTarget")) value=section[4]=='T' ? "yes" : "no";
                if (!strcmp(key,"ReturnWarhead")) value="SWAP";
                if (!strcmp(key,"ReturnWarhead.FullDetonation")) value="no";
                if (!strcmp(key,"ReturnWarhead.Chance")) value="50%";
                if (!strcmp(key,"ReturnWarhead.Damage")) value="-12";
                if (!strcmp(key,"ReturnWarhead.ApplyChancePerTarget")) value=section[5]=='T' ? "yes" : "no";
            }
            if (!strcmp(section,"POWER") || !strcmp(section,"SELF")) {
                if (!strcmp(key,"Crit.Chance")) value="0.5";
                if (!strcmp(key,"Crit.Warhead")) value="Blast";
                if (!strcmp(section,"POWER")) {
                    if (!strcmp(key,"Crit.ApplyChancePerTarget")) value="yes";
                    if (!strcmp(key,"Crit.ExtraDamage")) value="-6";
                    if (!strcmp(key,"Crit.Warhead.FullDetonation")) value="no";
                }
            }
            if (!strcmp(section,"Blast") && !strcmp(key,"BuildingUndeploy")) value="yes";
            if (!strcmp(section,"SWAP")) {
                if (!strcmp(key,"ForceTrack") || !strcmp(key,"IvanBomb.Detonate")) value="yes";
                if (!strcmp(key,"BuildingSell") || !strcmp(key,"BuildingSell.IgnoreUnsellable") ||
                    !strcmp(key,"BuildingUndeploy") || !strcmp(key,"Taunt")) value="yes";
                if (!strcmp(key,"LaunchSW")) value="reset";
                if (!strcmp(key,"LaunchSW.RealLaunch")) value="no";
                if (!strcmp(key,"CellSpread.Cylinder") || !strcmp(key,"AffectsUnderground")) value="yes";
                if (!strcmp(key,"Ammo")) value="2147483647";
            }
            if (!strcmp(section,"Blast")) {
                if (!strcmp(key,"Ammo")) value="-4";
                if (!strcmp(key,"ApplyPerTargetEffectsOnDetonate")) value="no";
            }
            if (!strcmp(section,"SWAP")) {
                if (!strcmp(key,"Convert0.To")) value="E2";
                if (!strcmp(key,"Convert1.From")) value="E1";
                if (!strcmp(key,"Convert1.To")) value="E1";
            }
            if (!strcmp(section,"Blast")) {
                if (!strcmp(key,"Psychedelic") || !strcmp(key,"RemoveMindControl") ||
                    !strcmp(key,"RemoveMindControl.OnController") || !strcmp(key,"RemoveDisguise") ||
                    !strcmp(key,"ChangeOwner")) value="yes";
                if (!strcmp(key,"RemoveParasite.Allow")) value="E1,E2";
                if (!strcmp(key,"RemoveParasite.Disallow")) value="E2";
            }
            if (!strcmp(section,"Mark")) {
                if (!strcmp(key,"ChangeOwner") || !strcmp(key,"ChangeOwner.SetAsMindControl") ||
                    !strcmp(key,"RemoveParasite")) value="yes";
                if (!strcmp(key,"ChangeOwner.MindControlAnim")) value="B";
            }
            if (!strcmp(section,"RAIN") || !strcmp(section,"GLIDE") || !strcmp(section,"RISE")) {
                if (!strcmp(key,"Trajectory")) value="Bombard";
                if (!strcmp(key,"Trajectory.Bombard.Height")) value="150";
                if (!strcmp(key,"Trajectory.DetonationDistance")) value="0";
                if (!strcmp(key,"Trajectory.Bombard.NoLaunch")) value=strcmp(section,"RISE") ? "yes":"no";
                if (!strcmp(key,"Trajectory.Bombard.FreeFallOnTarget")) value=!strcmp(section,"GLIDE") ? "no":"yes";
                if (!strcmp(key,"Trajectory.Bombard.FallSpeed")) value="60";
                if (!strcmp(key,"Gravity")) value="40";
                if (!strcmp(key,"Floater")) value="yes";
            }
            if (!strcmp(section,"CHASE") || !strcmp(section,"CRUISE")) {
                if (!strcmp(key,"Trajectory")) value="Missile";
                if (!strcmp(key,"Trajectory.Speed")) value="64";
                if (!strcmp(key,"Trajectory.Missile.CruiseEnable")) value=!strcmp(section,"CRUISE") ? "yes":"no";
                if (!strcmp(key,"Trajectory.Missile.LaunchSpeed")) value="40";
                if (!strcmp(key,"Trajectory.Missile.SuicideAboveRange")) value="0.5";
                if (!strcmp(key,"Trajectory.Missile.TurningSpeed")) value="90";
                if (!strcmp(key,"Trajectory.DetonationDistance")) value="0";
                if (!strcmp(key,"Gravity")) value="0";
            }
            if (!strcmp(section,"CUT") || !strcmp(section,"FOLLOW")) {
                if (!strcmp(key,"Trajectory")) value=!strcmp(section,"CUT") ? "Engrave" : "Tracing";
                if (!strcmp(key,"Trajectory.Speed")) value="100";
                if (!strcmp(key,"SubjectToCliffs")) value="yes";
                if (!strcmp(key,"Trajectory.Tracing.ChasableDistance")) value="0.5";
                if (!strcmp(key,"LifeDuration") && !strcmp(section,"FOLLOW")) value="4";
                if (!strcmp(key,"PeacefulVanish") && !strcmp(section,"FOLLOW")) value="yes";
            }
            if (!strncmp(section,"ARC",3) && section[3]>='0' && section[3]<='6') {
                static const char* modes[]{"Speed","Height","Angle","SpeedAndHeight","HeightAndAngle","SpeedAndAngle","Speed"};
                if (!strcmp(key,"Trajectory")) value="Parabola";
                if (!strcmp(key,"Trajectory.Parabola.OpenFireMode")) value=modes[section[3]-'0'];
                if (!strcmp(key,"Trajectory.Parabola.ThrowHeight")) value="200";
                if (!strcmp(key,"Trajectory.Parabola.LaunchAngle")) value="45";
                if (!strcmp(key,"Trajectory.Parabola.BounceTimes") && section[3]=='6') value="1";
                if (!strcmp(key,"Trajectory.Parabola.DetonationAngle") && section[3]=='1') value="0";
                if (!strcmp(key,"Gravity")) value="4";
            }
            if (!strcmp(section,"General") && !strcmp(key,"InvisoLatencyFix")) value="yes";
            if (!strcmp(section,"General") && !strcmp(key,"ApplyModifiersOnNegativeDamage")) value="yes";
            if (!strcmp(section,"SWAP") && !strcmp(key,"ApplyModifiersOnNegativeDamage")) value="no";
            if (!strcmp(section,"SWAP") && !strcmp(key,"DamageEnemiesMultiplier")) value="0";
            if (!strcmp(section,"SELF") && !strcmp(key,"AffectsInvokerOnly")) value="yes";
            if (!strcmp(section,"SELF")) {
                if (!strcmp(key,"AnimList.CreateAll") || !strcmp(key,"ShakeIsLocal") ||
                    !strcmp(key,"Debris.Conventional") || !strcmp(key,"CreateAnimsOnZeroDamage")) value="yes";
                if (!strcmp(key,"DetonateOnAllMapObjects")) value="yes";
                if (!strcmp(key,"DetonateOnAllMapObjects.AffectsTarget")) value="units,aircraft";
                if (!strcmp(key,"DetonateOnAllMapObjects.AffectsHouse")) value="all";
                if (!strcmp(key,"DetonateOnAllMapObjects.AffectTypes")) value="Jet,t";
                if (!strcmp(key,"DetonateOnAllMapObjects.IgnoreTypes")) value="notrees";
                if (!strcmp(key,"DetonateOnAllMapObjects.Full")) value="no";
                if (!strcmp(key,"AnimList")) value="B,A";
                if (!strcmp(key,"SplashList")) value="A,B";
                if (!strcmp(key,"AnimList.ScatterMin")) value="0.125";
                if (!strcmp(key,"AnimList.ScatterMax")) value="0.25";
                if (!strcmp(key,"AnimZAdjust")) value="-24";
                if (!strcmp(key,"DebrisAnims")) value="A,B";
                if (!strcmp(key,"DebrisMinimums")) value="1";
                if (!strcmp(key,"DebrisMaximums")) value="8";
            }
            if (!strcmp(section,"POWER")) {
                if (!strcmp(key,"DetonateOnAllMapObjects")) value="yes";
                if (!strcmp(key,"DetonateOnAllMapObjects.AffectsTarget")) value="all";
                if (!strcmp(key,"DetonateOnAllMapObjects.AffectsHouse")) value="all";
                if (!strcmp(key,"DetonateOnAllMapObjects.RequireVerses")) value="yes";
                if (!strcmp(key,"JumpjetSpeed")) value="24";
                if (!strcmp(key,"JumpjetNoWobbles")) value="yes";
                if (!strcmp(key,"CellSpread.Cylinder") || !strcmp(key,"ReduceTiberium") || !strcmp(key,"LightChanging")) value="yes";
                if (!strcmp(key,"AffectsAir")) value="no";
                if (!strcmp(key,"SetAmbientLight")) value="85";
                if (!strcmp(key,"SetAmbientBlue")) value="110";
                if (!strcmp(key,"SetAmbientRed")) value="72";
                if (!strcmp(key,"SetAmbientGreen")) value="88";
                if (!strcmp(key,"SpawnsCrate.Type")) value="Reveal";
                if (!strcmp(key,"SpawnsCrate1.Type")) value="Unit";
                if (!strcmp(key,"SpawnsCrate1.Weight")) value="0";
                if (!strcmp(key,"SpawnsCrate2.Type")) value="Pod";
                if (!strcmp(key,"SpawnsCrate2.Weight")) value="3";
                if (!strcmp(key,"AnimList")) value="A,Missing";
                if (!strcmp(key,"AnimList.PickRandom")) value="yes";
                if (!strcmp(key,"Temporal.ApplyMultiplier") || !strcmp(key,"Temporal.ApplyVersus") ||
                    !strcmp(key,"MergeBuildingDamage") || !strcmp(key,"NoCellSpread")) value="yes";
                if (!strcmp(key,"NoCellSpread_SnapDistance")) value="0.25";
                if (!strcmp(key,"AffectsAbovePercent")) value="25%";
                if (!strcmp(key,"AffectsBelowPercent")) value="75%";
                if (!strcmp(key,"AffectsHarmless") || !strcmp(key,"AffectsNeutral")) value="no";
                if (!strcmp(key,"Rocker.AmplitudeOverride")) value="50";
                if (!strcmp(key,"Rocker.AmplitudeMultiplier")) value="3";
                if (!strcmp(key,"DamageOwnerMultiplier")) value="2";
                if (!strcmp(key,"DamageAlliesMultiplier.Berzerk")) value="0.5";
                if (!strcmp(key,"DamageSourceHealthMultiplier")) value="2";
                if (!strcmp(key,"DamageTargetHealthMultiplier")) value="-1";
            }
            if (!strcmp(section,"ROUND0")) {
                if (!strcmp(key,"Image")) value="R0ART";
                if (!strcmp(key,"ClusterScatter.Min")) value=".25";
                if (!strcmp(key,"Shrapnel.AffectsBuildings") || !strcmp(key,"AnimPalette")) value="yes";
                if (!strcmp(key,"Gravity")) value="5.5";
                if (!strcmp(key,"Floater") || !strcmp(key,"Arcing")) value="yes";
                if (!strcmp(key,"Arcing.AllowElevationInaccuracy")) value="no";
                if (!strcmp(key,"BallisticScatter.IncreaseByRange")) value="yes";
                if (!strcmp(key,"BallisticScatter.Min.InMinRange")) value="1";
                if (!strcmp(key,"BallisticScatter.Min.InMaxRange")) value="0.25";
                if (!strcmp(key,"BallisticScatter.Max.InMaxRange")) value="2.5";
                if (!strcmp(key,"BallisticScatter.Chance")) value="25%";
            }
            if (!strcmp(section,"ROUND1")) {
                if (!strcmp(key,"ClusterScatter.Max")) value="1";
                if (!strcmp(key,"Shrapnel.AffectsGround") || !strcmp(key,"FirersPalette")) value="yes";
                if (!strcmp(key,"Shrapnel.ObeyWarheadTriggerConditions")) value="no";
                if (!strcmp(key,"ROT")) value="3";
                if (!strcmp(key,"MissileSafetyAltitude")) value="777";
                if (!strcmp(key,"MissileKeepTargetCoord")) value="yes";
            }
            if (!strcmp(section,"ROUND2")) {
                if (!strcmp(key,"ClusterScatter.Min")) value="3";
                if (!strcmp(key,"FlakScatter")) value="yes";
                if (!strcmp(key,"BallisticScatter.Min")) value="0.5";
                if (!strcmp(key,"BallisticScatter.Max")) value="1.25";
                if (!strcmp(key,"BallisticScatter.Chance")) value="0";
            }
            if (!strncmp(section,"FALL",4)) {
                if (!strcmp(key,"Trajectory")) value="Bombard";
                if (!strcmp(key,"Trajectory.Speed")) value="50";
                if (!strcmp(key,"Trajectory.Bombard.NoLaunch")) value="yes";
                if (!strcmp(key,"Trajectory.Bombard.FreeFallOnTarget")) value=section[4]=='2' ? "yes":"no";
                if (!strcmp(key,"Trajectory.Bombard.Height")) value="200";
                if (!strcmp(key,"Trajectory.Bombard.FallPercent")) value="0.5";
                if (!strcmp(key,"Trajectory.Bombard.FallPercentShift")) value="0.25";
                if (!strcmp(key,"Trajectory.Bombard.FallScatter.Min")) value="0.125";
                if (!strcmp(key,"Trajectory.Bombard.FallScatter.Max")) value="0.25";
                if (!strcmp(key,"Trajectory.Bombard.FallScatter.Linear")) value=section[4]=='1' ? "yes":"no";
                if (!strcmp(key,"Trajectory.DetonationDistance")) value="0";
            }
            if (!strncmp(section,"VPATH",5)) {
                const int index=section[5]-'0';
                if (!strcmp(key,"Trajectory")) value=index ? "Tracing":"Engrave";
                if (!index && !strcmp(key,"PeacefulVanish")) value="no";
                if (!strcmp(key,"Trajectory.Engrave.SourceCoord")) value="-50,6";
                if (!strcmp(key,"Trajectory.Engrave.TargetCoord")) value="50,6,20";
                if (!strcmp(key,"Trajectory.Tracing.ChasableDistance")) value="0.5";
                if (!strcmp(key,"Trajectory.Tracing.CreateCoord")) value=index==2 ? "1,2,3,4":"10,4,5";
                if (!strcmp(key,"Trajectory.Tracing.AttachCoord")) value="5,2,3";
                if (!strcmp(key,"Trajectory.Tracing.TraceMode")) value=index==3 ? "Connection":"Global";
                if (!strcmp(key,"Trajectory.Speed")) value="200";
            }
            if (!strncmp(section,"DIRECT",6)) {
                const int index=section[6]-'0';
                if (!strcmp(key,"Trajectory")) value=index==3 ? "Bombard" : "Straight";
                if (!strcmp(key,"Trajectory.Speed")) value=index==4 ? "1" : "50";
                if (!strcmp(key,"Trajectory.Straight.PassThrough") && index<3) value="yes";
                if (!strcmp(key,"Trajectory.DetonationDistance")) value=index==0 ? "0.38671875" : index==1 ? "-0.125" : "0";
                if (!strcmp(key,"Trajectory.Bombard.Height")) value="99";
                if (!strcmp(key,"Trajectory.Bombard.FallPercent")) value="0";
                if (!strcmp(key,"Trajectory.Bombard.FreeFallOnTarget")) value="no";
                if (!strcmp(key,"Trajectory.Bombard.FallSpeed")) value="25";
            }
            if (!strcmp(section,"DART")) {
                if (!strcmp(key,"Trajectory")) value="Straight";
                if (!strcmp(key,"Trajectory.Speed")) value="50";
                if (!strcmp(key,"Trajectory.DetonationDistance")) value="0.1953125";
                if (!strcmp(key,"Trajectory.TargetSnapDistance")) value="0.25";
            }
            if (!strcmp(section,"General") && !strcmp(key,"DisguiseBlinkingVisibility")) value="team";
            if (!strcmp(section,"General") && !strcmp(key,"AutoTarget.NoThreatBuildings")) value="yes";
            if (!strcmp(section,"General") && !strcmp(key,"AutoTargetAI.NoThreatBuildings")) value="no";
            if (!strcmp(section,"Gun") && !strcmp(key,"AttackNoThreatBuildings")) value="no";
            if (!strcmp(section,"Perm") && !strcmp(key,"AggressiveStance")) value="yes";
            if (!strcmp(section,"P05OpenStance") &&
                (!strcmp(key,"AggressiveStance") || !strcmp(key,"OpenTopped"))) value="yes";
            if (!strcmp(section,"Worker") && !strcmp(key,"AttackMove.Aggressive")) value="yes";
            if (!strcmp(section,"Hide") && !strcmp(key,"AggressiveStance.Exempt")) value="yes";
            if (!strcmp(section,"House") && !strcmp(key,"DisguiseBlinkingVisibility")) value="enemy,neutral";
            if (!strcmp(section,"Silent") && !strcmp(key,"SlavesFreeSound")) value="<none>";
            if (!strcmp(section,"LostSound") && !strcmp(key,"SlavesFreeSound")) value="Missing";
            if (!strcmp(key,"Slaved.OwnerWhenMasterKilled") && (!strcmp(section,"Killer") ||
                !strcmp(section,"Neutral") || !strcmp(section,"Suicide"))) value=section;
            if (!strcmp(section,"Worker")) {
                if (!strcmp(key,"Slaved.OwnerWhenMasterKilled")) value="MASTER";
                if (!strcmp(key,"SlavesFreeSound")) value="PICK";
                if (!strcmp(key,"InitialStrength")) value="-1";
                if (!strcmp(key,"DefaultDisguise")) value="e2";
                if (!strcmp(key,"UseDisguiseMovementSpeed")) value="yes";
            }
            if (!strcmp(section,"Wrong") && !strcmp(key,"DefaultDisguise")) value="T";
            if (!strcmp(section,"Vat") || !strcmp(section,"Reverse") || !strcmp(section,"Full")) {
                if (!strcmp(key,"Cloning")) value="yes";
                if (!strcmp(key,"InitialStrength.Cloning") && !strcmp(section,"Vat")) value="25%,0.75";
                if (!strcmp(key,"InitialStrength.Cloning") && !strcmp(section,"Reverse")) value="62.5%,25%";
            }
        }
        if (phase==8 && layer==YR_INI_MAP && !strcmp(key,"DefaultMirageDisguises")) {
            if (!strcmp(section,"TankMask")) value="tree,bad";
            if (!strcmp(section,"Inherit")) value="<default>";
        }
        if (phase==8 && layer==YR_INI_MAP && !strcmp(section,"POWER")) {
            if (!strcmp(key,"SetAmbientRed")) value="-2";
            if (!strcmp(key,"SetAmbientGreen")) value="bad";
        }
        if (phase==8 && layer==YR_INI_MAP && !strcmp(section,"RESET")) {
            if (!strcmp(key,"EMPulse.WeaponIndex")) value="-2";
            if (!strcmp(key,"SW.Next.RealLaunch") || !strcmp(key,"SW.Next.IgnoreDesignators")) value="no";
            if (!strcmp(key,"Convert.ResetValues")) value="yes";
            if (!strcmp(key,"Convert1.To")) value="E2";
        }
        if (phase==8 && layer==YR_INI_MAP && !strcmp(section,"Vat") && !strcmp(key,"InitialStrength.Cloning")) value="0,broken";
        if (layer==YR_INI_MAP && !strcmp(section,"T") && !strcmp(key,"ParadropMission")) value="Invalid";
        if (layer==YR_INI_MAP && !strcmp(section,"T") && !strcmp(key,"HealthBar.HidePips")) value="yes";
        if (phase==8 && layer==YR_INI_RULES && !strcmp(section,"AudioVisual") && !strcmp(key,"ExtendedHealthBarDrawing")) value="yes";
        if (phase==8 && layer==YR_INI_MAP && !strcmp(section,"Perm") && !strcmp(key,"HealthBar.Permanent")) value="yes";
        if (phase==8 && layer==YR_INI_RULES && !strcmp(section,"General") &&
            (!strcmp(key,"Decloak.OnCrushing") || !strcmp(key,"Decloak.OnBlockingMovement"))) value="no";
        if (phase==8 && layer==YR_INI_RULES && !strcmp(section,"AudioVisual") && !strcmp(key,"DecloakAnims")) value="A";
        if (phase==8 && layer==YR_INI_RULES) {
            if(!strcmp(section,"General")) {
                if(!strcmp(key,"VeteranRange")) value="1.5";
                if(!strcmp(key,"CylinderRangefinding")) value="yes";
                if(!strcmp(key,"ExtraRange.TargetMoving")) value="2";
                if(!strcmp(key,"ExtraRange.TargetMoving.CloseRangeOnly")) value="yes";
                if(!strcmp(key,"ExtraRange.Prefiring")) value="1";
                if(!strcmp(key,"KeepRange.AllowAI")) value="yes";
            }
            if(!strcmp(section,"P05Vet") && !strcmp(key,"VeteranAbilities")) value="FASTER, range";
            if(!strcmp(section,"P05Elite") && !strcmp(key,"EliteAbilities")) value="RANGE";
            if(!strcmp(section,"P05Elite") && !strcmp(key,"VeteranRange")) value="0.5";
            if(!strcmp(section,"Gun")) {
                if(!strcmp(key,"ExtraRange.TargetMoving")) value="0.5";
                if(!strcmp(key,"ExtraRange.FirerMoving")) value="-0.25";
                if(!strcmp(key,"ExtraRange.Prefiring.IncludeBurst")) value="no";
                if(!strcmp(key,"KeepRange")) value="2.5";
                if(!strcmp(key,"KeepRange.EarlyStopFrame")) value="7";
            }
            if(!strcmp(section,"SHORT") && !strcmp(key,"KeepRange")) value="-4";
        }
        if (phase==8 && layer==YR_INI_MAP && !strcmp(section,"P05Crush")) {
            if(!strcmp(key,"CrushSlowdownMultiplier")) value="bad";
            if(!strcmp(key,"CrushLevel.Veteran")) value="7";
        }
        if (phase==8 && layer==YR_INI_MAP && !strcmp(section,"Gun")) {
            if(!strcmp(key,"CylinderRangefinding")) value="no";
            if(!strcmp(key,"CanTarget")) value="infantry,unknown";
            if(!strcmp(key,"ExtraRange.TargetMoving")) value="invalid";
        }
        if(phase==8 && layer==YR_INI_RULES) {
            if(!strcmp(section,"CombatDamage") && !strcmp(key,"AutoTarget.IronCurtained")) value="no";
            if(!strcmp(section,"Gun")) {
                if(!strcmp(key,"AreaFire.Target")) value="Self";
                if(!strcmp(key,"CanTarget")) value="Units, land";
                if(!strcmp(key,"CanTargetHouses")) value="enemy,Neutral";
                if(!strcmp(key,"CanTargetVeterancy")) value="Veteran,ELITE";
                if(!strcmp(key,"CanTarget.MinHealth")) value="25%";
                if(!strcmp(key,"CanTarget.MaxHealth")) value="0.75";
                if(!strcmp(key,"CanTarget.DriverKilled")) value="no";
            }
            if(!strcmp(section,"SHORT")) {
                if(!strcmp(key,"CanTarget.IronCurtained")) value="yes";
                if(!strcmp(key,"AutoTarget.IronCurtained")) value="yes";
            }
            if(!strncmp(section,"P05Low",6)) {
                if(!strcmp(key,"NoSecondaryWeaponFallback")) value="yes";
                if(!strcmp(key,"Ammo")) value=!strcmp(section,"P05LowInfinite") ? "-1":"5";
                if(!strcmp(key,"NoAmmoAmount") && strcmp(section,"P05LowDefault")) value="1";
                if(!strcmp(key,"NoAmmoWeapon") && !strcmp(section,"P05LowPrimary")) value="0";
            }
            if(!strcmp(section,"P05Default") || !strcmp(section,"P05AntiAir") || !strcmp(section,"P05Gunner")) {
                if(!strcmp(key,"NoSecondaryWeaponFallback")) value="yes";
                if(!strcmp(section,"P05AntiAir") && !strcmp(key,"NoSecondaryWeaponFallback.AllowAA")) value="yes";
                if(!strcmp(section,"P05Gunner") && !strcmp(key,"Gunner")) value="yes";
            }
            if(!strcmp(section,"General")) {
                if(!strcmp(key,"CrushableLevel")) value="2";
                if(!strcmp(key,"OmniCrushResistantLevel")) value="12";
                if(!strcmp(key,"CrushSlowdownMultiplier")) value="40%";
                if(!strcmp(key,"SkipCrushSlowdown")) value="yes";
            }
            if(!strcmp(section,"WallModel") && !strcmp(key,"WallCrushableLevel")) value="8";
            if(!strcmp(section,"P05Crush")) {
                if(!strcmp(key,"CrushLevel.Rookie")) value="3";
                if(!strcmp(key,"CrushLevel.Veteran")) value="6";
                if(!strcmp(key,"CrushLevel.Elite")) value="-1";
                if(!strcmp(key,"CrushableLevel.Rookie")) value="0";
                if(!strcmp(key,"CrushableLevel.Elite")) value="9";
                if(!strcmp(key,"TiltsWhenCrushes")) value="no";
                if(!strcmp(key,"TiltsWhenCrushes.Overlays")) value="yes";
                if(!strcmp(key,"CrushForwardTiltPerFrame")) value="-0.1";
                if(!strcmp(key,"CrushOverlayExtraForwardTilt")) value="0.03";
                if(!strcmp(key,"SkipCrushSlowdown")) value="no";
                if(!strcmp(key,"FireDeathWeaponOnCrushed")) value="yes";
            }
            if(!strcmp(section,"P05Deployed")) {
                if(!strcmp(key,"DeployedCrushable")) value="no";
                if(!strcmp(key,"DeployedCrushableLevel.Veteran")) value="7";
            }
            if(!strcmp(section,"P05Track") && !strcmp(key,"NoTurret.TrackTarget")) value="yes";
            if(!strcmp(section,"SHORT") && (!strcmp(key,"OmniFire") || !strcmp(key,"OmniFire.TurnToTarget")))
                value="yes";
            if(!strcmp(section,"General") && !strcmp(key,"FallingDownTargetingFix")) value="yes";
            if(!strcmp(section,"P05Choice")) {
                if(!strcmp(key,"ForceWeapon.Cloaked")) value="7";
                if(!strcmp(key,"ForceWeapon.UnderEMP")) value="6";
                if(!strcmp(key,"ForceWeapon.Units")) value="2";
                if(!strcmp(key,"ForceWeapon.Naval.Units")) value="3";
                if(!strcmp(key,"ForceAAWeapon.Units")) value="4";
                if(!strcmp(key,"ForceWeapon.Defenses")) value="9";
                if(!strcmp(key,"ForceWeapon.Buildings")) value="8";
                if(!strcmp(key,"ForceWeapon.InRange")) value="-1,1,5,0";
                if(!strcmp(key,"ForceWeapon.InRange.Overrides")) value="1,2.5,1.5,3";
                if(!strcmp(key,"ForceAAWeapon.InRange")) value="10";
                if(!strcmp(key,"ForceAAWeapon.InRange.Overrides")) value="2";
                if(!strcmp(key,"ForceWeapon.InRange.TechnoOnly")) value="no";
            }
            if(!strcmp(section,"P05Dynamic") && !strcmp(key,"ForceWeapon.InRange")) value="0,1";
            if(!strcmp(section,"P05Modifiers") && (!strcmp(key,"ForceWeapon.InRange") ||
                !strcmp(key,"ForceWeapon.InRange.ApplyRangeModifiers"))) value="1";
            if(!strcmp(section,"P05Defense") && !strcmp(key,"BuildCat")) value="Combat";
            if(!strcmp(section,"P05Boat") && !strcmp(key,"Naval")) value="yes";
        }
        if(phase==8 && layer==YR_INI_MAP && !strcmp(section,"P05Choice") &&
            !strcmp(key,"ForceWeapon.InRange.Overrides")) value="1,broken";
        if(phase==8 && !strcmp(section,"CombatDamage") && !strcmp(key,"VHPScan.Enhanced") &&
            layer==YR_INI_MAP) value="yes";
        if(phase==8 && !strcmp(section,"P05Guard")) {
            if(layer==YR_INI_RULES) {
                if(!strcmp(key,"Gunner")) value="yes";
                if(!strcmp(key,"DefaultToGuardArea.Modes")) value="1,63,126";
                if(!strcmp(key,"DefaultToGuardArea.AIModes")) value="2";
                if(!strcmp(key,"VHPScan")) value="Strong";
            } else if(layer==YR_INI_MAP) {
                if(!strcmp(key,"DefaultToGuardArea.Modes")) value="3,bad";
                if(!strcmp(key,"DefaultToGuardArea.AIModes")) value="-1";
            }
        }
        if (phase==8 && !strcmp(section,"P05Threat")) {
            if (!strcmp(key,"ExtraThreat.IsThreat")) value=layer==YR_INI_RULES ? "8.5" : "-3.75";
            if (!strcmp(key,"ExtraThreat.InRange") && layer==YR_INI_RULES) value="1.875";
        }
        if (phase==8 && layer==YR_INI_RULES && (!strcmp(section,"P05Zero") || !strcmp(section,"P05Seven"))) {
            if(!strcmp(key,"AreaGuardRange")) value="0";
            if(!strcmp(key,"MaxGuardRange")) value=!strcmp(section,"P05Zero") ? "0" : "7";
        }
        if (phase==8 && !strcmp(section,"P05Always") && !strcmp(key,"AlwaysConsideredThreat") &&
            layer==YR_INI_MAP) value="yes";
        if (phase==8 && !strcmp(section,"T")) {
            if(layer==YR_INI_RULES) {
                if(!strcmp(key,"AreaGuardRange")) value="4.5";
                if(!strcmp(key,"MaxGuardRange")) value="20";
                if(!strcmp(key,"TargetZoneScanType")) value="InRange";
                if(!strcmp(key,"TargetExtraThreat")) value="yes";
                if(!strcmp(key,"TargetExtraThreat.Angles")) value="45,20,90";
                if(!strcmp(key,"TargetExtraThreat.Multipliers")) value="2,4,1.5,0";
                if(!strcmp(key,"ExtraThreat.InRange")) value="15";
                if(!strcmp(key,"ExtraThreatCoefficient.InRangeDistance")) value="-1.5";
                if(!strcmp(key,"ExtraThreatCoefficient.Facing")) value="-0.5";
            }
            if(layer==YR_INI_MAP && !strcmp(key,"TargetExtraThreat.Multipliers")) value="3,bad";
            if (layer==YR_INI_RULES && !strcmp(key,"CloakAnims")) value="b, A,b";
            if (layer==YR_INI_MAP && !strcmp(key,"CloakAnims")) value="A,Unknown";
            if (layer==YR_INI_MAP && !strcmp(key,"Cloak.KickOutParasite")) value="yes";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"Hide") && !strcmp(key,"HealthBar.Hide")) value="yes";
        if (layer==YR_INI_RULES && !strcmp(section,"General") && !strcmp(key,"DecloakDamagedTargets")) value="no";
        if (layer==YR_INI_MAP && !strcmp(section,"Mark") && !strcmp(key,"DecloakDamagedTargets")) value="yes";
        if (!strcmp(key,"Psychedelic.StackingMode")) {
            if (!strcmp(section,"CombatDamage")) value=layer==YR_INI_RULES ? "add":"bad-default";
            if (!strcmp(section,"Mark")) value=layer==YR_INI_RULES ? "Multiply":"bad-override";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"Blast") && !strcmp(key,"Taunt")) value="yes";
        if (layer==YR_INI_MAP && !strcmp(section,"Blast") && !strcmp(key,"Psychedelic.StackingMode")) value="setifzero";
        if (layer==YR_INI_MAP && !strcmp(section,"CombatDamage") && !strcmp(key,"Warhead.PreventScatter")) value="yes";
        if (phase==8 && !strcmp(section,"CombatDamage") && !strcmp(key,"ROF.RandomDelay") && layer==YR_INI_RULES) value="2,5";
        if (phase==8 && !strcmp(section,"Gun")) {
            if (!strcmp(key,"AttackFriendlies")) value=layer==YR_INI_RULES ? "no" : "yes";
            if (!strcmp(key,"AttackCursorOnFriendlies") && layer==YR_INI_RULES) value="no";
            if (!strcmp(key,"TurretRecoil.Suppress") && layer==YR_INI_RULES) value="yes";
            if (!strcmp(key,"FireOnce.ResetSequence") && layer==YR_INI_MAP) value="no";
            if (!strcmp(key,"ROF.RandomDelay")) value=layer==YR_INI_RULES ? "5" : "7,3";
            if (!strcmp(key,"Burst.Delays")) value=layer==YR_INI_RULES ? "0, -1,6" : "1,broken";
            if (!strcmp(key,"ChargeTurret.Delays")) value=layer==YR_INI_RULES ? "12,0,9" : "1,broken";
            if (!strcmp(key,"Burst.FireWithinSequence") && layer==YR_INI_RULES) value="yes";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"Gun") && !strcmp(key,"Abductor.ChangeOwner.IgnoreDriverKilled")) value="yes";
        if (layer==YR_INI_MAP && !strcmp(section,"MAPTEAM") && !strcmp(key,"ParaDropAircraft")) value="T";
        if (layer==YR_INI_RULES && !strcmp(section,"BOMB") && !strcmp(key,"Parachuted.FallRate")) value="3";
        if (layer==YR_INI_RULES && !strcmp(section,"BOMB") && !strcmp(key,"Parachuted.MaxFallRate")) value="-7";
        if (layer==YR_INI_RULES && !strcmp(section,"Mark")) {
            if (!strcmp(key,"AffectsNeutral") || !strcmp(key,"AffectsHarmless")) value="no";
            if (!strcmp(key,"AffectsVeterancy")) value="Veteran, ELITE";
            if (!strcmp(key,"VoxelScale.Factor")) value="50%";
            if (!strcmp(key,"VoxelScale.Duration")) value="10";
            if (!strcmp(key,"VoxelScale.Transition")) value="4";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"Mark") && !strcmp(key,"AirstrikeTargets")) value="units, infantry";
        if (layer==YR_INI_RULES && !strcmp(section,"AudioVisual") && !strcmp(key,"AirstrikeLineColor")) value="4,5,6";
        if (layer==YR_INI_RULES && !strcmp(section,"B") && !strcmp(key,"AllowAirstrike")) value="no";
        if (layer==YR_INI_RULES && !strcmp(section,"VPATH2") && !strcmp(key,"ReturnWeapon")) value="SHORT";
        if (phase==8 && layer==YR_INI_RULES && !strcmp(section,"General")) {
            if (!strcmp(key,"PlayerDestroyWalls")) value="yes";
            if (!strcmp(key,"EndAutoTargetingIfFindWalls")) value="no";
        }
        if (phase==8 && layer==YR_INI_MAP && !strcmp(section,"RETARC") && !strcmp(key,"AU")) value="yes";
        if (phase==8 && layer==YR_INI_RULES && !strcmp(section,"WallTest") && !strcmp(key,"AutoTargetWalls")) value="no";
        if (phase==8 && layer==YR_INI_RULES) {
            if (!strcmp(section,"RadiationTypes") && !strcmp(key,"0")) value="BlueRad";
            if (!strcmp(section,"Radiation")) {
                if (!strcmp(key,"RadHasOwner")) value="yes";
                if (!strcmp(key,"RadColor")) value="0,250,154";
                if (!strcmp(key,"RadSiteWarhead")) value="POWER";
                if (looping && !strcmp(key,"RadSiteWarhead.Detonate")) value="yes";
                if (!strcmp(key,"RadApplicationDelay")) value="4";
                if (!strcmp(key,"RadApplicationDelay.Building")) value="4";
            }
            if (!strcmp(section,"BlueRad")) {
                if (!strcmp(key,"RadHasInvoker")) value="yes";
                if (!strcmp(key,"RadApplicationDelay")) value="9";
                if (!strcmp(key,"RadBuildingDamageMaxCount")) value="1";
                if (!strcmp(key,"RadLevelMax")) value="100";
                if (!strcmp(key,"RadLevelFactor")) value="0.5";
                if (!strcmp(key,"RadColor")) value="0,0,255";
                if (!strcmp(key,"RadLightFactor")) value="1";
                if (!strcmp(key,"RadLightDelay")) value="10";
                if (!strcmp(key,"RadLevelDelay")) value="10";
            }
            if (!strcmp(section,"SHORT") && !strcmp(key,"RadType")) value="bluerad";
            if ((!strcmp(section,"Gun") || !strcmp(section,"SHORT")) && !strcmp(key,"RadLevel")) value="80";
            if (!strcmp(section,"WallTest") && !strcmp(key,"CellSpread")) value="2.5";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"SHORT")) {
            if (!strcmp(key,"Warhead")) value="WallTest";
            if (!strcmp(key,"Damage")) value="12";
            if (!strcmp(key,"Projectile")) value="RETARC";
            if (!strcmp(key,"Speed")) value="100";
            if (!strcmp(key,"Lobber")) value="yes";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"RETARC")) {
            if (!strcmp(key,"Gravity")) value="10";
            if (!strcmp(key,"Arcing") || !strcmp(key,"Floater")) value="yes";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"BOMB") && !strcmp(key,"ReturnWeapon")) value="gun";
        if (layer==YR_INI_RULES && !strcmp(section,"CombatDamage") && !strcmp(key,"ReturnWeapon.ApplyFirepowerMult")) value="yes";
        if (layer==YR_INI_RULES && !strcmp(section,"Gun")) {
            if (!strcmp(key,"Damage")) value="53";
            if (!strcmp(key,"Speed")) value="100";
            if (!strcmp(key,"Projectile")) value=looping ? "BOMB" : "ordinary";
            if (!strcmp(key,"Strafing")) value="yes";
            if (!strcmp(key,"Strafing.Shots")) value="2";
            if (!strcmp(key,"Strafing.EndDelay")) value="12";
            if (!strcmp(key,"Strafing.UseAmmoPerShot")) value="yes";
            if (!strcmp(key,"Strafing.TargetCell")) value="yes";
            if (!strcmp(key,"Strafing.SimulateBurst")) value="yes";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"BOMB") && !strcmp(key,"Trajectory")) value="Straight";
        if (layer==YR_INI_RULES && !strcmp(section,"BOMB") && !strcmp(key,"Parachuted")) value="yes";
        if (layer==YR_INI_RULES && !strcmp(section,"General") && !strcmp(key,"BombParachute")) value="LAND";
        if (layer==YR_INI_RULES && !strcmp(section,"T")) {
            if (!strcmp(key,"AirstrikeLineColor")) value="7,11,15";
            if (!strcmp(key,"ParadropMission")) value="Area Guard";
            if (!strcmp(key,"DropPod.AirImage")) value="DROP";
            if (!strcmp(key,"LaserTargetColor")) value="13";
            if (!strcmp(key,"DropPod.Angle")) value="0.85";
            if (!strcmp(key,"DropPod.Height")) value="0";
            if (!strcmp(key,"DropPod.Trailer.SpawnDelay")) value="0";
            if (!strcmp(key,"DropPod.GroundAnim")) value="LAND, MISSING";
            if (!strcmp(key,"DropPod.Weapon")) value="<none>";
            if (!strcmp(key,"SubterraneanSpeed")) value="50";
            if (!strcmp(key,"DigStartROT")) value="8";
            if (!strcmp(key,"DigEndROT")) value="128";
            if (!strcmp(key,"NoQueueUpToEnter")) value="yes";
            if (!strcmp(key,"DriverKilled.KeptPassengers")) value="yes";
            if (!strcmp(key,"Survivors.ReplaceTagTo")) value="pilot, passengers";
            if (!strcmp(key,"JumpjetTilt")) value="yes";
            if (!strcmp(key,"JumpjetTilt.ForwardSpeedFactor")) value="0.5";
            if (!strcmp(key,"SinkSpeed")) value="6";
            if (!strcmp(key,"OpenTransport.RangeBonus")) value="3";
            if (!strcmp(key,"OpenTopped.AllowFiringIfDeactivated")) value="no";
            if (!strcmp(key,"OpenTransport.DamageMultiplier")) value="75%";
            if (!strcmp(key,"PassengerDeletion.Rate")) value="2";
            if (!strcmp(key,"Gunner")) value="yes";
            if (!strcmp(key,"WeaponCount")) value="4";
            if (!strcmp(key,"WeaponGroupAs1")) value="BLUE";
            if (!strcmp(key,"WeaponGroupAs2")) value="blue";
            if (!strcmp(key,"Convert.Deploy")) value="e2";
            if (!strcmp(key,"Convert.Undeploy")) value="T";
            if (!strcmp(key,"Ambulance")) value="yes";
            if (!strcmp(key,"Ambulance.AffectsTarget")) value="infantry";
            if (!strcmp(key,"Ambulance.AffectTypes")) value="e1,E2,T";
            if (!strcmp(key,"Ambulance.IgnoreTypes")) value="E2";
            if (!strcmp(key,"FallingDownDamage")) value="-50%";
            if (!strcmp(key,"FallingDownDamage.AllowEMP")) value="no";
            if (!strcmp(key,"Missile.Cruise")) value="yes";
            if (!strcmp(key,"Missile.TakeOffSeparation")) value="12";
            if (!strcmp(key,"LandingAnim")) value="LAND";
            if (!strcmp(key,"FlightClimb")) value="0";
            if (!strcmp(key,"FlightCrash")) value="28";
            if (!strcmp(key,"JumpjetSpeedType")) value="4";
            if (!strcmp(key,"JumpjetClimbIgnoreBuilding")) value="no";
            if (!strcmp(key,"CurleyShuffle")) value="yes";
            if (!strcmp(key,"FiringForceScatter")) value="no";
            if (!strcmp(key,"Missile.Tracing")) value="yes";
            if (!strcmp(key,"SpawnFromEdge")) value="closest";
            if (!strcmp(key,"RetreatToEdge")) value="random";
            if (!strcmp(key,"SpawnHeight")) value="470";
            if (!strcmp(key,"SpawnDistanceFromTarget")) value="2.503";
            if (!strcmp(key,"FlyNoWobbles")) value="yes";
            if (!strcmp(key,"VoicePickup")) value="PICK";
            if (!strcmp(key,"VoiceEnterGrinder")) value="<none>";
        } else if (layer==YR_INI_RULES && !strcmp(section,"B")) {
            if (!strcmp(key,"Spawns.Queue")) value="J,<none>,j";
            if (!strcmp(key,"InitialSpawnsNumber")) value="0";
            if (!strcmp(key,"Spawner.DelayFrames")) value="4";
            if (!strcmp(key,"Spawner.AttackImmediately")) value="yes";
            if (!strcmp(key,"MissileSpawnUseOtherFLHs")) value="yes";
            if (!strcmp(key,"Powered.KillSpawns")) value="true";
            if (!strcmp(key,"Promote.IncludeSpawns")) value="yes";
            if (!strcmp(key,"Spawner.ReturnOnRepairDone")) value="yes";
        } else if (layer==YR_INI_MAP) {
            if (!strcmp(section,"General") && !strncmp(key,"JumpjetClimb",12)) value="yes";
            if (!strcmp(section,"General") && !strcmp(key,"TypeSelectUseIFVMode")) value="yes";
            if (!strcmp(section,"House") && !strcmp(key,"Crew")) value="e2";
            if (!strcmp(section,"BadCountry") && !strcmp(key,"Crew")) value="J";
            if (!strcmp(section,"B") && !strcmp(key,"Spawns.Queue")) value="J,T";
            if (!strcmp(section,"Bad") && !strcmp(key,"Spawns.Queue")) value="T";
            if (!strcmp(section,"CombatDamage") && !strcmp(key,"FallingDownDamage.Water")) value="25%";
            if (!strcmp(section,"U") && !strcmp(key,"FallingDownDamage")) value="18.9";
            if (!strcmp(section,"General") && !strcmp(key,"TunnelSimpleDistTooFar")) value="16";
            if (!strcmp(section,"T") && !strcmp(key,"SinkSpeed")) value="8";
        }
        return std::snprintf(buf,cap,"%s",value);
    },nullptr};
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,5,"B");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,6,"Bad");
    Verify(plans==1 && indexed==3,"no partial replacement for invalid spawn queue");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(board==384 && sink==8 && tilt &&
        survivors==(YR_DRIVER_KEEP_PASSENGERS|YR_SURVIVOR_TAG_CREW|YR_SURVIVOR_TAG_PASSENGERS),"typed configure");
    Verify(cabin.carrier_cells==2 && cabin.rider_cells==3 && cabin.carrier_factor==1 &&
        cabin.rider_factor==0.75 && cabin.flags==YR_CABIN_NO_EMP_FIRE,"cabin native and passenger values");
    module.configure(module.user,&cfg,YR_TECHNO_AIRCRAFT,19,"T");
    YR_BEventV1 event{sizeof(event),YR_B_VOICE};
    Verify(countries==1 && crew && crew(module.user,"HOUSE",3,0)==1 &&
        crew(module.user,"BadCountry",3,0)==-1 && crew(module.user,"missing",2,-1)==-1,
        "crew fallback and wrong category");
    event.kind=YR_B_MOVE_VOICE;
    event.owner.generation=19;
    event.type_index=19;
    event.actor={19,100,71,YR_TECHNO_AIRCRAFT};
    event.instance=71;
    event.target={19,101,72,YR_TECHNO_UNIT};
    event.data.combat.weapon=event.data.combat.armor=1;
    YR_BReplyV1 reply{sizeof(reply),-2};
    Verify(voice && voice(module.user,&event,&reply)==YR_B_PASS && reply.value==-2,"pickup requires link");
    event.data.combat.self_owned=1;
    Verify(voice(module.user,&event,&reply)==YR_B_STOP && reply.value==47,"pickup sound");
    {
        auto pickup=event;
        auto native=[&] {
            YR_BReplyV1 result{sizeof(result),-2};
            return voice(module.user,&pickup,&result)==YR_B_PASS && result.value==-2;
        };
        pickup.target.generation=18;
        Verify(native(),"pickup rejects previous game destination");
        pickup=event;pickup.target.registration=0;
        Verify(native(),"pickup destination retired");
        pickup=event;pickup.target.kind=YR_TECHNO_BUILDING;
        Verify(native(),"pickup requires a Foot");
        pickup=event;pickup.instance=72;
        Verify(native(),"pickup requires matching carrier");
        pickup=event;pickup.actor.generation=18;
        Verify(native(),"pickup stale carrier");
        pickup=event;pickup.data.combat.weapon=0;
        Verify(native(),"ordinary aircraft move");
        pickup=event;pickup.data.combat.armor=0;
        Verify(native(),"pickup empty cell");
        pickup=event;pickup.struct_size=sizeof(pickup)-1;
        Verify(native(),"pickup short event");
    }
    event.owner.generation=20;
    Verify(voice(module.user,&event,&reply)==YR_B_PASS,"stale asset lookup");
    event.owner.generation=19;
    event.actor.kind=YR_TECHNO_UNIT;
    event.kind=YR_B_ENTER_VOICE;
    Verify(voice(module.user,&event,&reply)==YR_B_PASS,"normal transport unaffected");
    event.kind=YR_B_GRINDER_VOICE;
    Verify(voice(module.user,&event,&reply)==YR_B_STOP && reply.value==-1,"grinder silence");
    Verify(bindings==124124 && indexed==3,"ambulance whitelist then deny, one catalog per game");
    event.stage=YR_B_UI_OPTION;
    event.kind=YR_B_UI_TYPE_MATCH;
    event.data.type_match={"T","T",0,1};
    Verify(ui && ui(module.user,&event,&reply)==YR_B_PASS,"mixed case explicit group");
    event.data.type_match={"T","T",2,3};
    Verify(ui(module.user,&event,&reply)==YR_B_SET && !reply.value,"different mode groups");
    YR_SidebarConfigV2 local{"",nullptr,[](void*,uint32_t source,const char* section,const char* key,
            char* dest,uint32_t cap)->int32_t {
        if (source==YR_INI_PLAYER && !strcmp(section,"Hotkey")) {
            if (!strcmp(key,"Toggle Digital Display")) return std::snprintf(dest,cap,"%d",0x14a);
            const int code=!strcmp(key,"DeselectOne") ? 70 : !strcmp(key,"DeselectFive") ? 71 :
                !strcmp(key,"Next Idle Harvester") ? 72 : !strcmp(key,"Select Captured Units") ? 73 :
                !strcmp(key,"Manual Reload Ammo") ? 74 : 0;
            return std::snprintf(dest,cap,"%d",code);
        }
        if (source==YR_INI_RULES && !strcmp(key,"SelectCapturedKeyEnabled"))
            return std::snprintf(dest,cap,"yes");
        if (source==YR_INI_PLAYER && !strcmp(section,"Phobos")) {
            if (!strcmp(key,"ShowBriefing")) return std::snprintf(dest,cap,"no");
            if (!strcmp(key,"SkipFrameDelay")) return std::snprintf(dest,cap,"4");
            if (!strcmp(key,"DigitalDisplay.Enable")) return std::snprintf(dest,cap,"yes");
            if (!strcmp(key,"EnableSelectBox") || !strcmp(key,"AE.StatusIcons") || !strcmp(key,"AE.StatusIcons.OnlySelected")) return std::snprintf(dest,cap,"yes");
            if (!strcmp(key,"AE.StatusIcons.Offset")) return std::snprintf(dest,cap,"2,-6");
        }
        if (source==YR_INI_PLAYER && !strcmp(section,"Phobos") && !strcmp(key,"TypeSelectUseIFVMode"))
            return std::snprintf(dest,cap,"no");
        if (source==YR_INI_RULES && !strcmp(section,"GlobalControls") && !strcmp(key,"DebugPlanningPaths"))
            return std::snprintf(dest,cap,"yes");
        return 0;
    },nullptr};
    PH_InputOptionsV1 input{};
    Verify(hud.input_options(&local,"Phobos",&input,sizeof(input))>=0,"secondary HUD bind");
    Verify(ui(module.user,&event,&reply)==YR_B_PASS,"local split disabled");
    event.kind=YR_B_UI_PLAN_PATHS;
    Verify(ui(module.user,&event,&reply)==YR_B_SET && reply.value==1,"local planning flag");
    hud.input_options(nullptr,"Phobos",&input,sizeof(input));
    #include "local_clock.inc"
    Verify(ui(module.user,&event,&reply)==YR_B_PASS,"local reset");
    event.stage=YR_B_FALL_DAMAGE;
    event.original=49;
    event.data.fall={"T",200,0,0};
    Verify(fall && fall(module.user,&event,&reply)==YR_B_SET && reply.value==24,"current HP fraction");
    event.data.fall.water=1;
    Verify(fall(module.user,&event,&reply)==YR_B_SET && reply.value==50,"water maximum HP");
    event.data.fall.emp=1;
    Verify(fall(module.user,&event,&reply)==YR_B_SET && reply.value==49,"EMP override");
    YR_ParameterV1 in{sizeof(in)};
    in.actor.kind=YR_TECHNO_UNIT;
    in.type=19;
    int32_t value{};
    auto check=[&](uint32_t id,int expected) {
        in.parameter=id;
        Verify(query(module.user,&in,&value) && value==expected,"bound tunnel parameter");
    };
    check(YR_PARAM_TUNNEL_BASE,128);
    check(YR_PARAM_DIG_START_TICKS,8);
    check(YR_PARAM_DIG_END_TICKS,0);
    api.configure_sidebar(state,nullptr);
    check(YR_PARAM_TUNNEL_DISTANCE,16);
    in.actor.kind=YR_TECHNO_AIRCRAFT;
    Verify(!scatter && trace && climb==0 && descent==28,"aircraft movement settings");
    Verify(jet==4 && predict==1 && ignore==0 && keep==1,"jumpjet global and type overrides");
#include "b2_air.inc"
    event.stage=YR_B_AIR_EDGE;
    event.actor.kind=YR_TECHNO_AIRCRAFT;
    event.kind=0;
    event.position={-1,-1,0};
    Verify(air[0](module.user,&event,&reply)==YR_B_PASS,"missing reference uses native edge");
    event.position={30,30,0};
    Verify(air[0](module.user,&event,&reply)==YR_B_SET && reply.value==YR_B_EDGE_CLOSEST &&
        reply.dx==5,"two synchronized edge offsets requested");
    event.kind=1;
    Verify(air[0](module.user,&event,&reply)==YR_B_SET && reply.value==YR_B_EDGE_RANDOM && !reply.dx,
        "random retreat edge");
    event.stage=YR_B_AIR_SPAWN;
    Verify(air[1](module.user,&event,&reply)==YR_B_SET && reply.value==7 && reply.dx==641 && reply.dy==470,
        "reinforcement distance and height");
    YR_BEventV1 pod{sizeof(pod)};
    pod.stage=YR_B_POD_RULE;
    pod.type_index=19;
    pod.data.scene.type_name="t";
    pod.kind=1;
    Verify(air[5](module.user,&pod,&reply)==YR_B_SET && reply.value==850000,"pre-unlimbo angle");
    pod.kind=2;
    Verify(air[5](module.user,&pod,&reply)==YR_B_PASS,"invalid drop altitude");
    pod.kind=4;
    Verify(air[5](module.user,&pod,&reply)==YR_B_SET && !reply.value,"disable pod smoke");
    pod.kind=10;
    Verify(air[5](module.user,&pod,&reply)==YR_B_SET && reply.value==-1,"remove pod weapon");
    pod.owner.generation=19;
    pod.kind=8;
    Verify(air[5](module.user,&pod,&reply)==YR_B_SET && reply.value==12,"pod landing effect");
    pod.data.scene.flags=1;
    Verify(air[5](module.user,&pod,&reply)==YR_B_PASS,"invalid flipped effect");
    YR_BEventV1 bomb{sizeof(bomb)};
    bomb.stage=YR_B_CHUTE;
    bomb.kind=YR_B_PROJECTILE;
    bomb.owner.generation=19;
    bomb.type_index=71;
    Verify(air[6](module.user,&bomb,&reply)==YR_B_PASS,"ordinary projectile");
    bomb.type_index=0;
    Verify(air[6](module.user,&bomb,&reply)==YR_B_PASS,"unknown ID cannot alias ordinal zero");
    bomb.type_index=70;
    Verify(air[6](module.user,&bomb,&reply)==YR_B_SET && reply.value==12,"general parachute");
    bomb.owner={-1,-1,20};
    Verify(air[6](module.user,&bomb,&reply)==YR_B_SET && reply.value==YR_B_CHUTE_NO_ART,"chute without art");
    YR_BEventV1 special{sizeof(special)};
    special.stage=YR_B_UNIT_RULE;special.kind=YR_B_RULE_PROJECTILE_FALL;
    special.type_index=70;
    special.owner={-1,-1,19};
    special.data.unit_rule.a=-2;special.data.unit_rule.b=-6;
    Verify(air[12](module.user,&special,&reply)==YR_B_SET && reply.value==-5,"projectile fall acceleration");
    special.data.unit_rule.a=-5;
    Verify(air[12](module.user,&special,&reply)==YR_B_SET && reply.value==-7,"projectile fall cap");
    special.type_index=0;
    special.stage=YR_B_DROP_PLANE;
    Verify(air[10](module.user,&special,&reply)==YR_B_SET && !reply.value,"registered plane index zero");
    special.type_index=1;
    Verify(air[10](module.user,&special,&reply)==YR_B_PASS,"map overrides AI with non-plane");
    special.stage=YR_B_SPECIAL_RULE;special.kind=3;special.type_index=19;
    special.actor.kind=YR_TECHNO_UNIT;special.data.scene.flags=0;
    Verify(air[11](module.user,&special,&reply)==YR_B_SET && reply.value==15,"AI vehicle hunt");
    special.data.scene.flags=2;
    Verify(air[11](module.user,&special,&reply)==YR_B_SET && reply.value==11,"human area guard");
    special.kind=5;special.data.scene.palette=90;
    special.target={19,55,19,YR_TECHNO_AIRCRAFT};
    Verify(air[11](module.user,&special,&reply)==YR_B_SET && reply.value==1,"units include aircraft");
    ++special.owner.generation;
    Verify(air[11](module.user,&special,&reply)==YR_B_PASS,"foreign strike owner rejected");
    --special.owner.generation;
    special.data.scene.palette=91;
    Verify(air[11](module.user,&special,&reply)==YR_B_SET && reply.value==0,"building default");
    special.target={19,91,5,YR_TECHNO_BUILDING};
    Verify(air[11](module.user,&special,&reply)==YR_B_SET && reply.value==0,"explicit target veto");
    special.target.id=6;
    Verify(air[11](module.user,&special,&reply)==YR_B_PASS,"no invented building facts");
    special.data.scene.flags=YR_B_TARGET_BUILDING_FACTS|YR_B_TARGET_CAN_C4;
    Verify(air[11](module.user,&special,&reply)==YR_B_SET && reply.value==1,"native CanC4");
    special.data.scene.flags|=YR_B_TARGET_STRANGE;
    Verify(air[11](module.user,&special,&reply)==YR_B_SET && !reply.value,"vehicle building rejected");
    special.data.scene.palette=90;
    Verify(air[11](module.user,&special,&reply)==YR_B_SET && reply.value==1,"vehicle building eligible");
    special.target.generation=20;
    Verify(air[11](module.user,&special,&reply)==YR_B_PASS,"expired target");
    special.stage=YR_B_AIR_DRAW;
    Verify(air[2](module.user,&special,&reply)==YR_B_SET && reply.value==0x070b0f,"caller RGB");
    special.kind=YR_B_AIR_TARGET_TINT;
    Verify(air[2](module.user,&special,&reply)==YR_B_SET && reply.value==13,"tint from caller");
    special.kind=YR_B_AIR_POD_IMAGE;
    special.actor.kind=YR_TECHNO_INFANTRY;
    special.data.scene.type_name="T";
    Verify(air[2](module.user,&special,&reply)==YR_B_SET && reply.value==1 &&
        !strcmp(reply.shape_file,"DROP.shp"),"pod basename with extension");
    special.kind=5;
    special.type_index=12;
    Verify(air[2](module.user,&special,&reply)==YR_B_SET && reply.value==0x040506,"default RGB");
    static const auto aeHas=+[](void*,uint32_t,const char*,const char*)->int32_t {return 0;};
    static const auto aeKeys=+[](void*,uint32_t layer,const char* section,YR_EntryVisitV1 visit,void* context) {
        if (layer==YR_INI_RULES && !strcmp(section,"AttachEffectTypes")) {visit(context,"1");visit(context,"2");}
    };
    YR_SidebarConfigV2 registryCfg{};
    registryCfg.read=[](void*,uint32_t layer,const char* section,const char* key,char* out,uint32_t cap)->int32_t {
        const char* value="";
        if (layer==YR_INI_RULES && !strcmp(section,"AttachEffectTypes")) value=*key=='1' ? "Aura" : "Fade";
        if (layer==YR_INI_RULES && !strcmp(section,"Launcher")) {
            if (!strcmp(key,"AttachEffect.AttachTypes")) value="aura,fade";
            if (!strcmp(key,"AttachEffect.DurationOverrides")) value="16";
            if (!strcmp(key,"AttachEffect.RemoveTypes")) value="Fade";
            if (!strcmp(key,"AttachEffect.RemoveGroups")) value="Stack";
            if (!strcmp(key,"AttachEffect.CumulativeRemoveMinCounts")) value="2";
        }
        if (layer==YR_INI_RULES && !strcmp(section,"Lab") && !strcmp(key,"SpyEffect.AttachEffect.AttachTypes")) value="Fade";
        if (layer==YR_INI_RULES && !strcmp(section,"Aura")) {
            if (!strcmp(key,"Groups")) value="Stack";
            if (!strcmp(key,"WeaponRange.Multiplier")) value="125%";
            if (!strcmp(key,"WeaponRange.AllowWeapons")) value="gun";
            if (!strcmp(key,"ArmorMultiplier.Delay")) value="5";
            if (!strcmp(key,"Taunt.Warhead")) value="Blast";
            if (!strcmp(key,"Taunt.RequiredAttachEffects")) value="Fade";
            if (!strcmp(key,"Taunt.Delay")) value="1";
            if (!strcmp(key,"VoxelScale.Multiplier")) value="50%";
            if (!strcmp(key,"VoxelScale.Transition")) value="4";
            if (!strcmp(key,"ActiveAnim") || !strcmp(key,"ExpireAnim")) value="LAND";
            if (!strcmp(key,"Cumulative") || !strcmp(key,"ExpireAnim.CumulativeOnlyOnce") ||
                !strcmp(key,"NextAttachEffect.CumulativeOnlyOnce")) value="yes";
            if (!strcmp(key,"ExpireAnim.TriggerOn")) value="expire,death";
            if (!strcmp(key,"NextAttachEffect")) value="fade";
            if (!strcmp(key,"NextAttachEffect.DurationOverride")) value="17";
            if (!strcmp(key,"NextAttachEffect.TriggerOn")) value="all";
        }
        return std::snprintf(out,cap,"%s",value);
    };
    attach->begin(&registryCfg,aeHas,aeKeys);
    attach->bind(&registryCfg,aeHas,"Launcher",YR_AE_WEAPON);
    attach->bind(&registryCfg,aeHas,"Lab",YR_AE_UNIT);
    YR_BEventV1 edits{sizeof(edits)};
    edits.stage=YR_B_LAYER_INPUT;
    edits.kind=1;edits.data.edit.name="launcher";
    Verify(air[14](module.user,&edits,&reply)==YR_B_SET && reply.edits &&
        reply.edits->add_count==2 && reply.edits->add[1].duration==16 && reply.edits->remove_count==2 &&
        reply.edits->remove[1].minimum==2 && !strcmp(reply.edits->remove[1].name,"Aura") &&
        reply.edits->flags==YR_B_SAME_SOURCE,"weapon apply and group removal");
    const auto* stable=reply.edits;
    Verify(!attach->binding("Launcher",YR_AE_WEAPON) && attach->rule("fade") &&
        !strcmp(stable->add[1].id,"Fade"),"borrowed batch survives nested rule query");
    edits.kind=2;
    Verify(air[14](module.user,&edits,&reply)==YR_B_PASS,"building namespace");
    edits.data.edit.name="LAB";
    Verify(air[14](module.user,&edits,&reply)==YR_B_SET && reply.edits->add_count==1 &&
        !reply.edits->add[0].self_owned && !attach->binding("LAB",YR_AE_UNIT),"spy only, no passive grant");
    YR_BLayerV1 layer{sizeof(layer)};
    strcpy_s(layer.name,"Aura");
    YR_BEventV1 change{sizeof(change)};
    change.stage=YR_B_LAYER_CHANGE;
    change.owner.generation=19;
    change.actor={19,88,41,YR_TECHNO_UNIT};change.instance=41;
    layer.count=1;
    change.data.change.layer=&layer;
    change.data.change.first=1;
    const auto transition=[&](int kind) {
        change.kind=kind;
        return air[13](module.user,&change,&reply);
    };
    Verify(transition(YR_B_ACTIVATE_LAYER)==YR_B_SET && reply.dx==13 && !reply.next_layer,"first layer anim");
    change.data.change.first=0;
    Verify(transition(YR_B_ACTIVATE_LAYER)==YR_B_PASS,"no first anim on stack");
    Verify(transition(YR_B_EXPIRE_LAYER)==YR_B_PASS,"intermediate stack expiry");
    change.data.change.last=1;layer.count=0;
    Verify(transition(YR_B_EXPIRE_LAYER)==YR_B_SET && reply.dx==13 && reply.dy==17 &&
        !strcmp(reply.next_layer,"Fade"),"last layer expiry with canonical successor");
    change.data.change.cloaked=1;
    Verify(transition(YR_B_EXPIRE_LAYER)==YR_B_SET && !reply.dx && reply.next_layer,"hidden effect still chains");
    change.data.change.cloaked=0;
    change.actor.generation=20;
    Verify(transition(YR_B_EXPIRE_LAYER)==YR_B_PASS,"foreign generation cannot chain");
    change.actor.generation=19;change.data.change.last=2;
    Verify(transition(YR_B_EXPIRE_LAYER)==YR_B_PASS,"malformed last does not duplicate successor");
    change.data.change.last=1;
    Verify(transition(YR_B_DEATH_LAYER)==YR_B_SET && reply.dx==13 && !reply.next_layer,"death never chains");
    Verify(transition(YR_B_REMOVE_LAYER)==YR_B_SET && !reply.dx && reply.next_layer,"independent masks");
    attach->reset();
    Verify(transition(YR_B_EXPIRE_LAYER)==YR_B_PASS,"reset retires effect views");
#include "p04_successor.inc"
#include "p04_groups.inc"
    event.actor={19,88,41,YR_TECHNO_AIRCRAFT};event.instance=41;
    event.stage=YR_B_ROCKET;
    event.kind=0;
    Verify(air[3](module.user,&event,&reply)==YR_B_SET && reply.value==1,"custom raise phase");
    event.kind=6;
    Verify(air[3](module.user,&event,&reply)==YR_B_SET && reply.value==12,"takeoff interval");
    event.kind=1;
    Verify(air[3](module.user,&event,&reply)==YR_B_SET && reply.value==12,"prelaunch interval");
    ++event.instance;
    Verify(air[3](module.user,&event,&reply)==YR_B_PASS,"retired launch slot");
    --event.instance;
    event.kind=2;
    Verify(air[3](module.user,&event,&reply)==YR_B_PASS,"native rocket flight unaffected");
    event.stage=YR_B_ATTACHED_ART;
    event.kind=1;
    event.actor.generation=19;
    Verify(air[4](module.user,&event,&reply)==YR_B_SET && reply.value==12,"landing animation ID");
    event.actor.generation++;
    Verify(air[4](module.user,&event,&reply)==YR_B_PASS,"foreign landing actor");
    ++event.owner.generation;
    Verify(air[4](module.user,&event,&reply)==YR_B_PASS,"missing landing resource");
    --event.owner.generation;--event.actor.generation;
    event.stage=YR_B_AIR_DRAW;
    Verify(air[2](module.user,&event,&reply)==YR_B_SET && !reply.value,"no wobble");
    Verify(!query(module.user,&in,&value) && value==16,"unrelated type");
    check(YR_PARAM_CURLEY_SHUFFLE,1);
    in.actor.kind=YR_TECHNO_UNIT;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"U");
    event.stage=YR_B_FALL_DAMAGE;
    event.actor.kind=YR_TECHNO_UNIT;
    event.data.fall={"U",200,0,0};
    Verify(fall(module.user,&event,&reply)==YR_B_SET && reply.value==18,"fixed damage");
    in.parameter=YR_PARAM_TUNNEL_BASE;
    Verify(!query(module.user,&in,&value),"type replacement clears old speed");
    module.configure(module.user,nullptr,0,-1,nullptr);
    in.parameter=YR_PARAM_TUNNEL_DISTANCE;
    pod.kind=1;
    Verify(air[5](module.user,&pod,&reply)==YR_B_PASS && air[6](module.user,&bomb,&reply)==YR_B_PASS,
        "drop rules cleared on scenario change");
    Verify(fall(module.user,&event,&reply)==YR_B_PASS,"clear fall rules");
    in.actor.kind=YR_TECHNO_INFANTRY;
    in.type=0;
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,0,"T");
    check(YR_PARAM_DEPLOY_ALLOWED,1);
    check(YR_PARAM_DEPLOY_TYPE,1);
    in.parameter=YR_PARAM_UNDEPLOY_TYPE;
    Verify(!query(module.user,&in,&value) && indexed==6,"rebuild index, reject conversion to vehicle");
    in.type=1;
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,1,"T");
    in.parameter=YR_PARAM_DEPLOY_ALLOWED;
    Verify(!query(module.user,&in,&value),"self conversion does not grant eligibility");
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(crew(module.user,"House",0,0)==-1,"country cleared");
    phase=7;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(crew(module.user,"House",0,0)==-1 && countries==3,"old catalog declines only countries");
    module.configure(module.user,nullptr,0,-1,nullptr);
    event.stage=YR_B_VOICE;
    event.kind=YR_B_GRINDER_VOICE;
    Verify(!query(module.user,&in,&value) && voice(module.user,&event,&reply)==YR_B_PASS,"scenario reset");
#include "p01_transport.inc"
#include "p01_motion.inc"
#include "p01_boarding.inc"
    hooks->disconnect(state);
    Verify(!voice && !fall && !ui && acceptedSubscriptions>0 && unsubs==acceptedSubscriptions && !after && !word,"old prefix and unsubscribe once");
    static int multiplier=128;
    ops.projectile_link=[](const YR_ObjectRefV1* key,YR_ObjectRefV1* other,int* factor)->int32_t {
        if (key->registration!=567) return 0;
        *other={};*factor=multiplier;return 1;
    };
    static int attacks{},releases{},probes{},defense{},emitterState=YR_B_LIVE_LAYER;
    static bool accept{},shortFacts=true,nonzero=true;
    static YR_TechnoRefV1 aimed{};
    static uint64_t revision=1;
    static int rows=2,sourceId=71,sourceProbes=0;
    ordered.ordered_layer=[](int slot,YR_BLayerRecordV1* r)->int32_t {
        Verify(r && r->struct_size==sizeof(*r),"ordered row capacity");
        r->revision=revision;r->count=rows;
        if (slot==-1) return 1;
        if (slot<0 || slot>=rows) return 0;
        r->serial=slot+100;
        if (!slot) ++sourceProbes;
        const int id=slot ? 72 : sourceId;
        r->recipient={19,uint64_t(id+40),id,YR_TECHNO_UNIT};
        strcpy_s(r->name,slot ? "Fade":"Aura");
        r->state=slot ? YR_B_LIVE_LAYER : emitterState;
        return 1;
    };
    ops.override_target=[](uint64_t token,uint32_t op,const YR_TechnoRefV1* who,YR_BHouseV1 a,
        const YR_TechnoRefV1* aim,YR_BHouseV1 b)->int32_t {
        Verify(token==37 && who->id==72 && aim->id==71 && a.id==72 && b.id==71,"aura direction and owners");
        if (op==YR_B_OVERRIDE_ATTACK) {
            ++attacks;
            if (!accept || aimed.id) return YR_SIM_REJECTED;
            aimed=*aim;
        } else {
            Verify(op==YR_B_RELEASE_ATTACK && aimed.id==71,"release only matching target");
            ++releases;aimed={};
        }
        YR_BEventV1 write{sizeof(write)};
        write.stage=YR_B_TARGET_WRITE;write.actor=*who;write.target=aimed;
        air[22](module.user,&write,nullptr);
        after(module.user,token,200);
        return YR_SIM_SAMPLED;
    };
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1*)->int32_t {return 0;};
    static int tries{},debits{},payment{},suppressed{},winner{};
    ops.harvest_cell=[](uint64_t token,YR_BHarvestV1* io)->int32_t {
        Verify(token==93 && io->levels==3 && io->x==1 && io->y==2 && io->multiplier==.5,"owner tile request");
        ++tries;
        if (suppressed==2) return YR_SIM_REJECTED;
        if (suppressed==3 && winner) return YR_SIM_EXPIRED;
        if (io->ore!=2) return YR_SIM_EXPIRED;
        YR_BEventV1 q{sizeof(q)};
        q.stage=YR_B_HARVEST_QUOTE;q.type_index=2;q.owner=io->owner;q.actor=io->actor;
        q.original=2;q.position={1,2,0};
        q.data.harvest={3,2,5,1,100,.5,.5,0};
        YR_BReplyV1 r{sizeof(r)};
        q.actor.registration++;
        Verify(air[47](module.user,&q,&r)==YR_B_PASS,"unrelated debit");
        q.actor=io->actor;
        q.data.harvest.price=0;
        Verify(air[47](module.user,&q,&r)==YR_B_SET && r.value==2,"refuse invalid price");
        q.data.harvest.price=5;
        Verify(air[47](module.user,&q,&r)==YR_B_SET && r.value==1 && r.dx==2,"bounded quote");
        Verify(r.dy==8,"N117 old provider uses combined purifiers");
        q.kind=YR_B_HARVEST_REAL;q.instance=0;
        Verify(air[47](module.user,&q,&r)==YR_B_SET && r.value==1 && r.dy==5,
            "N117 AI-only credit excluded");
        q.instance=-1;
        Verify(air[47](module.user,&q,&r)==YR_B_SET && r.value==2,"N117 negative real count refused");
        q.instance=1;q.data.harvest.purifiers=4;
        Verify(air[47](module.user,&q,&r)==YR_B_SET && r.value==1 && r.dy==8 && r.dx==2,
            "N117 effective count retains non-AI bonus once");
        if (suppressed==3) winner=io->actor.id;
        payment=r.dy;++debits;io->credits=payment;io->taken=r.dx;return YR_SIM_SAMPLED;
    };
    static int aux{},neg{},queries{};
    ops.prerequisite=[](YR_BHouseV1 owner,int kind,int index,YR_BPrerequisiteV1* out)->int32_t {
        ++queries;
        if (owner.generation!=6) return -1;
        if (kind==YR_TECHNO_BUILDING && index==0) out->virtual_count=aux==1;
        if (kind==YR_TECHNO_INFANTRY && index==1) out->owned=aux==2;
        if (kind==YR_TECHNO_UNIT && index==0) out->owned=neg;
        return 1;
    };
    static int sampleMode{},sampleReads{};
    ops.air_sample=[](YR_BHouseV1 viewer,int region,int ordinal,YR_BAirSampleV1* item)->int32_t {
        if (region==-1) {
            Verify(viewer.generation==6 && !ordinal && item && item->struct_size==sizeof(*item) &&
                item->actor.id==49 && item->actor.kind==YR_TECHNO_INFANTRY &&
                item->actor.generation==6 && item->actor.registration==149,
                "N054 direct lookup by live reference");
            ++sampleReads;
            item->x=6;item->y=5;
            item->allied=sampleMode==6;item->cloaked=sampleMode==7;
            if (sampleMode==8) return -1;
            if (sampleMode==9) ++item->actor.registration;
            if (sampleMode==10) item->struct_size=0;
            return sampleMode==5 ? 0:1;
        }
        Verify(viewer.generation==6 && unsigned(region)<400,"air sample bounds");
        ++sampleReads;
        if (region==399 && sampleMode==2) return -1;
        if (ordinal==-1) return region==0 ? 8 : 0;
        Verify(region==0 && unsigned(ordinal)<8 && item && item->struct_size==sizeof(*item),"air sample read");
        constexpr int xs[]={11,11,6,7,7,6,6,6};
        item->x=xs[ordinal];item->y=ordinal==4 ? 6:5;
        item->cloaked=ordinal==5;item->allied=ordinal==6 || sampleMode==1;
        if (sampleMode>=4 && ordinal==0) item->actor={6,148,48,YR_TECHNO_INFANTRY};
        if (sampleMode==3 && ordinal==1) item->x=6;
        return ordinal==7 ? 0:1;
    };
    ops.struct_size=sizeof(ordered);
    static bool inactive=false;
    static int surfaceReads=0,markX=180;
    ops.tactics=[](const YR_TechnoRefV1* a,const YR_TechnoRefV1*,uint32_t,int,YR_BTacticsV1* q)->int32_t {
        Verify(q->struct_size==sizeof(YR_BRouteFactsV1),"virtual pose");
        auto& v=*reinterpret_cast<YR_BRouteFactsV1*>(q);
        q->unit_id=a->id;q->disabled=inactive && a->id==19;
        v.origin={a->id==19 ? 10 : markX,10,0};return 1;
    };
    ops.surface=[](uint64_t g,YR_BPointV1 p,YR_BSurfaceV1* v)->int32_t {
        ++surfaceReads;
        if (g!=19 || p.x<0) return 0;
        v->height=p.x>=210 ? 700 : 8;
        v->bridge=p.x<100;v->deck=200;return 1;
    };
    static int facingModes[3]{-1,-1,-1};
    actions.initial_facing=[](int32_t i,int32_t mode)->int32_t {
        if (i>=29 && i<=31) facingModes[i-29]=mode;
        return 1;
    };
    static int parasiteCount;
    static YR_ParasiteV1 parasiteRows[3];
    actions.parasite=[](const YR_ParasiteV1* row)->int32_t {
        Verify(row && row->struct_size==sizeof(*row) && parasiteCount<3,"parasite configure row");
        parasiteRows[parasiteCount++]=*row;return 1;
    };
    phase=8;
    ops.step=[](const YR_TechnoRefV1*,YR_BHouseV1,YR_BPointV1,YR_BShiftProbeV1*)->int32_t{return 0;};
    sync.submit=[](uint32_t event,const uint8_t* data,uint32_t n)->int32_t {
        Verify(event==2 && !data && !n,"house order submits no client payload");
        ++repairSubmits;
        return acceptRepair ? YR_SIM_QUEUED : YR_SIM_DENIED;
    };
    ops.members=[](uint64_t,YR_BPointV1,int,YR_BMemberV1*,uint32_t,uint32_t)->int32_t{return 0;};
    ops.field_hit=[](uint64_t,const YR_BFieldHitV1*,int*)->int32_t{return YR_SIM_DENIED;};
    ops.refresh_light=[](uint64_t,uint64_t,int,int)->int32_t{return YR_SIM_SAMPLED;};
    static YR_AnimationPlanV1 placePlan{};
    static YR_AnimationResultV1 placeReceipt{};
    actions.animation_placement=[](uint64_t key,YR_AnimationPlanV1 a,YR_AnimationResultV1 b)->int32_t {
        Verify(key==module.key && a && b,"N008 registered after subscribe");
        ++placementCalls;placePlan=a;placeReceipt=b;return 1;
    };
    static int sightReads{},viewerMode=-1;
    reader.read_house=[](uint64_t generation,int32_t slot,int32_t id,YR_OwnerInfoV1* out)->int32_t {
        ++sightReads;
        if (generation!=19 || slot!=2 || id!=22 || viewerMode<0) return YR_TECHNO_EXPIRED;
        out->id=viewerMode==2 ? 44 : id;out->slot=viewerMode==3 ? 3 : slot;
        out->flags=viewerMode ? YR_OWNER_PASSIVE : YR_OWNER_NEUTRAL_ID;
        return YR_TECHNO_OK;
    };
    sync.submit_selection=[](uint32_t cmd,const uint8_t* data,uint32_t n)->int32_t {
        Verify(cmd==3 && !n && !data,"U034 selection only");++queuedReload;return 1;
    };
    ops.magazine=[](uint64_t token,const YR_TechnoRefV1* ref,YR_BMagazineV1* out)->int32_t {
        Verify(token==37 && ref->id==109 && out->struct_size==sizeof(*out),"manual ammo sampling");
        ++reads;
        if (reloadMutation==3 && reads==2) return YR_SIM_EXPIRED;
        *out=magazine;return YR_SIM_SAMPLED;
    };
    ops.set_ammo=[](uint64_t token,const YR_BMagazineV1* a,int rounds,uint32_t flags)->int32_t {
        Verify(token==37 && !rounds && a->rounds==magazine.rounds,"manual ammo commit");
        ++wroteAmmo;lastFlags=flags;return YR_SIM_SAMPLED;
    };
    ops.detonate=[](uint64_t token,const YR_BPayloadV1* p,int projectile,int current)->int32_t {
        Verify(token==37 && current==1 && projectile==2 && p->index==7 && p->action==YR_B_SPLASH &&
            p->damage==magazine.rounds && p->source.id==109 && p->position.x==700,"X118 pre-reload detonation");
        ++explosions;
        if (reloadMutation==1) ++magazine.owner.id;
        if (reloadMutation==2) --magazine.rounds;
        return reloadMutation==4 ? YR_SIM_REJECTED:YR_SIM_SAMPLED;
    };
    retirement.watch_retirement=[](uint64_t key,YR_RetiredV1 cb)->int32_t {
        Verify(key==module.key && cb && after,"retirement subscription after activation");
        if (++registrations!=1) return 0;
        onRetire=cb;return 1;
    };
    quickTable.quick_quote=[](YR_QuickReceiptV1 receipt,YR_QuickQuoteFnV1 quote,void* user)->int32_t {
        Verify(receipt && user==module.user && quote,"complete paired cash binding");
        cashQuote=quote;return 1;
    };
    actions.struct_size=sizeof(quickTable);
    Verify(!hooks->connect(state,&registry) && after && word && onRetire,"stateful activation");
    onRetire(module.user,72);
    Verify(!word(module.user),"retirement before cargo binding");
    #include "super_cadence.inc"
    #include "ai_entry.inc"
#include "b2_voice.inc"
#include "b2_sight.inc"
    #include "team_delay.inc"
    #include "recruitment.inc"
    std::vector<uint8_t> withFalling,withJammer,withGrinder,withHistory,withMeals,withDelay;
    #include "weapon_history.inc"
    #include "manual_reload.inc"
    #include "weapon_signals.inc"
    #include "shot_actions.inc"
    #include "delayed_fire.inc"
    #include "multi_slot.inc"
    #include "revenge.inc"
#include "b2_radar.inc"
    #include "campaign_settings.inc"
#include "b2_alert.inc"
    #include "insignia.inc"
    #include "parallel_lines.inc"
    #include "map_action_policy.inc"
    {
        auto oldActor=ops.actor;
        ops.actor=[](const YR_TechnoRefV1*,int slot,YR_BActorV1* base)->int32_t {
            Verify(slot==-1 && base->struct_size==sizeof(YR_BActorStateV1),"eater actor state");
            auto& a=*reinterpret_cast<YR_BActorStateV1*>(base);a.active=1;a.emp=suppressed==1;
            base->strength=12;base->owner={1,2,19};base->position={300,600,0};return 1;
        };
        YR_BEventV1 e{sizeof(e)};
        e.stage=YR_B_MOTION_PLAN;e.owner={1,2,19};e.actor={19,118,32,YR_TECHNO_UNIT};e.instance=e.type_index=32;
        Verify(air[31] && mealMotion && air[47],"eater roles");
        const auto run=[&](int t,bool retire=false) {
            e.tick=t;mealMotion(module.user,&e,nullptr);mealMotion(module.user,&e,nullptr);
            if (retire) onRetire(module.user,32);
            after(module.user,93,t);
        };
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,32,"Eat");
        auto local=e;local.stage=YR_B_MOTION;
        air[31](module.user,&local,nullptr);
        mealMotion(module.user,&local,nullptr);
        after(module.user,93,0);
        Verify(!tries,"N117 local motion never authorizes a debit");
        run(1);run(1);
        Verify(debits==1 && tries==3 && payment==8,"one debit, purifier and half-up");
        run(2,true);suppressed=1;run(3);
        Verify(debits==1 && tries==3,"departed or disabled");
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,32,"EatEMP");
        run(4);
        Verify(debits==2 && tries==6,"allow under EMP");
        suppressed=2;run(5);
        Verify(debits==2 && tries==7,"no retry on refusal");
        suppressed=0;
        e.tick=6;mealMotion(module.user,&e,nullptr);
        e.data.motion.removed=1;mealMotion(module.user,&e,nullptr);
        e.data.motion.removed=0;run(6);
        Verify(tries==7,"temporary exit cancels pending meal across same-frame reentry");
        run(7);
        Verify(tries==10 && debits==3,"next frame permits one meal");
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,32,"EatOff");
        run(8);Verify(tries==10,"multi-cell plan not silently collapsed");
        #include "p02_eater.inc"
        #include "p02_delay.inc"
        ops.actor=oldActor;surfaceReads=0;
    }
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(cabin.carrier_cells==2 && cabin.rider_cells==3 && cabin.carrier_factor==1 &&
        cabin.rider_factor==0.75 && cabin.flags==(YR_CABIN_NO_EMP_FIRE|YR_CABIN_IGNORE_RANGE),"F127 phase 8 cabin native and passenger values with ignored range");
    Verify(watch && !word(module.user),"carrier configured with empty state");
    std::vector<uint8_t> withControl;
    {
        YR_BEventV1 e{sizeof(e)};
        YR_BReplyV1 answer{sizeof(answer)};
        e.actor={6,4,34,YR_TECHNO_UNIT};e.target={6,5,35,YR_TECHNO_INFANTRY};
        const auto ask=[&](int index,int stage,int kind) {
            e.stage=stage;e.kind=kind;answer.value=-2;
            return air[index] ? air[index](module.user,&e,&answer) : -1;
        };
        e.type_index=19;
        {
            auto q=e;
            const auto call=[&](int k) {return clocks[k] ? clocks[k](module.user,&q,&answer) : -1;};
            q.stage=YR_B_RECOIL;q.type_index=80;
            Verify(call(0)==YR_B_SET && !answer.value,"F164 unit suppress");
            q.actor.kind=YR_TECHNO_INFANTRY;
            Verify(call(0)==YR_B_PASS,"F164 infantry native");
            q.stage=YR_B_SEQUENCE;q.type_index=81;q.data.combat.weapon=80;
            Verify(call(1)==YR_B_SET && !answer.value,"F195 use combat weapon");
            q.data.combat.weapon=81;
            Verify(call(1)==YR_B_PASS,"F195 default reset");
            q.stage=YR_B_WEAPON_TIME;q.kind=YR_B_JITTER;q.data.scene={};q.data.scene.layer=6;
            Verify(call(2)==YR_B_SET && answer.dx==2 && answer.dy==5,"F192 host inclusive draw");
            q.type_index=80;
            Verify(call(2)==YR_B_SET && answer.dx==7 && answer.dy==7,"F192 reverse map constant");
            q.kind=YR_B_BURST_WAIT;
            Verify(call(2)==YR_B_SET && !answer.dx && !answer.dy,"N171 first wait zero");
            q.data.scene.frame=1;
            Verify(call(2)==YR_B_PASS,"N171 negative native");
            q.data.scene.frame=4;
            Verify(call(2)==YR_B_SET && answer.dx==6 && answer.dy==6,"N171 repeat last valid layer");
            q.data.scene.frame=5;
            Verify(call(2)==YR_B_PASS,"N171 no final wait");
            q.kind=YR_B_JITTER;q.type_index=0;
            Verify(call(2)==YR_B_PASS,"F192 unknown ID");
            q.type_index=80;q.actor.generation=0;
            Verify(call(2)==YR_B_PASS,"weapon clock stale");
            const auto saved=e;
            e.instance=80;
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_FRIENDLY)==YR_B_SET && answer.value,"F189 allied weapon override");
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_CURSOR)==YR_B_SET && !answer.value,"F189 independent cursor");
            ++e.target.generation;
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_CURSOR)==YR_B_PASS,"F189 expired focus");
            e=saved;e.instance=81;
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_FRIENDLY)==YR_B_PASS,"F189 inherit unit");
            e.data.order_policy={};e.data.order_policy.projectile_name="retarc";
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_BELOW)==YR_B_SET && answer.value==1,"N035 sensed target AU");
            e.data.order_policy.projectile_name="other";
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_BELOW)==YR_B_PASS,"N035 wrong projectile");
            auto previous=ops.actor;
            ops.actor=[](const YR_TechnoRefV1*,int slot,YR_BActorV1* a)->int32_t {
                a->weapon=80+slot;a->strength=10;return 1;
            };
            e.target={};e.instance=-1;
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_SCAN_BELOW)==YR_B_SET && answer.value==1,"N035 second slot");
            ops.actor=nullptr;
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_SCAN_BELOW)==YR_B_PASS,"N035 unsupported actor query");
            ops.actor=previous;
            e.data.order_policy.context=-2;e.data.order_policy.human=1;
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_WALL)==YR_B_SET && answer.value==1,"X054 player gate");
            e.data.order_policy.human=0;
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_WALL)==YR_B_PASS,"X054 preserve AI difficulty");
            e.instance=81;e.data.order_policy.context=3;
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_WALL)==YR_B_SET && !answer.value,"X054 warhead veto");
            e.instance=80;
            Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_WALL)==YR_B_SET && answer.value==1,"X054 score mode");
            e=saved;
        }
        {
            auto q=e;q.stage=YR_B_SEARCH;q.data.search={};
            q.actor={6,4,34,YR_TECHNO_UNIT};q.target={6,5,35,YR_TECHNO_INFANTRY};
            auto& v=q.data.search;v.type_name="t";
            auto check=[&](int kind,int n) {
                q.kind=kind;
                return scoreHook && scoreHook(module.user,&q,&answer)==YR_B_SET && answer.value==n;
            };
            v.zone=2;v.target_zone=4;
            Verify(check(YR_B_SEARCH_ZONE,2),"F102 cross-zone placement");
            v.target_zone=2;
            Verify(scoreHook(module.user,&q,&answer)==YR_B_PASS,"F102 same zone");
            q.instance=0;v.mission=11;v.configured=3000;
            Verify(check(YR_B_SEARCH_RANGE,1152),"F136 area guard cells");
            q.instance=1;
            Verify(check(YR_B_SEARCH_RANGE,2304),"F136 doubled");
            v.mission=0;q.original=4096;
            Verify(check(YR_B_SEARCH_RANGE,5120),"F136 custom cap");
            q.instance=2;v.configured=512;
            Verify(check(YR_B_SEARCH_RANGE,1792),"F136 patrol");
            Verify(check(YR_B_SEARCH_REQUEST,5),"N091 only request forward range");
            v.in_range=1;v.distance=512;v.bearing=2;v.secondary=65534;v.turret=1;
            Verify(check(YR_B_SEARCH_BONUS,10),"N091 wrap and range");
            v.in_range=0;
            Verify(check(YR_B_SEARCH_BONUS,-2),"N091 signed bonus");
            q.original=23;v.bearing=8192;v.secondary=0;v.primary=32768;
            Verify(check(YR_B_SEARCH_FINAL,46),"X058 exact boundary");
            ++v.bearing;
            Verify(check(YR_B_SEARCH_FINAL,34),"X058 unsorted step and truncation");
            v.bearing=32768;
            Verify(check(YR_B_SEARCH_FINAL,0),"X058 veto");
            q.target.generation=0;
            Verify(scoreHook(module.user,&q,&answer)==YR_B_PASS,"score expired target");
#include "p05_crush.inc"
#include "p05_turn.inc"
#include "p05_score.inc"
#include "p05_range.inc"
#include "p05_weapon.inc"
#include "p05_guard.inc"
#include "p05_filter.inc"
#include "p05_area.inc"
#include "p05_secondary.inc"
        }
        Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_PSYCHIC)==YR_B_SET && !answer.value,"psychic sensor veto");
        Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_KEEP_LOCK)==YR_B_SET && answer.value==1,"retain live beam");
        {
            const auto old=e;
            e.stage=YR_B_SCAN_INITIAL;e.data.scan={0,14};
            e.owner={2,41,e.actor.generation+1};answer.value=71;
            Verify(scanInitial && scanInitial(module.user,&e,&answer)==YR_B_PASS && answer.value==71,
                "F123 stale owner does not request a draw");
            e.owner.generation=e.actor.generation;
            Verify(scanInitial && scanDelay && scanInitial(module.user,&e,&answer)==YR_B_SET &&
                answer.value==1,"F123 AI gets 45 plus host draw");
            e.data.scan.human=1;
            Verify(scanInitial(module.user,&e,&answer)==YR_B_SET && answer.value==2,
                "F123 excluded player consumes only host draw");
            e.stage=YR_B_SCAN_DELAY;e.data.cycle={};
            auto& cycle=e.data.cycle;
            cycle.jitter=2;
            ++e.owner.generation;answer.value=71;
            Verify(scanDelay(module.user,&e,&answer)==YR_B_PASS && answer.value==71,
                "F135 stale owner preserves native timer");
            --e.owner.generation;
            Verify(scanDelay(module.user,&e,&answer)==YR_B_SET && answer.value==7,"F135 normal AI");
            cycle.human=cycle.area=1;
            Verify(scanDelay(module.user,&e,&answer)==YR_B_SET && answer.value==25,"F135 guard player");
            cycle.attack_move=1;
            Verify(scanDelay(module.user,&e,&answer)==YR_B_SET && answer.value==2,"F135 attack move wins, explicit zero");
            cycle.jitter=-1;answer.value=71;
            Verify(scanDelay(module.user,&e,&answer)==YR_B_PASS && answer.value==71,"invalid jitter");
            cycle.jitter=0;e.type_index=456;
            Verify(scanDelay(module.user,&e,&answer)==YR_B_PASS,"unbound type");
            e=old;
            const auto query=[&](int id){return ask(7,YR_B_ORDER_POLICY,id);};
            auto& q=e.data.order_policy;
            q={};q.human=1;q.firing=1;
            Verify(query(YR_B_POLICY_FOLLOW_SELF)==YR_B_SET && answer.value==1,"X026 mobile focus");
            Verify(query(YR_B_POLICY_PURSUIT)==YR_B_SET && answer.value==0,"X053 player pursuit disabled");
            Verify(query(YR_B_POLICY_STRAY)==YR_B_SET && answer.value==384,"X053 mobile distance");
            e.target.kind=YR_TECHNO_BUILDING;
            Verify(query(YR_B_POLICY_FOLLOW_SELF)==YR_B_PASS && query(YR_B_POLICY_STRAY)==YR_B_SET &&
                answer.value==1024,"X053 fixed focus inherits general, no mobile override");
            ++e.target.generation;
            Verify(query(YR_B_POLICY_STRAY)==YR_B_PASS && answer.value==-2,"X053 stale focus");
            e.target={};q.human=0;q.context=YR_B_SCAN_STOP;
            Verify(query(YR_B_POLICY_PURSUIT)==YR_B_PASS && query(YR_B_POLICY_RESCAN)==YR_B_PASS,
                "AI pursuit override, no player rescan");
            q.human=1;
            Verify(query(YR_B_POLICY_RESCAN)==YR_B_SET && answer.value==1,"X055 stop rescan");
            const auto savedOwner=e.owner;
            e.owner={2,41,e.actor.generation+1};q.context=YR_B_SCAN_MOVE;
            Verify(query(YR_B_POLICY_RESCAN)==YR_B_PASS && answer.value==-2,"X055 stale owner on move");
            q.context=YR_B_SCAN_ATTACK_LOST;
            Verify(query(YR_B_POLICY_RESCAN)==YR_B_PASS && answer.value==-2,"X055 stale owner on loss");
            e.owner.generation=e.actor.generation;
            Verify(query(YR_B_POLICY_RESCAN)==YR_B_SET && answer.value==1,"X055 matching owner on loss");
            e.owner=savedOwner;
            q.context=YR_B_SCAN_DAMAGED;
            Verify(query(YR_B_POLICY_RESCAN)==YR_B_PASS,"X055 unsupported damage timing");
            module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,33,"Eng");
            e.actor.kind=YR_TECHNO_INFANTRY;e.type_index=33;q.context=YR_B_SCAN_MOVE;
            Verify(query(YR_B_POLICY_ENGINEER)==YR_B_SET && answer.value==1 &&
                query(YR_B_POLICY_RESCAN)==YR_B_PASS,"X015 engineer, X055 explicit exclusion");
            module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,33,"Other");
            Verify(query(YR_B_POLICY_ENGINEER)==YR_B_PASS && query(YR_B_POLICY_RESCAN)==YR_B_SET,
                "rebind removes engineer and exclusion");
            e=old;
        }
        const auto focus=e.target;
        e.target=e.actor;
        Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_KEEP_LOCK)==YR_B_PASS,"never retain a self beam");
        e.target=focus;++e.target.generation;
        Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_KEEP_LOCK)==YR_B_PASS,"expired beam target");
        e.target=focus;
        auto facts=in;facts.type=19;facts.actor=e.actor;
        const auto param=[&](int key,int want) {
            int result=-1;
            facts.parameter=key;
            Verify(query(module.user,&facts,&result)==1 && result==want,"warp property");
        };
        param(YR_PARAM_WARP_TRIGGER,1);param(YR_PARAM_WARP_FACTOR,1);
        param(YR_PARAM_WARP_MIN_DISTANCE,512);param(YR_PARAM_WARP_MIN_TICKS,4);
        param(YR_PARAM_WARP_PRE_TICKS,30);param(YR_PARAM_WARP_SPHERE_TICKS,15);
        param(YR_PARAM_WARP_CLEAR_TICKS,10);param(YR_PARAM_KEEP_WARP_CELLS,8);
        param(YR_PARAM_OPEN_WARP_CELLS,6);
        YR_WarpStageV1 w{sizeof(w),YR_WARP_IN,e.actor,19,0,90,0,0,0,511,512,-1};
        YR_WarpEffectV1 result{sizeof(result)};
        Verify(warp && warp(module.user,&w,&result) && result.weapon==1 && result.choices==3 &&
            result.flags==YR_WARP_DAMAGE_CELLS && result.animation==-1,"short arrival and request");
        w.choice=1;
        Verify(warp(module.user,&w,&result) && result.animation==0 && result.weapon==1 &&
            result.choices==3 && result.flags==YR_WARP_DAMAGE_CELLS,"apply ticket only");
        w.choice=3;
        Verify(!warp(module.user,&w,&result) && result.animation==0,"reject invalid ticket");
        w.choice=0;result.weapon=0;
        Verify(!warp(module.user,&w,&result) && result.animation==0,"nested weapon mismatch declines ticket");
        result.weapon=1;w.actor.id=0;
        Verify(!warp(module.user,&w,&result),"missing warp actor");
        w.actor=e.actor;w.frame=-1;
        Verify(!warp(module.user,&w,&result),"invalid warp frame");
        w.frame=90;w.distance=512;w.choice=-1;
        Verify(warp(module.user,&w,&result) && result.weapon==0,"threshold uses regular weapon");
        w.stage=YR_WARP_OUT;
        Verify(warp(module.user,&w,&result) && !result.flags && !result.weapon && !result.animation,"departure");
        w.stage=YR_SHIFT_OUT;
        Verify(warp(module.user,&w,&result) && result.weapon==-1 && result.animation==1,"shift override");
        w.stage=YR_SHIFT_IN;
        Verify(warp(module.user,&w,&result) && result.weapon==-1 && result.choices==3 && !result.flags,"shift fallback");
        w.stage=YR_WARP_AWAY;
        Verify(warp(module.user,&w,&result) && result.animation==1 && result.weapon==-1,"warp away target");
        w.struct_size--;
        Verify(!warp(module.user,&w,&result),"short warp stage");
        e.actor.kind=YR_TECHNO_INFANTRY;
        Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_PSYCHIC)==YR_B_PASS,"sensor other type");
        e.actor.kind=YR_TECHNO_UNIT;
        e.data.order_policy.controlled=1;
        e.target.id=0;
        Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_CONTROLLED)==YR_B_PASS,"missing controlled target");
        e.target=focus;
        Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_CONTROLLED)==YR_B_SET && !answer.value,"skip MC exception");
        e.target.generation++;
        Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_CONTROLLED)==YR_B_PASS,"stale controlled focus");
        e.target.generation--;
        Verify(ask(7,YR_B_ORDER_POLICY,YR_B_POLICY_BERZERK)==YR_B_SET && answer.value==11,"frenzy mission");
        e.type_index=19;e.data.unit_rule={0,1,11};
        Verify(ask(12,YR_B_UNIT_RULE,YR_B_RULE_FRENZY_NAV)==YR_B_SET && answer.value==1,"clear route");
        e.data.unit_rule.a=15;
        Verify(ask(12,YR_B_UNIT_RULE,YR_B_RULE_FRENZY_NAV)==YR_B_PASS,"other order");
        for (int mask=0;mask<4;++mask) {
            e.data.unit_rule={0,1,mask&1,mask>>1,1,1};
            Verify(ask(12,YR_B_UNIT_RULE,YR_B_RULE_PURSUIT)==YR_B_SET && answer.value==(mask!=3),"pursuit stop");
        }
        {
            const auto saved=e;
            e.original=e.current=0;e.data.unit_rule={0,1,1};
            Verify(ask(12,YR_B_UNIT_RULE,YR_B_RULE_STOP_APPROACH)==YR_B_SET && answer.value==1,
                "F127 ignore passenger range allows stopping a loaded carrier");
            e.data.unit_rule.a=0;
            Verify(ask(12,YR_B_UNIT_RULE,YR_B_RULE_STOP_APPROACH)==YR_B_PASS && answer.value==-2,
                "F127 empty carrier leaves native stop unchanged");
            e.data.unit_rule.a=1;e.type_index=18;
            Verify(ask(12,YR_B_UNIT_RULE,YR_B_RULE_STOP_APPROACH)==YR_B_PASS && answer.value==-2,
                "F127 loaded carrier still considers passengers by default");
            e=saved;
        }
        e.type_index=18;
        Verify(ask(12,YR_B_UNIT_RULE,YR_B_RULE_PURSUIT)==YR_B_PASS,"unconfigured type");
        e.actor={};e.type_index=91;e.data.hit_policy={};
        for (int i=0;i<4;++i) {
            e.data.hit_policy.relation=uint8_t(i);
            const bool allow=i==1 || i==2;
            Verify(ask(36,YR_B_HIT_POLICY,YR_B_POLICY_RECEIVE)==(allow ? YR_B_SET:YR_B_PASS) &&
                (!allow || answer.value==YR_B_POLICY_ALLIED),"psychedelic relations");
        }
        e.data.hit_policy.relation=2;
        Verify(ask(36,YR_B_HIT_POLICY,YR_B_POLICY_AREA)==YR_B_PASS,"area unchanged");
        e.owner={2,3,e.target.generation+1};
        Verify(ask(36,YR_B_HIT_POLICY,YR_B_POLICY_RECEIVE)==YR_B_PASS,"stale house cannot alter allied damage");
        e.owner.generation=e.target.generation;
        Verify(ask(36,YR_B_HIT_POLICY,YR_B_POLICY_RECEIVE)==YR_B_SET,"projectile outlives source");
        e.owner={};
        e.type_index=90;
        // Mark explicitly restricts AffectsVeterancy to Veteran, ELITE.
        // Mix Hooks.ReceiveDamage.cpp checks it even on forced receipts.
        Verify(ask(36,YR_B_HIT_POLICY,YR_B_POLICY_RECEIVE)==YR_B_SET && answer.value==YR_B_POLICY_DENY &&
            ask(36,YR_B_HIT_POLICY,YR_B_POLICY_AREA)==YR_B_SET && answer.value==YR_B_POLICY_DENY,
            "Mark rejects rookie before shield or hull damage");
        e.data.hit_policy.rank=1;
        Verify(ask(36,YR_B_HIT_POLICY,YR_B_POLICY_RECEIVE)==YR_B_PASS,"ordinary allied hit");
        e.data.hit_policy.rank=2;
        Verify(ask(36,YR_B_HIT_POLICY,YR_B_POLICY_RECEIVE)==YR_B_PASS,"Mark admits elite as well as veteran");
        e.data.hit_policy.rank=0;
        e.instance=1;e.data.hit_policy.amount=-1;
        Verify(ask(45,YR_B_PROTECTION,YR_B_FORCE)==YR_B_SET && answer.value==-1,"block force healing");
        Verify(ask(45,YR_B_PROTECTION,YR_B_IRON)==YR_B_SET && answer.value==1,"iron healing allowed");
        e.actor=e.target;++e.actor.generation;
        Verify(ask(45,YR_B_PROTECTION,YR_B_IRON)==YR_B_PASS,"foreign projectile cannot penetrate");
        e.actor={};
        e.type_index=91;
        Verify(ask(45,YR_B_PROTECTION,YR_B_FORCE)==YR_B_PASS,"unset healing");
        e.instance=0;e.type_index=92;e.data.hit_policy.amount=20;
        Verify(ask(45,YR_B_PROTECTION,YR_B_FORCE)==YR_B_SET && answer.value==1,"inherit iron at impact");
        e.type_index=90;
        Verify(ask(45,YR_B_PROTECTION,YR_B_FORCE)==YR_B_PASS,"normal force protection");
        e.data.hit_policy.amount=0;
        Verify(ask(45,YR_B_PROTECTION,YR_B_FORCE)==YR_B_PASS,"zero is not healing");
        const auto oldActor=ops.actor;
        const auto oldFacts=ops.target_facts;
        static int detail=1,releaseRank=0;
        static bool capturedForRing=false;
        ops.actor=[](const YR_TechnoRefV1* ref,int,YR_BActorV1* r)->int32_t {
            if (ref->registration!=5 || r->struct_size!=sizeof(YR_BActorStateV1)) return 0;
            r->owner=capturedForRing ? YR_BHouseV1{1,22,6} : YR_BHouseV1{2,23,6};r->strength=60;
            auto& a=*reinterpret_cast<YR_BActorStateV1*>(r);
            a.active=1;a.maximum=100;a.rank=releaseRank;return 1;
        };
        ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1* r)->int32_t {
            r->owner={2,23,6};
            if (detail<0) r->struct_size=sizeof(*r);
            else reinterpret_cast<YR_BTargetDetailsV1*>(r)->verses_nonzero=detail;
            return 1;
        };
        e.owner={1,22,6};e.data.hit_policy.victim={2,23,6};
        const auto oldFlags=ownerFlags;
        releaseRank=0;ownerFlags=0;
        Verify(ask(38,YR_B_HIT_CHANGE,1)==YR_B_PASS,"exclude rookie");
        releaseRank=1;ownerFlags=YR_OWNER_NEUTRAL_ID;
        Verify(ask(38,YR_B_HIT_CHANGE,1)==YR_B_PASS,"exclude neutral");
        ownerFlags=0;
        Verify(ask(38,YR_B_HIT_CHANGE,1)==YR_B_SET && answer.value==2,"permanent capture");
        ownerFlags=oldFlags;
        Verify(ask(38,YR_B_HIT_CHANGE,2)==YR_B_PASS,"no permanent ring before transfer or after reversal");
        capturedForRing=true;
        Verify(ask(38,YR_B_HIT_CHANGE,2)==YR_B_SET && answer.value==1,"custom permanent ring");
#include "b2_hits.inc"
#include "p04_capture.inc"
        Verify(ask(38,YR_B_HIT_CHANGE,3)==YR_B_PASS,"no conversion");
        e.data.hit_policy.amount=1;
        Verify(ask(39,YR_B_PARASITE_EXIT,15)==YR_B_SET && answer.value==1,"explicit expulsion");
        e.type_index=91;
        Verify(ask(38,YR_B_HIT_CHANGE,1)==YR_B_PASS,"no stale recapture");
        Verify(ask(37,YR_B_HIT_RELEASE,7)==YR_B_SET && answer.value==15,"release and disguise");
        Verify(ask(37,YR_B_HIT_RELEASE,6)==YR_B_SET && answer.value==6,"quiet only on victim");
        detail=0;
        Verify(ask(37,YR_B_HIT_RELEASE,7)==YR_B_PASS,"zero verses");
        detail=-1;
        Verify(ask(37,YR_B_HIT_RELEASE,7)==YR_B_PASS,"short facts");
        detail=1;e.target.registration++;
        Verify(ask(37,YR_B_HIT_RELEASE,7)==YR_B_PASS,"retired target");
        e.target.registration--;e.instance=0;
        Verify(ask(39,YR_B_PARASITE_EXIT,15)==YR_B_SET && !answer.value,"positive damage default");
        e.data.hit_policy.amount=-1;
        Verify(ask(39,YR_B_PARASITE_EXIT,15)==YR_B_SET && answer.value==1,"allowed parasite");
        const auto victimID=e.target.id;e.target.id=0;
        Verify(ask(39,YR_B_PARASITE_EXIT,15)==YR_B_PASS &&
            ask(37,YR_B_HIT_RELEASE,7)==YR_B_PASS,"invalid target cannot expel or reveal");
        e.target.id=victimID;
        Verify(ask(39,YR_B_PARASITE_EXIT,1)==YR_B_SET && !answer.value,"same index different type");
        e.instance=1;
        Verify(ask(39,YR_B_PARASITE_EXIT,15)==YR_B_SET && !answer.value,"deny wins");
        e.type_index=92;e.instance=0;
        Verify(ask(37,YR_B_HIT_RELEASE,7)==YR_B_SET && answer.value==YR_B_FREE_CONTROLLED,"controller only");
        Verify(ask(37,YR_B_HIT_RELEASE,1)==YR_B_PASS,"no victim release or quiet flag");
        Verify(ask(38,YR_B_HIT_CHANGE,3)==YR_B_SET && answer.value==1,"enemy wildcard before exact");
        {
            const auto hit=e;
            e.owner.slot=-1;
            Verify(ask(38,YR_B_HIT_CHANGE,3)==YR_B_PASS,"N139 malformed source house cannot change type");
            e=hit;
            e.target.kind=YR_TECHNO_BUILDING;
            Verify(ask(38,YR_B_HIT_CHANGE,3)==YR_B_PASS,"N139 building is not a mobile conversion");
            e=hit;
        }
        e.instance=1;
        Verify(ask(38,YR_B_HIT_CHANGE,3)==YR_B_PASS,"wildcard consumed without change");
        e.instance=0;detail=0;
        Verify(ask(38,YR_B_HIT_CHANGE,3)==YR_B_PASS,"conversion checks verses");
        ops.actor=oldActor;ops.target_facts=oldFacts;
        #include "super_notice.inc"
        #include "air_cluster.inc"
        #include "pulse_slot.inc"
        #include "super_plans.inc"
        e.type_index=0;e.data.scene={};
        Verify(ask(40,YR_B_DELIVERY,1)==YR_B_SET && answer.value==1,"legacy overrides zero category");
        e.data.scene.flags=4|8|2;
        Verify(ask(40,YR_B_DELIVERY,2)==YR_B_SET && answer.value==1,"owner even in cargo");
        e.data.scene.resource=1;e.data.scene.flags=8;
        Verify(ask(40,YR_B_DELIVERY,2)==YR_B_PASS,"new audience wins");
        e.data.scene.flags=0;
        Verify(ask(40,YR_B_DELIVERY,2)==YR_B_SET && answer.value==0,"enemy conversion to index zero");
#include "p04_convert.inc"
        const auto priorTarget=e.target;
        e.target.id=0;
        Verify(ask(40,YR_B_DELIVERY,2)==YR_B_PASS,"invalid superweapon conversion target");
        e.target=priorTarget;
        e.target.kind=YR_TECHNO_UNIT;
        Verify(ask(40,YR_B_DELIVERY,2)==YR_B_PASS,"cross class rejected");
        Verify(ask(40,YR_B_DELIVERY,10)==YR_B_PASS,"no wreck handling");
        e.type_index=1;
        Verify(ask(40,YR_B_DELIVERY,1)==YR_B_PASS,"map reset and gap stop");
        e.type_index=2;
        Verify(ask(40,YR_B_DELIVERY,1)==YR_B_PASS,"invalid source cannot become wildcard");
        e={sizeof(e)};
        const YR_TechnoRefV1 first{19,142,42,YR_TECHNO_UNIT},second{19,143,43,YR_TECHNO_UNIT};
        e.actor=first;e.target={19,119,19,YR_TECHNO_UNIT};
        e.instance=19;e.type_index=23;e.tick=100;e.owner={1,61,19};
        auto& ctl=e.data.control;
        ctl.capacity=4;ctl.next_capacity=1;
        Verify(ask(41,YR_B_CONTROL_RULE,YR_B_CONTROL_RESET)==YR_B_SET && answer.value==1,"reset prior type");
        ctl.capacity=0;ctl.count=1;
        Verify(ask(41,YR_B_CONTROL_RULE,YR_B_CONTROL_RESET)==YR_B_PASS,"cannot create manager over live links");
        ctl.count=0;
        Verify(ask(41,YR_B_CONTROL_RULE,YR_B_CONTROL_RESET)==YR_B_SET,"create manager on conversion");
        ctl.next_capacity=0;
        Verify(ask(41,YR_B_CONTROL_RULE,YR_B_CONTROL_RESET)==YR_B_PASS,"no manager on either side");
        ctl.capacity=4;
        Verify(ask(41,YR_B_CONTROL_RULE,YR_B_CONTROL_RESET)==YR_B_SET,"configured manager deletion");
        ctl.next_capacity=1;
        e.instance=20;
        Verify(ask(41,YR_B_CONTROL_RULE,YR_B_CONTROL_RESET)==YR_B_PASS,"unset conversion reset");
        ctl.original_owner={0,60,19};e.type_index=91;
        Verify(air[42] && ask(42,YR_B_CONTROL_CHANGE,YR_B_CONTROL_LINK)==YR_B_PASS && word(module.user),"control observed");
        const auto linked=word(module.user);
        ask(42,YR_B_CONTROL_CHANGE,YR_B_CONTROL_LINK);
        Verify(linked==word(module.user),"duplicate control link");
        e.tick=102;
        ask(42,YR_B_CONTROL_CHANGE,YR_B_CONTROL_LINK);
        Verify(linked==word(module.user),"late duplicate cannot extend threat delay");
        ctl.count=1;ctl.next_name="T";e.type_index=19;
        Verify(ask(43,YR_B_CONTROL_BUDGET,YR_B_BUDGET_COMMIT)==YR_B_SET &&
            answer.value==2 && answer.dx==3 && answer.dy==3,"weighted capture eviction");
        Verify(ask(43,YR_B_CONTROL_BUDGET,YR_B_BUDGET_TRANSFER)==YR_B_SET && answer.value==1,"transfer no eviction");
        ctl.count=0;
        Verify(ask(43,YR_B_CONTROL_BUDGET,YR_B_BUDGET_FULL)==YR_B_PASS,"unreported registered link");
        ctl.count=1;ctl.infinite=1;
        Verify(ask(43,YR_B_CONTROL_BUDGET,YR_B_BUDGET_FULL)==YR_B_PASS,"infinite manager unaffected");
        ctl.infinite=0;
        const auto captive=e.target;
        e.target=e.actor;
        Verify(ask(43,YR_B_CONTROL_BUDGET,YR_B_BUDGET_COMMIT)==YR_B_PASS &&
            word(module.user)==linked,"invalid self capture cannot trigger eviction");
        e.target=captive;
        ctl.count=2;
        Verify(ask(43,YR_B_CONTROL_BUDGET,YR_B_BUDGET_PROBE)==YR_B_PASS,"count mismatch");
        ctl.count=1;ctl.previous=first;e.actor=second;e.tick=103;e.type_index=-1;
        ask(42,YR_B_CONTROL_CHANGE,YR_B_CONTROL_MOVE);
        const auto moved=word(module.user);
        Verify(moved && moved!=linked,"move changes owner link");
        ctl.previous=second;e.actor={19,155,55,YR_TECHNO_UNIT};e.owner=ctl.original_owner;
        Verify(ask(41,YR_B_CONTROL_RULE,YR_B_CONTROL_RETURN_FIRE)==YR_B_SET && answer.value==0,"delay retained on move");
        ctl.berserk=1;
        Verify(ask(41,YR_B_CONTROL_RULE,YR_B_CONTROL_ACQUIRE)==YR_B_PASS,"berserk exempt");
        ctl.berserk=0;e.tick=110;
        Verify(ask(41,YR_B_CONTROL_RULE,YR_B_CONTROL_ACQUIRE)==YR_B_PASS,"delay exact expiry");
        e.tick=109;
        Verify(ask(41,YR_B_CONTROL_RULE,YR_B_CONTROL_ACQUIRE)==YR_B_SET && !answer.value,"last delayed tick");
        std::vector<uint8_t> block(module.state_size);
        Verify(module.save(module.user,block.data(),module.state_size) &&
            module.validate(module.user,block.data(),module.state_size) &&
            !module.validate(module.user,block.data(),Save24::Control.begin),"control schema round trip");
        auto bindControl=[](YR_SavedActorV1 r,YR_TechnoRefV1* t)->int32_t {
            *t={19,uint64_t(r.id+100),r.id,r.kind};return 1;
        };
        onRetire(module.user,43);
        Verify(!word(module.user) && module.restore(module.user,block.data(),module.state_size,bindControl) &&
            word(module.user)==moved,"control retirement/rebind");
        e.actor=first;ask(42,YR_B_CONTROL_CHANGE,YR_B_CONTROL_UNLINK);
        Verify(word(module.user)==moved,"stale unlink");
        e.actor=second;ask(42,YR_B_CONTROL_CHANGE,YR_B_CONTROL_LOST);
        Verify(!word(module.user),"control lost");
        block[Save24::Control.begin+8+20]^=1;
        Verify(!module.restore(module.user,block.data(),module.state_size,bindControl) &&
            !word(module.user),"invalid original house rejected");
        block[Save24::Control.begin+8+20]^=1;
        Verify(module.restore(module.user,block.data(),module.state_size,bindControl),"rebind after failure");
        ask(42,YR_B_CONTROL_CHANGE,YR_B_CONTROL_UNLINK);
        Verify(!word(module.user),"voluntary unlink");
        withControl=std::move(block);
#include "p04_mind.inc"
    }
#include "p05_falling.inc"
    YR_CargoNoticeV1 notice{sizeof(notice),YR_CARGO_TICK,{6,4,34,YR_TECHNO_UNIT},19,3,1,0,0};
    watch(module.user,&notice);
    const auto fingerprint=word(module.user);
    watch(module.user,&notice);
    Verify(fingerprint && fingerprint==word(module.user),"duplicate tick suppressed");
    std::vector<uint8_t> blob(module.state_size);
    Verify(module.save(module.user,blob.data(),module.state_size) &&
        module.validate(module.user,blob.data(),module.state_size) &&
        !module.validate(module.user,blob.data(),module.state_size-1),"timer save and short block");
    blob[0]^=1;
    Verify(!module.validate(module.user,blob.data(),module.state_size),"reject wrong schema");
    blob[0]^=1;
    blob.back()=1;
    Verify(!module.validate(module.user,blob.data(),module.state_size),"reject unknown tail");
    blob.back()=0;
    module.clear(module.user);
    Verify(!module.restore(module.user,blob.data(),module.state_size,
        [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t {return 0;}) && !word(module.user),"reject expired actor");
    Verify(module.restore(module.user,blob.data(),module.state_size,
        [](YR_SavedActorV1 id,YR_TechnoRefV1* actor)->int32_t {
            *actor={10,12,id.id,id.kind};
            return 1;
        }) && word(module.user)==fingerprint,"restore remapped registration and generation");
    notice.actor.generation=10;
    notice.actor.registration=12;
    notice.frame=4;
    notice.emp=1;
    watch(module.user,&notice);
    Verify(word(module.user)==fingerprint,"EMP suspends clock");
    notice.emp=0;
    notice.frame=5;
    watch(module.user,&notice);
    after(module.user,37,5);
    notice.frame=6;
    watch(module.user,&notice);
    Verify(!payments && !module.save(module.user,blob.data(),module.state_size),"never save pending effects");
    reject=true;
    after(module.user,37,6);
    Verify(!payments && word(module.user),"declined transport is not credited");
    reject=false;retire=true;
    notice.frame=7;
    watch(module.user,&notice);
    after(module.user,37,7);
    after(module.user,37,7);
    Verify(payments==1 && !word(module.user),"nested retirement and one commit");
    notice.frame=8;
    watch(module.user,&notice);
    Verify(word(module.user)!=0,"new carrier timer");
    module.clear(module.user);
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(!word(module.user),"no state across games");
    module.configure(module.user,&cfg,YR_TECHNO_AIRCRAFT,7,"Jet");
    YR_BEventV1 step{sizeof(step)};
    step.stage=YR_B_ORDER_POLICY;
    step.kind=YR_B_POLICY_STRAFE;
    step.actor={6,4,123,YR_TECHNO_AIRCRAFT};
    step.instance=81;
    step.data.order_policy.projectile_name="BOMB";
    // Parachuted BOMB cannot bind Straight. Only a successfully bound
    // trajectory suppresses default strafing, regardless of the INI name.
    Verify(air[7](module.user,&step,&reply)==YR_B_PASS,"rejected trajectory retains default strafe");
    step.data.order_policy.projectile_name="DART";
    Verify(air[7](module.user,&step,&reply)==YR_B_SET && !reply.value,"custom path blocks default strafe");
    step.instance=80;
    Verify(air[7](module.user,&step,&reply)==YR_B_SET && reply.value==1,"weapon strafe takes precedence");
    step.type_index=80;
    step.data.run={"Jet","Gun",3,0,20,1,5,2048};
    const auto fire=[&](int kind,int success,int expected) {
        step.kind=kind;
        step.stage=YR_B_AIR_RUN;
        auto& run=step.data.run;
        run.type_name="Jet";run.weapon_name="Gun";
        Verify(air[8](module.user,&step,&reply)==YR_B_SET,"prepare aircraft round");
        if (!expected) {Verify(reply.value==2,"exhausted spy");return;}
        const bool spy=kind==YR_B_RUN_SPY_ENTER || kind==YR_B_RUN_SPY_EXIT;
        Verify(reply.value==1 && reply.dx==expected && reply.dy==2 && reply.air_delay==(spy ? -1:12) &&
            reply.count==(spy ? 0 : run.burst>1 ? 6 : 7),"aircraft flags and ordinal");
        run.ordinal=reply.dx;run.total=reply.dy;run.flags=reply.count;
        run.type_name=run.weapon_name=nullptr;
        step.stage=YR_B_AIR_RUN_RESULT;step.original=success;
        air[9](module.user,&step,&reply);
    };
    fire(YR_B_RUN_FIRST,0,1);
    Verify(!word(module.user),"no advance on failed shot");
    fire(YR_B_RUN_FIRST,1,1);
    const auto savedRun=word(module.user);
    Verify(savedRun && module.save(module.user,blob.data(),module.state_size) &&
        module.validate(module.user,blob.data(),module.state_size),"save in mid strafe");
    module.clear(module.user);
    Verify(module.restore(module.user,blob.data(),module.state_size,[](YR_SavedActorV1 ref,YR_TechnoRefV1* out)->int32_t {
        *out={7,98,ref.id,ref.kind};return 1;
    }) && word(module.user)==savedRun,"restore cursor after handle changes");
    step.actor={7,98,123,YR_TECHNO_AIRCRAFT};
    step.stage=YR_B_AIR_RUN;step.kind=YR_B_RUN_NEXT;
    step.data.run.type_name="Jet";step.data.run.weapon_name="Gun";
    step.owner.generation=6;
    Verify(air[8](module.user,&step,&reply)==YR_B_PASS && word(module.user)==savedRun,
        "cross-session sortie cannot reuse saved run");
    step.owner.generation=7;step.data.run.burst=2;
    fire(YR_B_RUN_NEXT,0,2);
    Verify(word(module.user)==savedRun,"retry failed burst");
    fire(YR_B_RUN_NEXT,1,2);
    Verify(!word(module.user),"last shot removes cursor");
    fire(YR_B_RUN_SPY_ENTER,1,1);
    fire(YR_B_RUN_SPY_EXIT,1,2);
    fire(YR_B_RUN_SPY_EXIT,1,0);
    YR_CargoNoticeV1 retired{sizeof(retired),YR_CARGO_RETIRED};
    retired.actor.id=123;
    watch(module.user,&retired);
    Verify(!word(module.user),"aircraft retirement");
    alive=false;
    fire(YR_B_RUN_FIRST,1,1);
    Verify(!word(module.user),"no revival on posthumous result");
    alive=true;
    attach->begin(&registryCfg,aeHas,aeKeys);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(weighted && cloakFlags==(YR_HIDE_CRUSH|YR_HIDE_BLOCKED|YR_HIDE_EJECT) && animLoads,
        "cloak type weighted list survives malformed override and inherits exit animation");
    Verify(defaultHit==YR_DURATION_ADD*10+1 && markHit==YR_DURATION_MULTIPLY*10 &&
        blastHit==YR_DURATION_IF_ZERO*10+1,"specific timing and cloak fields inherit independently");
    YR_BEventV1 policy{sizeof(policy)};
    policy.stage=YR_B_UNIT_RULE;policy.type_index=19;policy.actor={19,51,19,YR_TECHNO_UNIT};
    policy.target={20,52,19,YR_TECHNO_UNIT};
    policy.kind=YR_B_RULE_ABDUCT_DRIVER;policy.data.unit_rule.a=80;
    Verify(air[12](module.user,&policy,&reply)==YR_B_PASS,"cross-scenario passenger refused");
    policy.target.generation=policy.actor.generation;
    Verify(air[12](module.user,&policy,&reply)==YR_B_PASS,"invalid carrier self abduction");
    policy.target.id=20;
    Verify(air[12](module.user,&policy,&reply)==YR_B_SET && reply.value==3,"driver ignore precedes default reset");
    policy.data.unit_rule.a=0;
    Verify(air[12](module.user,&policy,&reply)==YR_B_PASS,"weapon id must resolve");
    policy.kind=YR_B_RULE_SCATTER_DEFAULT;policy.data.unit_rule.a=90;
    Verify(air[12](module.user,&policy,&reply)==YR_B_SET && reply.value==1,"only unspecified scatter");
    Verify(audience && audience->audience && audience->audience("house")==12 &&
        audience->audience("other")==3,"published audience override and team inheritance");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,13,"Worker");
    Verify(fixed==1 && moveDisguise==1 && slave==YR_SLAVE_MASTER && startHP==1 && lowHP==-1 &&
        highHP==-1,"same-kind disguise, movement, slave ownership and minimum strength");
    fixed=-1;
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,14,"Wrong");
    Verify(fixed==-1,"reject cross-kind disguise");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,22,"TankMask");
    Verify(vehicleMask==0 && terrainCount==3,"vehicle and weighted fallback share one call");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,23,"Inherit");
    Verify(vehicleMask==0 && terrainCount==-1,"map restores native terrain choices");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,24,"NoTrees");
    Verify(vehicleMask==-1 && !terrainCount,"suppress native draw for empty list");
#include "p04_masks.inc"
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,15,"Undo");
    auto undeploy=in;undeploy.actor.kind=YR_TECHNO_INFANTRY;undeploy.type=15;
    undeploy.parameter=YR_PARAM_UNDEPLOY_TYPE;
    Verify(query(module.user,&undeploy,&value) && !value,"undeploy to infantry type zero");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,15,"Wrong");
    Verify(!query(module.user,&undeploy,&value),"replacement drops old undeploy choice");
    {
        struct Chain {int at=0,size=6,fail=-1;YR_BOccupantV1 rows[33]{};} chain;
        for (int i=0;i<33;++i) chain.rows[i].techno={19,uint64_t(150+i),50+i,YR_TECHNO_INFANTRY};
        chain.rows[0].height=1;chain.rows[1].immune_to_veins=1;chain.rows[2].vein_proof=1;
        chain.rows[3].height=6;chain.rows[4].techno.generation=18;chain.rows[5].height=5;
        YR_BEventV1 pulse{sizeof(pulse)};
        YR_BReplyV1 result{sizeof(result)};
        pulse.instance=90;pulse.kind=YR_B_ANIM_TICK;pulse.stage=YR_B_CELL_PULSE;
        pulse.data.pulse={126,48,0,1,27,&chain,[](void* context,YR_BOccupantV1* row)->int32_t {
            auto& c=*static_cast<Chain*>(context);
            if (c.at==c.fail) return -1;
            if (c.at==c.size) return 0;
            *row=c.rows[c.at++];return 1;
        }};
        const auto run=[&](int tick) {
            pulse.tick=tick;chain.at=0;result={sizeof(result)};
            return air[49] ? air[49](module.user,&pulse,&result):-1;
        };
        Verify(run(2)==YR_B_SET && result.value==1 && result.count==2 &&
            result.actions[0].target.id==50 && result.actions[1].target.id==55 &&
            result.actions[0].index==1 && result.actions[0].damage==27 &&
            result.actions[0].action==YR_B_DIRECT && !result.actions[0].source.registration,
            "last vein pulse ordered hits incl height five");
        chain.rows[0].height=0;
        Verify(run(3)==YR_B_SET && !result.value && !result.count && chain.at==1,"odd tick head only");
        pulse.data.pulse.ramp=1;
        Verify(run(3)==YR_B_SET && result.value==1,"slope terminates");
        pulse.data.pulse.ramp=0;chain.size=0;
        Verify(run(4)==YR_B_SET && result.value==1 && !result.count,"empty vein");
        chain.size=33;chain.fail=3;
        Verify(run(4)==YR_B_PASS && !result.count,"cursor error atomic");
        chain.fail=-1;chain.rows[1].immune_to_veins=chain.rows[2].vein_proof=0;
        chain.rows[3].height=0;chain.rows[4].techno.generation=19;
        Verify(run(4)==YR_B_PASS && !result.count,"oversize order atomic");
        chain.size=32;Verify(run(4)==YR_B_SET && result.count==32,"full pulse");
        #include "p02_pulse.inc"
        pulse.data.pulse.veins=0;
        Verify(run(4)==YR_B_PASS && !chain.at,"ordinary anim no cursor");
    }
    {
        module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,36,"Organic");
        YR_BEventV1 action{sizeof(action)};
        action.actor={19,145,36,YR_TECHNO_INFANTRY};action.instance=36;action.type_index=36;
        action.owner={1,2,19};action.stage=YR_B_SPECIAL_RULE;
        auto ask=[&](int slot,int kind) {
            action.kind=kind;reply.value=-99;
            return air[slot] ? air[slot](module.user,&action,&reply):-1;
        };
        action.data.scene.flags=2;
        Verify(ask(11,1)==YR_B_SET && reply.value==0,"type kill beats invulnerability");
        Verify(ask(11,2)==YR_B_SET && !reply.value,"custom lethal warhead zero");
        ++action.owner.generation;
        Verify(ask(11,1)==YR_B_PASS && ask(11,2)==YR_B_PASS,"expired organic hit context");
        --action.owner.generation;
        action.data.scene.flags=3;
        Verify(ask(11,1)==YR_B_SET && reply.value==2 && ask(11,2)==YR_B_PASS,"force ignore no lethal hit");
        module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,36,"Wrong");
        Verify(ask(11,1)==YR_B_SET && !reply.value && ask(11,2)==YR_B_SET && reply.value==1,"global force warhead");
        action.data.scene.flags=0;
        Verify(ask(11,1)==YR_B_SET && reply.value==1,"global iron invulnerability");
        action.actor.registration=0;Verify(ask(11,1)==YR_B_PASS,"stale curtain");
        action.actor.registration=145;action.stage=YR_B_HIT_CREDITS;action.type_index=90;
        action.stage=YR_B_AREA_VIEW;
        action.data.combat.warhead=90;
        Verify(ask(51,0)==YR_B_SET && reply.value==1 && reply.dx==10 && reply.dy==-1,"reveal edge, cover all");
        ++action.actor.generation;
        Verify(ask(51,0)==YR_B_PASS,"stale firer is distinct from an absent firer");
        --action.actor.generation;
        action.type_index=91;
        Verify(ask(51,0)==YR_B_PASS,"mismatched detonation");
        action.data.combat.warhead=91;
        action.actor={};
        Verify(ask(51,0)==YR_B_SET && reply.dx==-1 && reply.dy==40,"owner retained and reverse ranges");
        action.owner.slot=-1;
        Verify(ask(51,0)==YR_B_PASS,"no unowned map action");
        action.owner.slot=1;
        action.type_index=action.data.combat.warhead=92;
        Verify(ask(51,0)==YR_B_PASS,"no oversized reveal");
        action.actor={19,145,36,YR_TECHNO_INFANTRY};action.stage=YR_B_HIT_CREDITS;action.type_index=90;
        Verify(ask(48,1)==YR_B_SET && reply.value==-70,"expense probe");
        Verify(ask(48,2)==YR_B_SET && reply.value==-70,"expense settlement");
        action.type_index=91;
        Verify(ask(48,1)==YR_B_PASS,"positive income never blocks a shot");
        action.actor={};
        Verify(ask(48,2)==YR_B_SET && reply.value==90,"retired firer retains house");
        action.type_index=92;Verify(ask(48,2)==YR_B_PASS,"unrepresentable debit");
        action.type_index=0;Verify(ask(48,2)==YR_B_PASS,"raw ID not ordinal");
        action.type_index=91;action.owner.generation=0;Verify(ask(48,2)==YR_B_PASS,"no stale house");
    }
    {
        YR_BEventV1 art{sizeof(art)};
        art.stage=YR_B_ATTACHED_ART;art.kind=2;art.type_index=19;art.instance=19;
        art.actor={19,123,19,YR_TECHNO_UNIT};art.target={19,124,20,YR_TECHNO_INFANTRY};
        auto ring=[&](int wh){art.data.scene.frame=wh;return air[4](module.user,&art,&reply);};
        Verify(ring(90)==YR_B_SET && reply.value==1,"per-warhead control art");
        art.owner={1,3,18};
        Verify(ring(90)==YR_B_PASS,"cross-session ring context");
        art.owner={};
        Verify(ring(91)==YR_B_SET && reply.value==-1,"no control ring");
        Verify(ring(-1)==YR_B_PASS && ring(92)==YR_B_PASS,"no leaked capture context");
        Verify(ring(90)==YR_B_SET && reply.value==1,"restore outer capture selection");
#include "p04_ring.inc"
        art.target.generation=18;Verify(ring(90)==YR_B_PASS,"expired controller");
        YR_BEventV1 tree{sizeof(tree)};
        tree.stage=YR_B_SOW;tree.kind=YR_B_GROUND;tree.type_index=1;tree.data.scene.resource=2;
        const auto sowCycle=visual[YR_B_TERRAIN_CYCLE];
        Verify(sow && sowCycle && sow(module.user,&tree,&reply)==YR_B_STOP && reply.sow,"producer reply");
        const auto& row=*reply.sow;
        Verify(row.count==21 && row.resource==1 && row.min_cells==3 && row.max_cells==3 &&
            row.min_stage==2 && row.max_stage==7 && row.particle==0,"range, reversed cells and particle");
        Verify(row.offsets && row.offsets[0].x==0 && row.offsets[0].y==0 &&
            row.offsets[1].x==-1 && row.offsets[1].y==-1 && row.offsets[9].x==-1 &&
            row.offsets[9].y==-2 && row.offsets[20].x==1 && row.offsets[20].y==2,"ordered spread rings");
        tree.data.scene.resource=1;
        Verify(sow(module.user,&tree,&reply)==YR_B_PASS,"absent ore");
        tree.type_index=0;
        Verify(sow(module.user,&tree,&reply)==YR_B_STOP && reply.sow->count==9 &&
            reply.sow->min_cells==1 && reply.sow->min_stage==3 && reply.sow->particle==-1,
            "legacy producer defaults");
        tree.type_index=1;tree.stage=YR_B_TERRAIN_CYCLE;tree.data.scene.frame=20;
        Verify(sowCycle(module.user,&tree,&reply)==YR_B_SET && reply.value==3,"visual cycle handles default mode");
        tree.type_index=2;
        Verify(sowCycle(module.user,&tree,&reply)==YR_B_PASS,"unconfigured visual leaves default cycle alone");
        tree.data.scene.flags=1;
        Verify(sowCycle(module.user,&tree,&reply)==YR_B_SET && reply.value==5,"damaged producer quarters");
        YR_BEventV1 mineral{sizeof(mineral)};
        auto inspectOre=[&](uint32_t stage,int slot,int slope=1) {
            mineral.stage=stage;mineral.type_index=slot;mineral.data.scene.frame=slope;
            return (stage==YR_B_ORE_RAMP ? oreRamp : oreColor)(module.user,&mineral,&reply);
        };
        Verify(oreRamp && oreColor && inspectOre(YR_B_ORE_RAMP,0,4)==YR_B_SET && reply.value==1 &&
            inspectOre(YR_B_ORE_RAMP,1)==YR_B_SET && !reply.value,"map slope override and explicit no");
        Verify(inspectOre(YR_B_ORE_RAMP,0,0)==YR_B_PASS && inspectOre(YR_B_ORE_RAMP,0,5)==YR_B_PASS &&
            inspectOre(YR_B_ORE_RAMP,2)==YR_B_PASS,"only four slopes and valid flags");
        Verify(inspectOre(YR_B_ORE_COLOR,0)==YR_B_SET && reply.value==0x01fe00 &&
            inspectOre(YR_B_ORE_COLOR,1)==YR_B_SET && !reply.value,"RGB order and intact base after bad override");
        Verify(inspectOre(YR_B_ORE_COLOR,2)==YR_B_PASS && inspectOre(YR_B_ORE_COLOR,-1)==YR_B_PASS &&
            inspectOre(YR_B_ORE_COLOR,3)==YR_B_PASS,"invalid RGB and ore ordinal");
        YR_BEventV1 threshold{sizeof(threshold)};
        threshold.stage=YR_B_ORE_THRESHOLD;threshold.kind=YR_B_ANIMATION;
        threshold.type_index=0;threshold.data.scene.resource=25;
        Verify(oreThreshold && oreThreshold(module.user,&threshold,&reply)==YR_B_SET && reply.value==-25,
            "signed art threshold by animation ordinal");
        threshold.type_index=1;
        Verify(oreThreshold(module.user,&threshold,&reply)==YR_B_PASS,"malformed ore threshold");
        threshold.type_index=-1;
        Verify(oreThreshold(module.user,&threshold,&reply)==YR_B_PASS,"unknown ore animation");
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,33,"DigArt");
        art.stage=YR_B_AIR_DRAW;art.type_index=33;
        art.data.scene.facing=4;art.data.scene.frame=73;art.data.scene.palette=40;
        auto ore=[&](int mode,int id){art.kind=mode;art.data.scene.resource=id;return air[2](module.user,&art,&reply);};
        Verify(ore(3,2)==YR_B_SET && reply.value==1 && ore(4,2)==YR_B_SET && reply.value==23,
            "ore animation and five-frame direction");
        Verify(ore(4,2)==YR_B_SET && reply.value==23,"repeat render stable");
        Verify(ore(3,0)==YR_B_SET && reply.value==0 && ore(4,0)==YR_B_PASS,"short art frame guard");
        art.data.scene.palette=120;
        Verify(ore(4,0)==YR_B_SET && reply.value==73,"native fifteen-frame phase");
        Verify(ore(3,1)==YR_B_PASS && ore(3,-1)==YR_B_PASS && ore(3,3)==YR_B_PASS,"ore fallback");
        art.data.scene.flags=1;
        art.tick=39;art.data.scene.observer=4;
        Verify(ore(3,3)==YR_B_SET && reply.value==0 && ore(4,3)==YR_B_SET && reply.value==35,
            "gather uses full walk clock for eight frames");
        art.tick+=15;
        Verify(ore(4,3)==YR_B_SET && reply.value==34,"same modulo fifteen, different eight-frame phase");
        art.data.scene.palette=34;
        Verify(ore(4,3)==YR_B_PASS,"short gather resource");
        art.data.scene.palette=120;
        art.tick=2147483647;art.data.scene.observer=2;
        Verify(ore(4,3)==YR_B_SET && reply.value==33,"unsigned walk clock");
        art.data.scene.flags=2;
        Verify(ore(3,3)==YR_B_PASS,"unrelated bit is not a clock");
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,33,"Wrong");
        Verify(ore(3,2)==YR_B_PASS,"no old mining picture");
#include "p02_mining.inc"
    }
    {
        #include "ai_economy.inc"
        module.configure(module.user,&cfg,YR_TECHNO_BUILDING,39,"Grinder");
        YR_BEventV1 grind{sizeof(grind)};
        grind.owner={1,2,19};grind.actor={19,155,39,YR_TECHNO_BUILDING};
        grind.target={19,156,40,YR_TECHNO_INFANTRY};
        grind.stage=YR_B_ECONOMY;grind.kind=YR_B_ECON_GRIND;
        Verify(air[46](module.user,&grind,&reply)==YR_B_PASS,"allow does not override prior veto");
        grind.type_index=1;
        Verify(air[46](module.user,&grind,&reply)==YR_B_SET && !reply.value,"unlisted infantry");
        grind.target.kind=YR_TECHNO_UNIT;grind.type_index=0;
        Verify(air[46](module.user,&grind,&reply)==YR_B_SET && !reply.value,"denied even on whitelist");
        grind.stage=YR_B_GRIND_AUDIO;grind.kind=1;
        Verify(air[50] && air[50](module.user,&grind,&reply)==YR_B_SET && !reply.value,"no death voice");
        grind.kind=2;
        Verify(air[50](module.user,&grind,&reply)==YR_B_SET && !reply.value,"grinder sound zero");
        grind.target.generation=18;
        Verify(air[50](module.user,&grind,&reply)==YR_B_PASS,"expired entrant");
        grind.target.generation=19;
        YR_BEventV1 receipt=grind;
        receipt.stage=YR_B_GRIND_RESULT;receipt.type_index=39;
        receipt.original=receipt.current=-1;
        auto pay=[&](int tick,int amount) {
            receipt.tick=tick;
            receipt.data.grind_result.credits=amount;
            return grindResult(module.user,&receipt,&reply);
        };
        const auto base=word(module.user);
        Verify(grindResult && pay(1,100)==YR_B_PASS && word(module.user)==base,"old receipt passes");
        receipt.kind=YR_B_GRIND_ROF;
        Verify(pay(1,100)==YR_B_PASS && word(module.user)==base,"missing ROF query");
        receipt.data.grind_result.weapon_rof=[](int i)->int32_t {return !i ? 5 : -1;};
        Verify(pay(2,40)==YR_B_PASS && word(module.user)!=base,"F061 first deposit");
        const auto partial=word(module.user);
        std::vector<uint8_t> saved(module.state_size);
        Verify(module.save(module.user,saved.data(),module.state_size) &&
            module.validate(module.user,saved.data(),module.state_size) &&
            !module.validate(module.user,saved.data(),Save24::Grind.begin),"F061 save and reject previous size");
        withGrinder=saved;
        constexpr size_t offset=Save24::Grind.begin;
        saved[offset]^=1;
        Verify(!module.validate(module.user,saved.data(),module.state_size),"F061 wrong version");
        saved[offset]^=1;
        saved[offset+16399]=1;
        Verify(!module.validate(module.user,saved.data(),module.state_size),"F061 invalid tail");
        saved[offset+16399]=0;
        onRetire(module.user,39);
        Verify(word(module.user)==base,"F061 retirement");
        Verify(!module.restore(module.user,saved.data(),module.state_size,
            [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t {return 0;}) &&
            !word(module.user),"F061 failed rebind clears state");
        auto rebindMill=[](YR_SavedActorV1 key,YR_TechnoRefV1* ref)->int32_t {
            *ref={19,155,key.id,key.kind};return 1;
        };
        Verify(module.restore(module.user,saved.data(),module.state_size,rebindMill) &&
            word(module.user)==partial,"F061 rebound amount");
        Verify(pay(4,60)==YR_B_PASS && pay(5,0)==YR_B_STOP && !reply.value,
            "F061 wait for ROF then fire weapon zero on zero refund");
        Verify(pay(5,100)==YR_B_PASS && pay(9,0)==YR_B_PASS && pay(10,0)==YR_B_STOP &&
            pay(15,0)==YR_B_PASS,"F061 no same-frame double shot and no carry");
        receipt.actor.registration++;
        Verify(pay(16,50)==YR_B_PASS,"F061 fresh registration");
        receipt.actor.registration++;
        Verify(pay(17,50)==YR_B_PASS,"F061 no reused credit");
        onRetire(module.user,39);
        Verify(word(module.user)==base,"F061 cleanup");
        module.configure(module.user,&cfg,YR_TECHNO_BUILDING,39,"Wrong");
        Verify(air[50](module.user,&grind,&reply)==YR_B_PASS,"forget former station");
    }
    {
        berthRequests=weedTransfers=0;
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,29,"Miner");
        Verify(berthRequests==1 && !weedTransfers,"idle berth independent of quick transfer");
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,30,"CashOnly");
        Verify(berthRequests==1 && !weedTransfers && cashQuote,"ore cannot use weed settlement");
        YR_QuickQuoteV1 input{sizeof(input),100,{19,145,45,YR_TECHNO_UNIT},{19,146,46,YR_TECHNO_BUILDING},
            {1.25f,0.f,0.5f,2.f},{3,0,7,9},0.5};
        YR_QuickCashV1 cash{sizeof(cash)};
        Verify(cashQuote(module.user,&input,&cash)==1 && cash.cash[0]==4 && !cash.cash[1] &&
            cash.cash[2]==4 && cash.cash[3]==27,"separate principal and purifier truncation");
        auto boundary=input;
        boundary.amount[0]=1.f;boundary.amount[2]=boundary.amount[3]=0.f;
        boundary.price[0]=10;boundary.multiplier=double(.7f);
        Verify(cashQuote(module.user,&boundary,&cash)==1 && cash.cash[0]==17,
            "float purifier round before truncation");
        input.credits=INT_MAX-34;
        Verify(!cashQuote(module.user,&input,&cash),"aggregate balance overflow");
        input.credits=INT_MAX-35;
        Verify(cashQuote(module.user,&input,&cash)==1,"exact balance bound");
        input.amount[3]=-1;cash.cash[0]=55;
        Verify(!cashQuote(module.user,&input,&cash) && cash.cash[0]==55,"late bad slot no partial offer");
        input.amount[3]=1;input.dock.generation=18;
        Verify(!cashQuote(module.user,&input,&cash),"stale generation");
        input.dock.generation=19;input.multiplier=-1;
        Verify(!cashQuote(module.user,&input,&cash),"negative multiplier");
        cashQuote=nullptr;
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,31,"Weeds");
        Verify(berthRequests==1 && weedTransfers==1 && !cashQuote,"adjacent weeds only");
        YR_BEventV1 dock{sizeof(dock)};
        dock.actor={19,145,45,YR_TECHNO_UNIT};dock.target={19,146,46,YR_TECHNO_BUILDING};
        dock.stage=YR_B_UNIT_RULE;dock.kind=YR_B_RULE_DOCK_START;dock.type_index=31;
        Verify(air[12](module.user,&dock,&reply)==YR_B_SET && !reply.value,"first facing");
        dock.kind=YR_B_RULE_DOCK_ALLOW;dock.data.unit_rule.a=7;
        Verify(air[12](module.user,&dock,&reply)==YR_B_SET && reply.value==1,"last adjacent compatible dock");
        dock.target.generation=18;
        Verify(air[12](module.user,&dock,&reply)==YR_B_PASS,"retired dock");
        dock.target.generation=19;declineWeed=true;
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,31,"Weeds");
        Verify(air[12](module.user,&dock,&reply)==YR_B_PASS,"declined transfer disables selection");
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,31,"WeedDock");
        Verify(berthRequests==2 && weedTransfers==1,"native weeder requests berth only");
        YR_ParameterV1 weedLoad{sizeof(weedLoad),YR_PARAM_HARVEST_RATE,dock.actor,31,2};
        Verify(query(module.user,&weedLoad,&value) && value==7,"weeder load ticks");
        auto weedArt=dock;weedArt.instance=weedArt.actor.id;weedArt.kind=3;weedArt.stage=YR_B_AIR_DRAW;
        weedArt.data.scene={};weedArt.data.scene.resource=-1;
        Verify(air[2](module.user,&weedArt,&reply)==YR_B_PASS,"weed overlay retains native OREGATH");
        declineWeed=false;
        YR_ParameterV1 miner{sizeof(miner),YR_PARAM_HARVEST_RATE,{19,145,45,YR_TECHNO_UNIT},29,2};
        Verify(query(module.user,&miner,&value) && value==4,"load rate in ticks");
        YR_RateV1 bounds{};
        miner.parameter=YR_RATE_DUMP;
        Verify(dumpRate && dumpRate(module.user,&miner,&bounds) && bounds.lower_bits==bounds.upper_bits &&
            std::bit_cast<double>(bounds.lower_bits)==11.25,"fractional dump threshold");
        miner.struct_size--;Verify(!dumpRate(module.user,&miner,&bounds),"short rate");miner.struct_size++;
        YR_BEventV1 guard{sizeof(guard)};
        guard.actor=miner.actor;guard.type_index=29;guard.stage=YR_B_ORDER_POLICY;guard.kind=YR_B_POLICY_HARVEST;
        Verify(air[7](module.user,&guard,&reply)==YR_B_SET && reply.value==2,"guard requires acquisition");
        YR_BEventV1 econ{sizeof(econ)};
        econ.stage=YR_B_ECONOMY;econ.kind=YR_B_ECON_REPAIR;econ.type_index=29;
        Verify(air[46] && air[46](module.user,&econ,&reply)==YR_B_SET && reply.value==1,"repair precision gate");
        econ.stage=YR_B_UNIT_RULE;econ.kind=YR_B_RULE_REPAIR;
        econ.data.unit_rule={1,INT_MAX,500,125,50.,.2};
        Verify(air[12](module.user,&econ,&reply)==YR_B_SET && reply.value==40,"fractional repair steps");
        econ.data.unit_rule.y=0;
        Verify(air[12](module.user,&econ,&reply)==YR_B_SET && reply.value==1,"minimum charge");
        econ.data.unit_rule.x=0;
        Verify(air[12](module.user,&econ,&reply)==YR_B_PASS,"invalid repair step");
        econ.stage=YR_B_ECONOMY;econ.kind=YR_B_ECON_RESCAN;econ.actor=miner.actor;
        Verify(air[46](module.user,&econ,&reply)==YR_B_SET && reply.value==1,"global ore rescan");
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,29,"Miner2");
        Verify(air[46](module.user,&econ,&reply)==YR_B_PASS,"local rescan disabled");
        module.configure(module.user,&cfg,YR_TECHNO_BUILDING,29,"Ref");
        econ.kind=YR_B_ECON_REFINERY;
        Verify(air[46](module.user,&econ,&reply)==YR_B_PASS,"same ordinal other kind");
        econ.actor.kind=YR_TECHNO_BUILDING;
        Verify(air[46](module.user,&econ,&reply)==YR_B_SET && reply.value==1,"refinery art image");
        econ.kind=YR_B_ECON_STORAGE;econ.original=2;
        Verify(air[46](module.user,&econ,&reply)==YR_B_SET && !reply.value,"ore storage index zero");
        econ.original=0;
        Verify(air[46](module.user,&econ,&reply)==YR_B_PASS,"no reconversion of same ore");
        econ.kind=YR_B_ECON_REFINERY;
        econ.actor.registration=0;
        Verify(air[46](module.user,&econ,&reply)==YR_B_PASS,"expired refinery");
        Verify(air[7](module.user,&guard,&reply)==YR_B_SET && reply.value==1,"guard without target");
        #include "p02_collect.inc"
        Verify(!dumpRate(module.user,&miner,&bounds),"no stale dump rate");
        miner.parameter=YR_PARAM_HARVEST_RATE;
        Verify(!query(module.user,&miner,&value),"load rate native fallback");
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,29,"Wrong");
        Verify(air[7](module.user,&guard,&reply)==YR_B_PASS,"guard cleared");
        #include "p02_rates.inc"
    }
    {
        module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,27,"Changer");
        Verify(autoChange && changeMask==7,"all automatic transitions");
        YR_TransitionInputV1 row{sizeof(row),YR_TRANSITION_AMMO,{19,145,45,YR_TECHNO_INFANTRY},27,2,-1,1,4,60,100};
        const auto selectType=[&](){return autoChange(module.user,&row);};
        row.actor.id=0;Verify(selectType()==-1,"invalid conversion subject");
        row.actor.id=45;row.strength=0;Verify(selectType()==-1,"destroyed ammunition carrier");
        row.strength=60;
        Verify(selectType()==0,"ammo lower inclusive");
        row.ammo=3;Verify(selectType()==0,"ammo upper inclusive");
        row.ammo=4;Verify(selectType()==-1,"above ammo interval");
        row.ammo=1;row.max_ammo=0;Verify(selectType()==-1,"no magazine");
        row.reason=YR_TRANSITION_HEALTH;
        Verify(selectType()==1,"health upper inclusive");
        row.strength=25;Verify(selectType()==-1,"health lower exclusive");
        row.strength=26;Verify(selectType()==1,"health inside");
        row.max_strength=0;Verify(selectType()==-1,"no health divisor");
        row.max_strength=100;row.previous_owner=1;
        Verify(selectType()==-1,"capture context cannot drive health conversion");
        row.previous_owner=-1;
        row.type=0;Verify(selectType()==-1,"type refreshed after ammo conversion");
        row.type=27;row.reason=YR_TRANSITION_CAPTURE;row.previous_owner=1;
        Verify(selectType()==-1,"same controller class");
        row.human=2;Verify(selectType()==-1,"invalid human bit");
        row.human=1;row.previous_owner=2;Verify(selectType()==-1,"same house cannot trigger conversion");
        row.previous_owner=1;Verify(selectType()==1,"AI to human");
        row.previous_human=1;row.human=0;Verify(selectType()==0,"human to AI");
        row.struct_size--;Verify(selectType()==-1,"short transition");row.struct_size++;
        YR_BEventV1 order{sizeof(order)};
        order.stage=YR_B_UNIT_RULE;order.actor=row.actor;order.type_index=27;order.kind=YR_B_RULE_HEALTH_FIRST;
        Verify(air[12](module.user,&order,&reply)==YR_B_SET && !reply.value,"ammo before health");
#include "p04_auto.inc"
        refuseChange=true;
        module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,28,"Changer");
        row.type=28;Verify(selectType()==-1,"rejected binding");
        refuseChange=false;
        module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,27,"Wrong");
        row.type=27;Verify(selectType()==-1,"old pair forgotten");
    }
    {
        YR_BEventV1 e{sizeof(e)};
        e.stage=YR_B_UNIT_RULE;e.kind=YR_B_RULE_MOVING_EXEMPTIONS;e.type_index=13;
        e.actor={19,442,90,YR_TECHNO_INFANTRY};e.owner={0,45,19};
        YR_BReplyV1 result{sizeof(result)};
        Verify(air[12](module.user,&e,&result)==YR_B_SET && result.value==3,"both motion exemptions");
        ++e.type_index;
        Verify(air[12](module.user,&e,&result)==YR_B_PASS,"no motion exemptions");
        e.kind=YR_B_RULE_FIRING_INDEX;
        const auto choose=[&](int n,int direction,int slot,int want) {
            e.data.unit_rule={0,n-1,80,n,double(direction),double(slot)};
            e.position={18,slot&1 ? -15:15,24};
            const auto rc=air[12](module.user,&e,&result);
            Verify(want<0 ? rc==YR_B_PASS : rc==YR_B_SET && result.value==want,"directional firing anim");
        };
        choose(7,0,0,0);choose(8,4095,1,1);choose(8,4096,0,2);
        choose(16,2048,257,3);choose(32,65535,0,4);choose(64,0,0,8);
        choose(65536,4100,1,4100);choose(64,0,512,-1);
        choose(8,65536,0,-1);
        e.stage=YR_B_FIRE_OWNER;e.type_index=80;e.kind=0;e.actor.kind=YR_TECHNO_BUILDING;
        e.data.scene={};e.data.scene.type_name="A";
        Verify(air[44] && air[44](module.user,&e,&result)==YR_B_SET && result.value==1,"unowned fire anim");
        e.kind=1;
        Verify(air[44](module.user,&e,&result)==YR_B_SET,"victim fallback to building");
        e.data.scene.type_name="B";
        Verify(air[44](module.user,&e,&result)==YR_B_PASS,"create unit owner retained");
        e.data.scene.type_name="missing";
        Verify(air[44](module.user,&e,&result)==YR_B_PASS,"retired animation");
    }
    #include "anim_visual.inc"
    #include "effect_options.inc"
    #include "terrain_visual.inc"
    YR_BEventV1 freed{sizeof(freed)};
    freed.stage=YR_B_VOICE;freed.owner.generation=19;freed.type_index=13;
    freed.actor={19,77,46,YR_TECHNO_INFANTRY};freed.kind=YR_B_FREE_VOICE;
    Verify(voice(module.user,&freed,&reply)==YR_B_STOP && reply.value==47,"free voice after capture");
    freed.type_index=14;
    Verify(voice(module.user,&freed,&reply)==YR_B_PASS,"other slave keeps default");
    freed.type_index=13;++freed.actor.generation;
    Verify(voice(module.user,&freed,&reply)==YR_B_PASS,"expired slave cannot emit a voice");
    --freed.actor.generation;
    const auto releaseAs=[&](const char* type) {
        slave=-1;module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,60,type);return slave;
    };
    Verify(releaseAs("Killer")==YR_SLAVE_KILLER && releaseAs("Neutral")==YR_SLAVE_NEUTRAL &&
        releaseAs("Suicide")==YR_SLAVE_SUICIDE && releaseAs("Silent")==-1,"slave owner and native fallback");
    freed.type_index=60;
    Verify(voice(module.user,&freed,&reply)==YR_B_STOP && reply.value==-1,"explicit silence overrides native voice");
    releaseAs("LostSound");
    Verify(voice(module.user,&freed,&reply)==YR_B_PASS,"missing sound retains native fallback");
    releaseAs("Wrong");
    Verify(voice(module.user,&freed,&reply)==YR_B_PASS,"release voice cleared on rebind");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,15,"Vat");
    Verify(!startHP && lowHP==.25 && highHP==.75,"clone range ignores broken override");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,16,"Reverse");
    Verify(lowHP==.625 && highHP==.625,"reverse range uses exact first ratio");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,17,"Full");
    Verify(lowHP==1. && highHP==1.,"default cloning facility gives full health");
    YR_BEventV1 impact{sizeof(impact)};
    impact.stage=YR_B_ORDNANCE;impact.kind=YR_B_IMPACT;impact.actor={19,51,19,YR_TECHNO_UNIT};
    impact.type_index=70;impact.instance=301;impact.owner={1,2,19};
    impact.data.ordnance.previous={10,12,5};
    static double factor=.25;
    auto savedActor=ops.actor;
    ops.actor=[](const YR_TechnoRefV1*,int,YR_BActorV1* r)->int32_t {
        if (r->struct_size>=sizeof(YR_BLauncherV1)) {
            auto& launcher=*reinterpret_cast<YR_BLauncherV1*>(r);
            launcher.firepower=factor;launcher.veteran=2.;
        }
        r->owner={1,2,19};r->strength=alive ? 30 : 0;r->position={13,16,5};return 1;
    };
    auto born=impact;
    born.stage=YR_B_CREATE;born.kind=YR_B_PROJECTILE;
    auto gone=born;gone.stage=YR_B_RETIRE;
    Verify(air[28] && air[29] && air[26] && air[26](module.user,&impact,&reply)==YR_B_PASS,
        "no damage factor invented at impact");
    air[28](module.user,&born,&reply);
    const auto launchWord=word(module.user);
    factor=4.;multiplier=0;
    air[28](module.user,&born,&reply);
    Verify(launchWord && word(module.user)==launchWord && module.save(module.user,blob.data(),module.state_size) &&
        module.validate(module.user,blob.data(),module.state_size),"stable launch snapshot and bullet reference");
    module.clear(module.user);rebound=false;
    auto noActors=[](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t {return 0;};
    Verify(!module.restore(module.user,blob.data(),module.state_size,noActors) && !word(module.user),
        "unbound projectile rolls back");
    rebound=true;++shotRegistration;
    Verify(module.restore(module.user,blob.data(),module.state_size,noActors) && word(module.user)==launchWord,
        "rebind saved ordinal after loading");
    #include "ai_retaliation.inc"
    #include "ai_station.inc"
    #include "ai_rebuild.inc"
    #include "ai_first_pick.inc"
    #include "ai_succession.inc"
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(word(module.user)==launchWord && air[26](module.user,&impact,&reply)==YR_B_PASS,
        "unbound weapon policy cannot fire or discard a restored snapshot");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(air[26] && air[26](module.user,&impact,&reply)==YR_B_SET && reply.count==1 &&
        reply.actions->index==0 && reply.actions->action==YR_B_SPAWN_SHOT && reply.actions->damage==26 &&
        reply.actions->source.id==19 && reply.actions->target.id==19 && reply.actions->position.x==10 &&
        reply.actions->vx==60 && reply.actions->vy==80,"return shot origin, parent multiplier and direction");
    air[29](module.user,&gone,&reply);
    Verify(!word(module.user) && air[26](module.user,&impact,&reply)==YR_B_PASS,"retirement invalidates factor");
    factor=0.;multiplier=256;air[28](module.user,&born,&reply);
    Verify(air[26](module.user,&impact,&reply)==YR_B_SET && !reply.actions->damage,"zero parent factor");
    impact.owner.id=3;
    Verify(air[26](module.user,&impact,&reply)==YR_B_PASS,"captured shooter");
    impact.owner.id=2;alive=false;
    Verify(air[26](module.user,&impact,&reply)==YR_B_PASS,"dead shooter");
    alive=true;impact.instance=302;
    Verify(air[26](module.user,&impact,&reply)==YR_B_PASS,"invalidated parent");
    impact.instance=301;impact.type_index=71;
    Verify(air[26](module.user,&impact,&reply)==YR_B_PASS,"terminal round does not return");
    air[29](module.user,&gone,&reply);
#include "b4_return.inc"
    ops.actor=savedActor;
    {
        Verify(air[30] && air[31] && air[32],"trail hooks");
        static int painted{},hidden{};
        static YR_BPrimitiveV1 line{};
        static YR_BPointV1 at{};
        YR_BEventV1 motion{sizeof(motion)},screen{sizeof(screen)};
        motion.stage=YR_B_MOTION;motion.owner={1,2,19};motion.actor={19,88,19,YR_TECHNO_UNIT};
        motion.type_index=19;motion.instance=19;
        motion.data.motion.sample=[](YR_BPointV1 p,uint32_t flags,YR_BMotionSampleV1* out)->int32_t {
            Verify(p.x==1 && p.y==2 && p.z==3 && flags==1,"trail FLH/turret");
            out->point=at;out->fog=hidden;return 1;
        };
        screen.stage=YR_B_RENDER;screen.kind=1;screen.owner=motion.owner;
        screen.data.render.width=screen.data.render.height=500;
        screen.data.render.project=[](YR_BPointV1 p,YR_BPointV1* o)->int32_t {*o=p;return 1;};
        screen.data.render.draw=[](const YR_BPrimitiveV1* p,uint32_t n)->int32_t {
            painted+=n;line=p[n-1];return 1;
        };
        auto redraw=[&](int t) {
            painted=0;screen.tick=t;
            Verify(air[30](module.user,&screen,nullptr)==YR_B_PASS && !word(module.user),"render is local");
            return painted;
        };
        auto sample=[&](int t,int x,int z) {
            at={x,10,z};motion.tick=t;
            Verify(air[31](module.user,&motion,nullptr)==YR_B_PASS,"observation only");
        };
        sample(1,10,0);sample(2,26,0);sample(3,26,20);
        Verify(!redraw(3),"strict threshold and vertical skip");
        sample(4,45,20);sample(4,90,20);
        Verify(redraw(4)==1 && line.x==26 && line.x2==45 && line.color==0xf800 && line.shape==YR_B_LINE &&
            redraw(4)==1,"anchor and repaint");
        hidden=1;sample(5,80,20);hidden=0;sample(6,100,20);
        motion.data.motion.removed=1;sample(7,120,20);motion.data.motion.removed=0;sample(8,150,20);
        sample(10,180,20);
        Verify(redraw(10)==1 && line.color==0x3800 && !redraw(12),"fog, removal, missed tick, fade");
        auto path=born;path.stage=YR_B_PATH_RESULT;path.tick=13;
        path.data.path.source={30,10,0};path.position={100,10,0};
        air[32](module.user,&path,nullptr);
        screen.kind=0;Verify(!redraw(13),"projection alone cannot prove visibility");
        screen.kind=1;Verify(redraw(13)==1 && line.x==30 && line.x2==100,"accepted shot segment");
        air[29](module.user,&gone,&reply);
        ++path.tick;path.data.path.source={200,10,0};path.position={250,10,0};
        air[32](module.user,&path,nullptr);
        Verify(redraw(14)==2 && line.x==200,"new projectile does not join retired anchor");
        module.clear(module.user);
        Verify(!redraw(14),"no trails across sessions");
        sample(20,10,0);motion.data.motion.uncloaking=1;sample(21,70,0);
        motion.data.motion.uncloaking=0;sample(22,90,0);
        Verify(redraw(22)==1 && line.x==70,"uncloak starts at last unhidden point");
        ++motion.owner.slot;sample(23,180,0);
        ++motion.owner.id;sample(24,240,0);
        Verify(redraw(24)==1,"capture and slot reuse reset the anchor");
        motion.data.motion.cloaked=1;sample(25,260,0);motion.data.motion.cloaked=0;
        sample(26,300,0);sample(27,340,0);
        Verify(redraw(27)==2 && line.x==300,"no bridge across cloak");
        ++motion.actor.registration;sample(28,370,0);
        Verify(redraw(28)==2,"reused id and new registration");
        screen.data.render.project=nullptr;
        Verify(!redraw(28),"no unsafe projection fallback");
        module.clear(module.user);
    }
    {
#include "b4_direct.inc"
#include "b4_bombard.inc"
#include "b4_lifetime.inc"
#include "b4_projectile.inc"
#include "b4_damage.inc"
#include "b4_impact.inc"
#include "b4_world.inc"
#include "p08_radiation.inc"
#include "b4_terrain.inc"
#include "b4_intercept.inc"
#include "b4_carrier.inc"
#include "b4_loss.inc"
#include "flh_rules.inc"
#include "b4_hit.inc"
#include "p07_super.inc"
#include "p07_extra.inc"
#include "p07_crit.inc"
#include "p08_return.inc"
#include "b4_children.inc"
#include "b4_weapon.inc"
#include "b4_ammo.inc"
#include "b4_map.inc"
        auto dart=born;
        dart.stage=YR_B_INITIAL;dart.position={10,20,10};dart.target={};
        dart.data.flight.destination={160,220,10};dart.data.flight.warhead=90;dart.data.flight.damage=27;
        YR_BReplyV1 flight{sizeof(flight)};
        Verify(air[33] && air[34] && air[35] && air[33](module.user,&dart,&flight)==YR_B_PASS,
            "parachute is not direct flight");
        dart.type_index=72;
        Verify(air[33](module.user,&dart,&flight)==YR_B_STOP && flight.value==YR_B_MANAGED &&
            flight.vx==30 && flight.vy==40 && !flight.vz,"straight launch without rolls");
        auto stepEvent=dart;stepEvent.stage=YR_B_PATH;
        stepEvent.data.path={dart.position,dart.data.flight.destination,flight.vx,flight.vy,flight.vz};
        auto advance=[&] {
            flight={sizeof(flight)};
            return air[34](module.user,&stepEvent,&flight);
        };
        stepEvent.position={100,140,10};
        Verify(advance()==YR_B_STOP && flight.value==YR_B_MANAGED && flight.dx==130 && flight.dy==180,
            "strict detonation distance at equality");
        stepEvent.position={130,180,10};
        Verify(advance()==YR_B_STOP && flight.value==YR_B_END_SEGMENT && flight.dx==160 && flight.dy==220,
            "resume directly from saved source and position");
        ++stepEvent.position.x;
        Verify(advance()==YR_B_PASS,"deflected segment");
        stepEvent.position={10,20,10};stepEvent.data.path.vx=31;
        Verify(advance()==YR_B_PASS,"foreign velocity");
        dart.data.flight.destination={83,20,10};
        Verify(air[33](module.user,&dart,&flight)==YR_B_STOP && flight.vx==50,"short path launch");
        stepEvent.data.path={dart.position,dart.data.flight.destination,50,0,0};
        stepEvent.position={60,20,10};
        Verify(advance()==YR_B_STOP && flight.value==YR_B_END_SEGMENT && flight.dx==83 && flight.vx==24,
            "remaining distance includes initial one lepton");
        stepEvent.target={19,88,41,YR_TECHNO_UNIT};
        static int targetX=148;
        auto beforeSnap=ops.actor;
        ops.actor=[](const YR_TechnoRefV1*,int,YR_BActorV1* a)->int32_t {
            a->strength=1;a->position={targetX,20,10};return 1;
        };
        Verify(advance()==YR_B_STOP && flight.dx==148 && !flight.impact_damage,"inclusive snap before native range and barriers");
        ++targetX;
        Verify(advance()==YR_B_STOP && flight.dx==84,"no distant snap");
        ops.actor=beforeSnap;
        dart.stage=YR_B_INITIAL;dart.position=dart.data.flight.destination;
        Verify(air[33](module.user,&dart,&flight)==YR_B_PASS,"no zero normalization");
        dart.position.x=0;dart.data.flight.warhead=-1;
        Verify(air[33](module.user,&dart,&flight)==YR_B_PASS && !word(module.user),"no invalid warhead");
    }
    {
        auto drop=born;drop.stage=YR_B_INITIAL;drop.position={25,14,2};
        drop.data.flight.destination={100,110,10};drop.data.flight.warhead=90;
        YR_BReplyV1 result{};
        auto start=[&] {
            result={sizeof(result)};
            return air[33](module.user,&drop,&result);
        };
        drop.type_index=75;
        Verify(start()==YR_B_STOP && result.value==YR_B_REQUEST_ROLLS && result.count==1,
            "bombard ascent requests the angle before launch");
        auto ascent=drop;ascent.current=YR_B_ROLLS_READY;
        double ascentAngle=.75;
        ascent.data.rolls={{},1,&ascentAngle};
        result={sizeof(result)};
        Verify(air[33](module.user,&ascent,&result)==YR_B_STOP && result.value==YR_B_MANAGED &&
            result.vz>0 && !word(module.user),"bombard ascent does not teleport the projectile");
        drop.type_index=73;
        Verify(start()==YR_B_STOP && result.value==YR_B_MANAGED_ORIGIN && result.dx==100 &&
            result.dy==110 && result.count==160 && !result.vz,"free fall starts over target without a draw");
        auto fall=drop;fall.stage=YR_B_PATH;fall.position={100,110,160};
        fall.data.path={drop.position,drop.data.flight.destination,0,0,0};
        auto lower=[&] {
            result={sizeof(result)};
            return air[34](module.user,&fall,&result);
        };
        Verify(lower()==YR_B_STOP && result.value==YR_B_MANAGED && result.count==140 &&
            result.vz==-20,"Floater halves gravity before first movement");
        fall.position.z=140;fall.data.path.vz=-20;
        Verify(lower()==YR_B_STOP && result.count==100 && result.vz==-40,"resume gravity from saved speed");
        fall.position.z=40;fall.data.path.vz=-60;
        Verify(lower()==YR_B_STOP && result.value==YR_B_END_SEGMENT && result.count==10 && result.vz==-31,
            "clip fall to remaining height plus one");
        fall.position.x=101;
        Verify(lower()==YR_B_PASS,"off-axis fall relinquished");
        drop.type_index=74;
        auto second=drop;second.current=YR_B_ROLLS_READY;
        static double angle=.75;
        second.data.rolls={{},1,&angle};
        auto resumeDrop=[&] {
            result={sizeof(result)};
            return air[33](module.user,&second,&result);
        };
        Verify(resumeDrop()==YR_B_PASS && start()==YR_B_STOP && result.value==YR_B_REQUEST_ROLLS &&
            result.count==1 && !result.selection,"constant-speed zero scatter still draws one angle");
        Verify(resumeDrop()==YR_B_STOP && result.value==YR_B_MANAGED_ORIGIN && result.count==160 &&
            result.dx==100 && result.dy==110 && result.vz==-60 && resumeDrop()==YR_B_PASS,
            "one-shot reservation without retained pointers");
        second.data.rolls.samples=nullptr;
        Verify(start()==YR_B_STOP && resumeDrop()==YR_B_PASS,"missing draw aborts");
        second.data.rolls.samples=&angle;
        Verify(resumeDrop()==YR_B_PASS,"no retry after invalid response");
        ++second.instance;
        Verify(start()==YR_B_STOP && resumeDrop()==YR_B_PASS,"foreign shot cannot consume reservation");
        --second.instance;
        Verify(start()==YR_B_STOP,"pending draw before clear");
        module.clear(module.user);
        Verify(resumeDrop()==YR_B_PASS,"scenario reset cancels reservation");
        fall.type_index=74;fall.position={100,110,100};
        Verify(lower()==YR_B_STOP && result.value==YR_B_MANAGED && result.count==40 && result.vz==-60,
            "derive descent from virtual origin rather than muzzle");
    }
    {
        auto launch=born;launch.stage=YR_B_INITIAL;launch.type_index=77;launch.tick=20;
        launch.position={10,10,5};launch.data.flight={};launch.data.flight.warhead=90;
        launch.data.flight.destination={310,10,5};
        YR_BReplyV1 r{sizeof(r)};
        Verify(air[33](module.user,&launch,&r)==YR_B_STOP && r.value==YR_B_MANAGED &&
            r.vx==40 && !r.vy && !r.vz && !word(module.user),"cruise launch at short range");
        r={sizeof(r)};
        launch.type_index=76;
        Verify(air[33](module.user,&launch,&r)==YR_B_STOP && r.value==YR_B_MANAGED &&
            r.vx==40 && !r.vy && !r.vz && !word(module.user),"velocity proposal alone owns nothing");
        launch.stage=YR_B_CREATE;launch.data.flight.vx=40;
        air[28](module.user,&launch,nullptr);
        auto before=word(module.user);
        air[28](module.user,&launch,nullptr);
        Verify(before && before==word(module.user),"duplicate creation keeps one range budget");
        auto guided=launch;
        guided.data.path={launch.position,launch.data.flight.destination,40,0,0};guided.tick=21;
        guided.target={19,55,31,YR_TECHNO_UNIT};
        auto previous=ops.actor;
        ops.actor=[](const YR_TechnoRefV1*,int,YR_BActorV1* a)->int32_t {
            a->strength=5;a->position={10,310,5};return 1;
        };
        auto propose=[&] {
            guided.stage=YR_B_PATH;r={sizeof(r)};
            return air[34](module.user,&guided,&r);
        };
        auto acceptStep=[&] {
            guided.position={r.dx,r.dy,int32_t(r.count)};
            auto& p=guided.data.path;
            p.vx=r.vx;p.vy=r.vy;p.vz=r.vz;
            guided.stage=YR_B_PATH_RESULT;
            air[32](module.user,&guided,nullptr);
        };
        Verify(propose()==YR_B_STOP && r.value==YR_B_MANAGED && r.dx==10 && r.dy==60 &&
            r.vy==50 && word(module.user)==before,"turn after acceleration does not debit a proposal");
        acceptStep();
        const auto saved=word(module.user);
        acceptStep();
        Verify(before!=saved && saved==word(module.user),"committed path debited once");
        Verify(module.save(module.user,blob.data(),module.state_size) &&
            module.validate(module.user,blob.data(),module.state_size) &&
            !module.validate(module.user,blob.data(),Save24::Missile.begin) && !module.validate(module.user,blob.data(),Save24::LegacyMissile32End),
            "prior two schema lengths refused");
        constexpr auto flightRow=Save24::Missile.begin+Save24::HeaderBytes;
        Verify(Save24::Read<uint32_t>(blob,flightRow+12)==0 && Save24::Read<uint32_t>(blob,flightRow+68)==0,
            "flight records leave both alignment gaps zero");
        const auto flightFlags=Save24::Read<uint32_t>(blob,Save24::MissileFlags);
        Save24::Write(blob,Save24::MissileFlags,flightFlags|0x80000000u);
        Verify(!module.validate(module.user,blob.data(),module.state_size),"reserved flight data");
        Save24::Write(blob,Save24::MissileFlags,flightFlags);
        rebound=false;
        Verify(!module.restore(module.user,blob.data(),module.state_size,noActors) && !word(module.user),
            "failed missile rebind clears live data");
        rebound=true;++shotRegistration;
        Verify(module.restore(module.user,blob.data(),module.state_size,noActors) && word(module.user)==saved,
            "range and last aim survive registration change");
        guided.target={};++guided.tick;
        Verify(propose()==YR_B_STOP && r.dx==10 && r.dy==120 && r.vy==60,"lost target keeps last accepted aim");
        acceptStep();++guided.tick;
        Verify(propose()==YR_B_STOP && r.value==YR_B_END_SEGMENT && r.dy==138 && r.vy==18,
            "remaining budget clips before target");
        ++shotRegistration;
        Verify(propose()==YR_B_PASS,"foreign missile registration");
        air[29](module.user,&gone,nullptr);
        Verify(!word(module.user) && propose()==YR_B_PASS,"retire drops missile state");
        ops.actor=previous;
    }
    {
        auto v=born;v.tick=40;v.stage=YR_B_INITIAL;v.type_index=78;
        v.position={10,10,220};v.target={};v.data.flight={};
        v.data.flight.warhead=90;v.data.flight.destination={310,10,8};
        YR_BReplyV1 r{};
        auto call=[&](int n,int stage) {
            v.stage=stage;r={sizeof(r)};
            return air[n](module.user,&v,&r);
        };
        Verify(call(33,YR_B_INITIAL)==YR_B_STOP && r.value==YR_B_MANAGED_ORIGIN &&
            r.count==200 && r.vx==100 && surfaceReads==1,"Engrave starts at bridge deck");
        v.position.z=200;v.data.flight.vx=100;
        call(28,YR_B_CREATE);
        Verify(word(module.user)!=0 && call(35,YR_B_FLIGHT)==YR_B_PASS,"virtual lifetime active");
        v.data.path={{10,10,220},{310,10,8},100,0,0};
        Verify(call(34,YR_B_PATH)==YR_B_STOP && r.dx==110 && r.count==8 && r.vz==-192,
            "one future floor sample");
        v.position={110,10,8};
        Verify(call(34,YR_B_PATH)==YR_B_STOP && r.value==YR_B_END_SEGMENT && r.dx==110,
            "cliff stops at last point");
        v.data.flight={};v.data.flight.warhead=90;
        v.tick=43;
        Verify(call(35,YR_B_FLIGHT)==YR_B_PASS,"engrave still live before expiry");
        v.tick=44;
        Verify(call(35,YR_B_FLIGHT)==YR_B_STOP && r.value==YR_B_REMOVE,
            "engrave defaults to peaceful expiry after floor(distance/speed)+1");
        call(29,YR_B_RETIRE);
        v.type_index=79;v.tick=50;v.position={10,10,0};
        v.data.flight.destination={180,10,0};v.target={19,77,22,YR_TECHNO_UNIT};
        Verify(call(33,YR_B_INITIAL)==YR_B_STOP && r.count==0 && !r.vx,"Tracing origin");
        call(28,YR_B_CREATE);
        v.data.path={};
        Verify(call(34,YR_B_PATH)==YR_B_STOP && r.dx==110 && r.vx==100,"tracking speed cap");
        v.position={110,10,0};v.data.path.vx=100;
        call(32,YR_B_PATH_RESULT);
        ++v.tick;markX=400;
        Verify(call(34,YR_B_PATH)==YR_B_STOP && r.dx==170 && r.vx==60,
            "chase limited to half a cell plus 32");
        v.position={170,10,0};v.data.path.vx=60;
        call(32,YR_B_PATH_RESULT);
        const auto flightWord=word(module.user);
        Verify(flightWord && module.save(module.user,blob.data(),module.state_size),"virtual save");
        module.clear(module.user);++shotRegistration;
        Verify(module.restore(module.user,blob.data(),module.state_size,noActors) &&
            word(module.user)==flightWord,"virtual restore");
        ++v.tick;v.target={};
        Verify(call(34,YR_B_PATH)==YR_B_STOP && r.dx==170 && !r.vx,"last tracked position");
        v.data.flight={};v.data.flight.warhead=90;
        inactive=true;
        Verify(call(35,YR_B_FLIGHT)==YR_B_STOP && r.value==YR_B_REMOVE,"silent disabled firer");
        inactive=false;v.tick=53;
        Verify(call(35,YR_B_FLIGHT)==YR_B_PASS,"age three");
        v.tick=54;
        Verify(call(35,YR_B_FLIGHT)==YR_B_STOP && r.value==YR_B_REMOVE,"age four");
        call(29,YR_B_RETIRE);
        Verify(!word(module.user),"no dangling virtual cursor");
#include "b4_virtual.inc"
    }
    {
        auto arc=born;arc.stage=YR_B_INITIAL;arc.position={10,10,1000};
        arc.data.flight={};arc.data.flight.warhead=90;arc.data.flight.destination={410,10,1000};
        YR_BReplyV1 v{};
        auto checkMode=[&](int mode,double horizontal,double up) {
            arc.type_index=80+mode;v={sizeof(v)};
            Verify(air[33](module.user,&arc,&v)==YR_B_STOP && v.value==YR_B_MANAGED &&
                std::abs(v.vx-horizontal)<1.e-8 && !v.vy && std::abs(v.vz-up)<1.e-8,"arc mode");
        };
        checkMode(0,100,10);checkMode(1,20,42);checkMode(2,std::sqrt(800.),std::sqrt(800.)+2);
        checkMode(3,100,42);checkMode(4,40,42);checkMode(5,100,102);
        arc.type_index=86;
        Verify(air[33](module.user,&arc,&v)==YR_B_PASS,"bounce needs a separate profile");
        arc.type_index=82;arc.data.flight.destination.z=1600;
        Verify(air[33](module.user,&arc,&v)==YR_B_PASS,"unreachable fixed angle");
        arc.type_index=80;arc.stage=YR_B_PATH;
        arc.data.path={arc.position,{410,10,1000},100,0,10};
        auto move=[&] {v={sizeof(v)};return air[34](module.user,&arc,&v);};
        Verify(move()==YR_B_STOP && v.value==YR_B_MANAGED && v.count==1006 && v.dx==110 && v.vz==6,
            "gravity precedes first arc movement");
        arc.position={110,10,1006};arc.data.path.vz=6;
        Verify(move()==YR_B_STOP && v.count==1008 && v.vz==2,"arc resume from persisted velocity");
        arc.type_index=81;arc.data.path.vz=4;
        Verify(move()==YR_B_STOP && v.value==YR_B_END_SEGMENT && v.count==1006,"zero angle at apex");
        arc.type_index=80;arc.position={110,10,701};arc.data.path.vz=-40;
        Verify(move()==YR_B_STOP && v.value==YR_B_END_SEGMENT && v.count==700,"floor at future sample");
        arc.data.path.vx=256;
        Verify(move()==YR_B_STOP && v.value==YR_B_END_SEGMENT && v.dx==366 && v.dy==10 &&
            v.count==700 && v.vx==256 && v.vz==-44 && !word(module.user),"fast arc clips to sampled floor");
        arc.data.path.vx=std::numeric_limits<double>::infinity();
        Verify(move()==YR_B_PASS && !word(module.user),"nonfinite parabola speed falls back");
    }
#include "p07_flight_more.inc"
#include "p07_vanish.inc"
#include "p07_loss.inc"
    YR_BEventV1 paint{sizeof(paint)};
    paint.actor={19,51,19,YR_TECHNO_UNIT};
    paint.stage=YR_B_MARKER;paint.kind=YR_B_MARKER_BEFORE;
    paint.current=YR_B_HIDE_BOARD;
    Verify(air[21] && air[21](module.user,&paint,&reply)==YR_B_PASS,"never reveal a hidden unit");
    paint.data.marker.flags=YR_B_MARKER_NATIVE;
    Verify(air[21](module.user,&paint,&reply)==YR_B_SET && reply.value==(YR_B_HIDE_BOARD|YR_B_HIDE_BAR),
        "hide health preserves prior provider and secondary pips");
    paint.actor.generation=20;
    Verify(air[21](module.user,&paint,&reply)==YR_B_PASS,"expired actor is not drawn");
    paint.actor.generation=19;
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,19,"Hide");
    paint.actor.kind=YR_TECHNO_BUILDING;
    Verify(air[21](module.user,&paint,&reply)==YR_B_SET && reply.value==7 && !word(module.user),
        "full hide per kind; marker does not mutate simulation");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,27,"Perm");
    // Reload the attack-move infantry policy after the mid-flight type reset.
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,13,"Worker");
    static bool transported=false,attackMove=false;
    reader.read_link=[](const YR_TechnoRefV1* ref,int relation,YR_ActorLinkV1* out)->int32_t {
        Verify(relation==YR_LINK_TRANSPORTER || relation==YR_LINK_ATTACHMENT_PARENT,"stance reads actual transporter or attachment parent");
        *out={};
        if (relation==YR_LINK_TRANSPORTER && transported && ref->id==27) {out->present=1;out->ref={19,60,15,YR_TECHNO_UNIT};}
        return YR_TECHNO_OK;
    };
    ops.tactics=[](const YR_TechnoRefV1* actor,const YR_TechnoRefV1*,uint32_t probes,int slot,YR_BTacticsV1* q)->int32_t {
        Verify(!probes && slot==-1 && q->struct_size==sizeof(YR_BRouteFactsV1),"read route without extra probes");
        q->unit_id=actor->id;
        reinterpret_cast<YR_BRouteFactsV1*>(q)->attack_move=attackMove;
        return 1;
    };
    YR_BEventV1 scan{sizeof(scan)};
    scan.stage=YR_B_AUTO_STRUCTURE;scan.actor={19,77,14,YR_TECHNO_INFANTRY};
    scan.target={19,80,21,YR_TECHNO_BUILDING};scan.type_index=-1;
    auto structureDecision=[&] {return air[27] && air[27](module.user,&scan,&reply)==YR_B_SET ? reply.value : -1;};
    Verify(structureDecision()==0,"AI default from rules");
    scan.instance=1;
    Verify(structureDecision()==1,"human default from rules");
    scan.type_index=80;
    Verify(structureDecision()==0,"weapon overrides human");
    scan.type_index=81;
    Verify(structureDecision()==1,"N170 switch to inherited weapon");
    scan.type_index=101;
    Verify(structureDecision()==-1,"N170 unknown weapon cannot impersonate an inherited one");
    scan.type_index=80;scan.instance=2;
    Verify(structureDecision()==-1,"N067 invalid controller");
    scan.instance=1;scan.owner.generation=20;
    Verify(structureDecision()==-1,"N067 stale owner");
    scan.owner={};
    scan.actor={19,88,27,YR_TECHNO_UNIT};
    Verify(structureDecision()==1,"early stance before weapon");
    transported=true;
    Verify(structureDecision()==0,"passenger uses transport stance");
    transported=false;
    Verify(structureDecision()==1,"N075 regain own stance on exit");
    scan.target.id=19;
    Verify(structureDecision()==0,"exempt building runs ordinary weapon policy");
    {
        const auto keepScan=scan;
        const auto keepRead=reader.read;
        const auto keepLink=reader.read_link;
        module.configure(module.user,&cfg,YR_TECHNO_UNIT,171,"P05OpenStance");
        static int carrierId=171;
        reader.read=[](const YR_TechnoRefV1* ref,int,YR_TechnoSnapshotV1* out)->int32_t {
            const bool rider=ref->id==14;
            *out={ref->id,41,100,rider ? unsigned(YR_TECHNO_IN_LIMBO) : 0u};
            return rider ? YR_TECHNO_LIMBO : YR_TECHNO_OK;
        };
        reader.read_link=[](const YR_TechnoRefV1* ref,int kind,YR_ActorLinkV1* out)->int32_t {
            if (ref->id==14 && kind==YR_LINK_TRANSPORTER && carrierId>0)
                *out={{19,99,carrierId,YR_TECHNO_UNIT},1};
            return YR_TECHNO_OK;
        };
        scan.actor={19,98,14,YR_TECHNO_INFANTRY};scan.owner={2,41,19};
        scan.target.id=21;carrierId=171;
        Verify(structureDecision()==1,"N075 hidden rider uses open carrier stance");
        scan.target.id=19;
        Verify(structureDecision()==0,"N075 exempt target keeps weapon policy for hidden rider");
        scan.target.id=21;carrierId=27;
        Verify(structureDecision()==-1,"N075 closed carrier cannot grant hidden stance");
        carrierId=0;
        Verify(structureDecision()==-1,"N075 lost carrier cannot grant hidden stance");
        carrierId=171;scan.owner.id=42;
        Verify(structureDecision()==-1,"N075 stale rider owner cannot grant");
        reader.read=keepRead;reader.read_link=keepLink;scan=keepScan;
    }
    scan.actor={19,89,13,YR_TECHNO_INFANTRY};scan.target.id=21;
    Verify(structureDecision()==0,"attack move policy off ordinary mission");
    attackMove=true;
    Verify(structureDecision()==1,"aggressive attack move mission");
    scan.target.generation=20;
    Verify(structureDecision()==-1,"expired structure");
    YR_BEventV1 bar{sizeof(bar)};
    bar.stage=YR_B_BAR_LOCAL;bar.kind=YR_B_BAR_SHOW;
    bar.actor={19,80,27,YR_TECHNO_UNIT};bar.data.bar_local={5,100,0,0};
    Verify(air[24] && air[24](module.user,&bar,&reply)==YR_B_SET && reply.value==1,"visible permanent bar");
    bar.kind=YR_B_BAR_FILL;bar.data.bar_local.length=10;
    Verify(air[24](module.user,&bar,&reply)==YR_B_SET && reply.value==YR_BarFill(1,50),"real pip count and alpha");
    bar.actor.id=19;
    Verify(air[24](module.user,&bar,&reply)==YR_B_PASS,"fill cannot revive hidden health");
    bar.actor.id=27;bar.data.bar_local.length=0x20000000;
    Verify(air[24](module.user,&bar,&reply)==YR_B_PASS,"overflowing bar cannot hide health");
    bar.data.bar_local.length=17;bar.data.bar_local.strength=50;
    Verify(air[24](module.user,&bar,&reply)==YR_B_SET && reply.value==YR_BarFill(9,50),"unit fill at native length");
    bar.actor.id=0;
    Verify(air[24](module.user,&bar,&reply)==YR_B_PASS,"no health fill for missing object");
    bar.actor.id=27;bar.actor.generation=20;
    Verify(air[24](module.user,&bar,&reply)==YR_B_PASS,"no stale draw");
    static int stamps=0;
    static char names[10][64]{};
    static int px[10]{},py[10]{};
    YR_BVisibleArtV1 art{sizeof(art),YR_B_ART_BOUNDS|YR_B_ART_VOXEL,85,120,1};
    art.stamp=[](const YR_BLocalShapeV1* v)->int32_t {
        Verify(v && v->struct_size==sizeof(*v) && !strcmp(v->palette,"aestat.pal") &&
            v->frame==10 && stamps<10,"local icon resource and frame");
        strcpy_s(names[stamps],v->image);px[stamps]=v->x;py[stamps]=v->y;
        return ++stamps>1;
    };
    YR_BEventV1 draw{sizeof(draw)};
    draw.stage=YR_B_VISIBLE_ART;draw.actor=paint.actor;draw.actor.kind=YR_TECHNO_UNIT;
    draw.position={100,90,0};draw.tick=31;draw.data.visible_art=&art;
    Verify(air[25] && air[25](module.user,&draw,nullptr)==YR_B_PASS && !stamps,"icons opt in");
    hud.input_options(&local,"Phobos",&input,sizeof(input));
    #include "local_commands.inc"
    #include "model_rules.inc"
    #include "client_options.inc"
    #include "p11_callback.inc"
    #include "actor_effects.inc"
    #include "weapon_rhythm.inc"
    #include "mount_rules.inc"
    #include "sequence_art.inc"
    #include "lighting_options.inc"
    #include "badge_art.inc"
    #include "landing_options.inc"
    #include "death_art.inc"
    auto prevLayers=ops.effect_layer;
    auto prevActor=ops.actor;
    ops.effect_layer=[](const YR_TechnoRefV1*,int i,YR_BLayerV1* row)->int32_t {
        if (i==-1) {row->count=2;return 1;}
        auto& info=*reinterpret_cast<YR_BLayerInfoV1*>(row);
        row->count=2;
        strcpy_s(row->name,i ? "Fade":"Aura");
        info.firepower=i ? .5 : 2.;info.rof=i ? 1.5 : 1.;
        info.speed=i ? 1. : 2.;info.armor=1.;info.state=YR_B_LIVE_LAYER;
        return 1;
    };
    ops.actor=[](const YR_TechnoRefV1*,int slot,YR_BActorV1* v)->int32_t {
        if (slot!=0) return 0;
        v->weapon=80;v->range=256;return 1;
    };
    air[25](module.user,&draw,nullptr);
    Verify(!stamps,"selected filter");
    draw.kind=YR_B_MARKER_HOVER;
    air[25](module.user,&draw,nullptr);
    Verify(stamps==5 && !strcmp(names[0],"aefirp.shp") && !strcmp(names[1],"aerngp.shp") &&
        !strcmp(names[2],"aespdp.shp") && !strcmp(names[3],"aefirm.shp") && !strcmp(names[4],"aerofm.shp") &&
        px[0]==57 && px[3]==143 && py[0]==68 && py[3]==76,"opposing signs, voxel margin, resource miss");
#include "b2_icons.inc"
#include "p04_icons.inc"
    stamps=0;art.flags=YR_B_ART_OCCUPY|YR_B_ART_BOUNDS;art.occupy_range=256;
    draw.actor.kind=YR_TECHNO_BUILDING;
    air[25](module.user,&draw,nullptr);
    Verify(stamps==3 && px[0]==75 && px[1]==130,"occupy excludes named weapon, building suppresses speed");
    art.struct_size=offsetof(YR_BVisibleArtV1,stamp);air[25](module.user,&draw,nullptr);
    Verify(stamps==3 && !word(module.user),"short local API and unchanged simulation");
    ops.actor=prevActor;ops.effect_layer=prevLayers;
    hud.input_options(nullptr,"Phobos",&input,sizeof(input));

    YR_BEventV1 timing{sizeof(timing)};
    timing.stage=YR_B_TARGET_TIMING;
    timing.target={19,51,19,YR_TECHNO_UNIT};
    timing.owner={-1,-1,19};
    timing.type_index=90;
    timing.tick=100;
    timing.kind=YR_B_AT_DETONATION;
    timing.data.hit_policy.health=timing.data.hit_policy.maximum=100;
    timing.instance=YR_B_TIMING_FACTS|YR_B_TIMING_VOXEL;
    air[16](module.user,&timing,&reply);
    Verify(!word(module.user),"zero verses cannot shrink");
    timing.instance|=YR_B_TIMING_NONZERO|YR_B_TIMING_WARPING;
    air[16](module.user,&timing,&reply);
    Verify(!word(module.user),"warp-out cannot shrink");
    timing.instance&=~YR_B_TIMING_WARPING;
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int index,YR_BTargetFactsV1* out)->int32_t {
        out->owner={2,2,19};return index==0;
    };
    rank=0;
    timing.owner={1,1,19};
    air[16](module.user,&timing,&reply);
    Verify(!word(module.user),"rookie excluded");
    rank=-1;
    air[16](module.user,&timing,&reply);
    Verify(!word(module.user),"expired rank refused");
    rank=2;
    reader.struct_size=offsetof(YR_TechnoReaderV1,read_condition);
    air[16](module.user,&timing,&reply);
    Verify(!word(module.user),"missing rank tail");
    reader.struct_size=sizeof(reader);
    ownerFlags=YR_OWNER_NEUTRAL_ID;
    air[16](module.user,&timing,&reply);
    Verify(!word(module.user),"neutral excluded");
    ownerFlags=YR_OWNER_PASSIVE;
    mission=23;
    air[16](module.user,&timing,&reply);
    Verify(!word(module.user),"harmless mission excluded");
    mission=3;
    timing.actor={18,3,19,YR_TECHNO_UNIT};
    air[16](module.user,&timing,&reply);
    Verify(!word(module.user),"expired invoker from previous game cannot scale");
    timing.actor={};
    air[16](module.user,&timing,&reply);
    Verify(word(module.user)!=0,"pre-absorption hit at zero damage");
    YR_BEventV1 picture{sizeof(picture)};
    picture.actor=timing.target;picture.type_index=19;
    picture.stage=YR_B_LAYER_PUBLISHED;picture.tick=100;
    picture.instance=YR_B_TIMING_FACTS|YR_B_TIMING_VOXEL;
#include "p04_scale.inc"
    air[15](module.user,&picture,&reply);
    const auto scaleDigest=word(module.user);
    picture.tick=104;
    picture.stage=YR_B_PIVOT;
    picture.kind=1;
    picture.position={20,-10,5};
    Verify(air[17](module.user,&picture,&reply)==YR_B_SET && reply.dx==125 &&
        reply.vx==20 && reply.vy==-10 && reply.vz==5,"two active layers and warhead at FLH");
    picture.stage=YR_B_VOXEL;picture.data.picture.frame=3;
    Verify(air[18](module.user,&picture,&reply)==YR_B_SET && reply.vx==125 && reply.value==3,"body scale");
    picture.stage=YR_B_SHADOW;
    Verify(air[19](module.user,&picture,&reply)==YR_B_SET && reply.vx==125,"shadow scale");
    picture.stage=YR_B_PART_SHADOW;
    picture.data.picture.image=2;picture.data.picture.palette=1;picture.data.picture.maximum=6;
    Verify(air[20](module.user,&picture,&reply)==YR_B_SET && reply.dx==1 && reply.vx==125 &&
        word(module.user)==scaleDigest && layerReads==3,"part shadow, no draw-time scans or updates");
    picture.stage=YR_B_LAYER_PUBLISHED;layerState=YR_B_OFFLINE_LAYER;
    air[15](module.user,&picture,&reply);
    picture.stage=YR_B_VOXEL;picture.tick=108;
    Verify(air[18](module.user,&picture,&reply)==YR_B_SET && reply.vx==500,"powered layers offline");
    picture.stage=YR_B_LAYER_PUBLISHED;layerState=-1;
    air[15](module.user,&picture,&reply);
    picture.stage=YR_B_VOXEL;picture.tick=114;
    Verify(air[18](module.user,&picture,&reply)==YR_B_PASS,"expired at exact recovery end");
    retired.actor.id=19;
    watch(module.user,&retired);
    Verify(!word(module.user),"destroyed unit clears both scales");
    ops.actor=[](const YR_TechnoRefV1* ref,int slot,YR_BActorV1* a)->int32_t {
        if (a->struct_size!=sizeof(YR_BActorStateV1) || slot!=-1) return 0;
        auto& v=*reinterpret_cast<YR_BActorStateV1*>(a);
        a->owner={ref->id,ref->id,19};a->strength=60;
        v.active=1;v.maximum=100;v.rank=2;
        if (ref->id==72) v.target=aimed;
        return 1;
    };
    ops.target_facts=[](YR_BHouseV1 owner,const YR_TechnoRefV1* source,const YR_TechnoRefV1* target,
        int weapon,int index,YR_BTargetFactsV1* f)->int32_t {
        ++probes;
        Verify(owner.id==71 && source->id==71 && target->id==72 && weapon==-1 && index==1 &&
            f->struct_size==sizeof(YR_BTargetDetailsV1),"typed facts and blast warhead ordinal");
        auto& d=*reinterpret_cast<YR_BTargetDetailsV1*>(f);
        f->owner={72,72,19};f->damage100=0;
        d.verses_nonzero=nonzero;d.protection=defense;
        if (shortFacts) f->struct_size=sizeof(*f);
        return 1;
    };
    after(module.user,37,130);
    Verify(probes==1 && !attacks,"short facts decline");
    shortFacts=false;defense=YR_B_FORCE;
    after(module.user,37,131);
    defense=0;nonzero=false;after(module.user,37,132);
    Verify(probes==3 && !attacks,"protection and true zero reject");
    nonzero=true;after(module.user,37,133);
    Verify(attacks==1 && !aimed.id,"rejection owns nothing");
    emitterState=YR_B_OFFLINE_LAYER;after(module.user,37,134);
    Verify(!releases,"no release after rejection");
    emitterState=YR_B_LIVE_LAYER;accept=true;after(module.user,37,135);after(module.user,37,135);
    Verify(attacks==2 && aimed.id==71,"rounded zero exact nonzero accepted once");
    Verify(module.save(module.user,blob.data(),module.state_size) &&
        module.validate(module.user,blob.data(),module.state_size),"aura mid-control save");
    const auto auraWord=word(module.user);
    module.clear(module.user);
    Verify(!module.restore(module.user,blob.data(),module.state_size,
        [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t {return 0;}) && !word(module.user),"aura restore expired");
    Verify(module.restore(module.user,blob.data(),module.state_size,
        [](YR_SavedActorV1 id,YR_TechnoRefV1* ref)->int32_t {
            *ref={19,uint64_t(id.id+40),id.id,id.kind};return 1;
        }),"restore aura control");
    const auto restoredControl=word(module.user);
    Verify(auraWord==restoredControl,"taunt digest preserved including next source");
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(restoredControl && word(module.user)==restoredControl,"rebind preserves restored aura control");
    emitterState=YR_B_WAIT_LAYER;after(module.user,37,136);
    Verify(releases==1 && !aimed.id,"restore followed by waiting releases exactly once");
    emitterState=YR_B_LIVE_LAYER;after(module.user,37,137);
    YR_BEventV1 changed{sizeof(changed)};
    changed.stage=YR_B_TARGET_WRITE;changed.actor={19,112,72,YR_TECHNO_UNIT};changed.target=aimed;
    air[22](module.user,&changed,nullptr);
    emitterState=YR_B_OFFLINE_LAYER;after(module.user,37,138);
    Verify(releases==1 && aimed.id==71,"external write even to same source cancels control");
    aimed={};emitterState=YR_B_LIVE_LAYER;after(module.user,37,139);
    onRetire(module.user,72);
    onRetire(module.user,72);
    emitterState=YR_B_OFFLINE_LAYER;after(module.user,37,140);
    Verify(aimed.id==71 && releases==1,"retirement has only id and must not call departed actor");
    aimed={};emitterState=YR_B_LIVE_LAYER;after(module.user,37,141);
    YR_BLayerRecordV1 moved{sizeof(moved),2,100,++revision,{19,113,73,YR_TECHNO_UNIT}};
    sourceId=73;
    changed.stage=YR_B_LAYER_INDEX;changed.kind=YR_B_INDEX_MOVE;changed.data.ordered_layer=&moved;
    air[23](module.user,&changed,nullptr);
    moved.recipient={19,114,74,YR_TECHNO_UNIT};moved.revision=++revision;
    sourceId=74;air[23](module.user,&changed,nullptr);
    moved.recipient={19,113,73,YR_TECHNO_UNIT};moved.revision=++revision;
    sourceId=73;air[23](module.user,&changed,nullptr);
    sourceProbes=0;
    emitterState=YR_B_WAIT_LAYER;after(module.user,37,142);
    std::printf("N160 triple move source reads=%d releases=%d\n",sourceProbes,releases-1);
    Verify(releases==2 && !aimed.id && sourceProbes==2,
        "N160 triple transfer releases prior order once, one rebind and one scheduled probe");
    sourceId=71;moved.recipient={19,111,71,YR_TECHNO_UNIT};moved.revision=++revision;
    air[23](module.user,&changed,nullptr);
    emitterState=YR_B_LIVE_LAYER;after(module.user,37,143);
    YR_BLayerRecordV1 departed{sizeof(departed),1,100,++revision};
    rows=1;
    changed.stage=YR_B_LAYER_INDEX;changed.kind=YR_B_INDEX_REMOVE;changed.data.ordered_layer=&departed;
    air[23](module.user,&changed,nullptr);
    // Preserve the last committed aura snapshot across a rejected save.
    std::vector<uint8_t> pendingAura(module.state_size);
    Verify(!module.save(module.user,pendingAura.data(),module.state_size),"pending retirement not serialized");
    after(module.user,37,144);
    Verify(releases==3 && !aimed.id && !word(module.user),"removed source drains private links");
    looping=true;
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    impact.type_index=70;
    Verify(air[26](module.user,&impact,&reply)==YR_B_PASS,"cyclic weapon rejected on reconfiguration");
    YR_BEventV1 stale{sizeof(stale)};
    stale.owner={1,22,6};stale.type_index=1;stale.stage=YR_B_SUCCESSORS;
    Verify(swNext(module.user,&stale,&reply)==YR_B_PASS,"removed super sequence after rebind");
    stale.type_index=2;
    reply={sizeof(reply)};
    Verify(swNext(module.user,&stale,&reply)==YR_B_STOP && reply.count==33 && reply.successors &&
        reply.successors[0].index==1 && reply.successors[32].index==0,
        "all 33 valid successors survive rebind, including both sides of a missing ID");
#include "p08_parasite.inc"
    std::vector<uint8_t> withRadiation;
#include "p08_field_asset.inc"
#include "p08_kill.inc"
#include "p08_cues.inc"
    std::vector<uint8_t> withPostHit;
#include "p08_post_hit.inc"
    std::vector<uint8_t> withInterval;
#include "p08_interval.inc"
    looping=false;
#include "p08_splash.inc"
    #include "client_fallback.inc"
    #include "client_share.inc"
    std::vector<uint8_t> pausedRepair;
    #include "client_repair.inc"
    #include "client_stance.inc"
    attach->reset();
    module.clear(module.user);
    hooks->disconnect(state);
    Verify(!p05Range,"release distance hook");
    Verify(!p05Edge && !p05Query,"D263 disconnect");
    Verify(!p05Fallback,"N086 disconnect");
    Verify(!p05Area,"N169 disconnect");
    Verify(!p05Eligible,"N173 disconnect");
    Verify(!p05Guard,"F114 disconnect guard");
    Verify(!p05Techno && !p05Point,"N093 disconnect both choice events");
    Verify(placementCalls==1,"N008 one initial subscription");
    Verify(!scoreHook && !scanInitial && !scanDelay && !clocks[0] && !clocks[1] && !clocks[2] && !clocks[3] && !clocks[4] && !clocks[5] && !clocks[6] && !clocks[7],"release targeting and weapon clocks");
    Verify(!stanceQuery,"release stance policy");
    Verify(!visualCount,"release all visual subscriptions");
    Verify(!provoke,"release provoke");
    Verify(!nodePolicy && !upgradePolicy,"release base plan callbacks");

    Verify(!damageHit && !damagePolicy,"F040 disconnect");
    Verify(!hitOrdersHooks[0] && !hitOrdersHooks[1],"release kill and trigger watchers");
    Verify(!cueHooks[0] && !cueHooks[1],"release local cue watchers");
    Verify(!badgeDraw,"release badges");
    Verify(!parallelLine,"release AI parallel lines");
    Verify(!animAction && !buildAction,"release map action watchers");
    Verify(!loadSettings && !campaign,"release mission settings");
    Verify(!worldBlastHooks[0],"release world hit independently of campaign");
    Verify(!radHooks[0] && !radHooks[1] && !radHooks[2],"release radiation hooks");
    Verify(!postHooks[0] && !postHooks[1] && !postHooks[2],"release post hit watchers");
    Verify(!terrainHooks[0] && !terrainHooks[1] && !terrainHooks[2],"release ray, obstacle and aim");
    Verify(!repairEntry && !naturalEntry,"release entry handlers independently of terrain");
    Verify(!teamDelay && !repairEntry && !naturalEntry,"release building entry subscriptions");
    Verify(!recruitMatch && !recruitCheck && !recruitRelease,"release recruitment callbacks");
    Verify(!swPick && !pulseSlot && !swCycle && !swNext && !swPlan && !swEligible && !swDependency,"remove super watchers");
    Verify(audience->audience("House")==-1,"audience reset on disconnect");
    Verify(!preShot && !shotBonus && !overloadHooks[0] && !overloadHooks[1],"N104 unsubscribe");
    Verify(!mealMotion && !grindResult && !sow && !oreRamp && !oreColor && !oreThreshold && !previewAlert && !createdVoice && !sightRadius && !sightShare && !air[22] && !air[23] && !air[24] && !air[25] && !air[30] && !air[31] && !air[32] && !air[33] && !air[34] && !air[35] && !air[36] && !air[37] && !air[38] && !air[39] && !air[40] && !air[41] && !air[42] && !air[43] && !air[44] && !air[45] && !air[46] && !air[47] && !air[48] && !air[49] && !air[50] && !air[51],
        "remove taunt, visible art and trail watchers");
    Verify(rateCalls==1,"F156 one rate slot including DUMP");
    onlyDump=true;rateCalls=0;dumpRate=nullptr;
    onRetire=nullptr;
    const auto postRepair=sync.submit;
    const auto postReload=sync.submit_selection;
    sync.submit=sync.submit_selection=nullptr;
    Verify(!hooks->connect(state,&registry) && !repairInput && registrations==2 && !onRetire && !air[22] &&
        !air[23] && air[21] && after,"refused retirement disables aura on 440-byte operations");
    Verify(!module.validate(module.user,pausedRepair.data(),module.state_size) &&
        !module.restore(module.user,pausedRepair.data(),module.state_size,
            [](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t{return 0;}) &&
        !word(module.user),"lost submit cannot load live automatic repair orders");
    Verify(!module.validate(module.user,withMeals.data(),module.state_size) &&
        !module.restore(module.user,withMeals.data(),module.state_size,
            [](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t{*out={19,77,id.id,id.kind};return 1;}) &&
        !word(module.user),"W94 no clock without authorized harvest");
    Verify(!preShot && !module.validate(module.user,withDelay.data(),module.state_size) &&
        !module.restore(module.user,withDelay.data(),module.state_size,
            [](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t {*out={19,88,id.id,id.kind};return 1;}) &&
        !word(module.user),"W95 reject delayed fire after retirement refusal");
    Verify(!postHooks[0] && !postHooks[1] && !postHooks[2] &&
        !module.validate(module.user,withPostHit.data(),module.state_size) &&
        !module.restore(module.user,withPostHit.data(),module.state_size,
            [](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t {*out={19,88,id.id,id.kind};return 1;}) &&
        !word(module.user),"W97 reject marks and paths after retirement refusal");
    Verify(!p05Edge && !p05Query && !module.validate(module.user,withFalling.data(),module.state_size) &&
        !module.restore(module.user,withFalling.data(),module.state_size,
            [](YR_SavedActorV1 id,YR_TechnoRefV1* actor)->int32_t {
                *actor={19,100u+uint64_t(id.id),id.id,id.kind};return 1;
            }) && !word(module.user),"D263 reject nonempty segment without retirement");
    Verify(!module.validate(module.user,withInterval.data(),module.state_size) &&
        !module.restore(module.user,withInterval.data(),module.state_size,
            [](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t {*out={19,88,id.id,id.kind};return 1;}) &&
        !word(module.user),"W101 no active hit interval without retirement");
    Verify(!module.validate(module.user,withHistory.data(),module.state_size) &&
        !module.restore(module.user,withHistory.data(),module.state_size,
            [](YR_SavedActorV1 a,YR_TechnoRefV1* out)->int32_t {*out={19,77,a.id,a.kind};return 1;}) &&
        !word(module.user),"weapon history unavailable without retirement");
    Verify(!grindResult && !module.validate(module.user,withGrinder.data(),module.state_size),
        "F061 reject active credit without retirement");
    Verify(!module.restore(module.user,withGrinder.data(),module.state_size,
        [](YR_SavedActorV1 id,YR_TechnoRefV1* actor)->int32_t {
            *actor={19,155,id.id,id.kind};return 1;
        }) && !word(module.user),"F061 no orphaned credit after declined subscription");
    const auto rebindOwned=[](YR_SavedActorV1 id,YR_TechnoRefV1* actor)->int32_t {
        *actor={19,uint64_t(id.id+100),id.id,id.kind};return 1;
    };
    const bool allowControl=module.validate(module.user,withControl.data(),module.state_size)!=0;
    const bool loadControl=module.restore(module.user,withControl.data(),module.state_size,rebindOwned)!=0;
    Verify(!word(module.user),"F184 N099 no residual links after declined restore");
    const bool allowAura=module.validate(module.user,blob.data(),module.state_size)!=0;
    const bool loadAura=module.restore(module.user,blob.data(),module.state_size,rebindOwned)!=0;
    if (allowControl || loadControl || allowAura || loadAura)
        std::fprintf(stderr,"unsubscribed validate/restore control=%d/%d taunt=%d/%d\n",
            int(allowControl),int(loadControl),int(allowAura),int(loadAura));
    Verify(!air[42] && !air[43] && !allowControl && !loadControl && !allowAura && !loadAura &&
        !word(module.user),"F184 N099 N160 X060 reject orphaned links before or during restore");
    Verify(rateCalls==2 && dumpRate,"F156 old host declines idle and retains DUMP");
    onlyDump=false;
    Verify(!module.validate(module.user,withJammer.data(),module.state_size) &&
        !module.restore(module.user,withJammer.data(),module.state_size,
            [](YR_SavedActorV1 id,YR_TechnoRefV1* actor)->int32_t {
                *actor={19,84,id.id,id.kind};return 1;
            }) && !word(module.user),"no orphaned jammer after declined subscription");
    Verify(module.save(module.user,withJammer.data(),module.state_size) &&
        module.validate(module.user,withJammer.data(),module.state_size) &&
        module.restore(module.user,withJammer.data(),module.state_size,rebindOwned) && !word(module.user),
        "empty jammer, taunt and control state remain compatible");
    hooks->disconnect(state);
    actions.struct_size=sizeof(extended);
    reader.struct_size=offsetof(YR_TechnoReaderV1,read_house);
    noUpgrade=true;
    Verify(!hooks->connect(state,&registry) && registrations==2 && !air[22] && !air[23] && after,
        "short actions retain cargo but disable pure aura");
    {
        module.configure(module.user,&cfg,YR_TECHNO_BUILDING,71,"Wide");
        YR_BEventV1 sight{sizeof(sight),YR_B_SIGHT_SHARE};
        sight.kind=2;sight.actor={19,555,81,YR_TECHNO_BUILDING};sight.instance=81;
        sight.owner={1,21,19};sight.type_index=71;
        auto& a=sight.data.audience;
        a.subject=sight.owner;a.viewer={2,22,19};a.relation=3;
        YR_BReplyV1 result{sizeof(result),-1};
        const auto before=sightReads;
        viewerMode=1;
        Verify(sightShare && sightShare(module.user,&sight,&result)==YR_B_PASS &&
            sightReads==before && result.value==-1,"short reader after reconnect cannot reuse read_house");
        viewerMode=-1;
    }
    Verify(nodePolicy && !upgradePolicy,"declined upgrade subscription");
    noUpgrade=false;
    Verify(!damagePolicy && damageHit,"F040 older host keeps legacy credit");
    hooks->disconnect(state);
    reader.struct_size=sizeof(reader);
    Verify(!damagePolicy && !damageHit,"F040 fallback disconnected cleanly");
    sync.submit=postRepair;
    actions.struct_size=sizeof(retirement);
    registrations=0;
    ops.struct_size=sizeof(ops);
    Verify(!hooks->connect(state,&registry) && !air[22] && !air[23] && air[21],
        "432-byte operations retain prior features without subscribing taunts");
    Verify(registrations==1 && onRetire && after,"short B table retains retirement and cargo");
    Verify(module.event_mask==2 && repairInput,"W94 repair without selected input");
    cashQuote=nullptr;
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,30,"CashOnly");
    Verify(!cashQuote,"short actions never reuse disconnected quote");
    #include "anim_placement.inc"
    #include "anim_damage.inc"
    #include "art_reset.inc"
    #include "infantry_idle.inc"
    #include "temporal_art.inc"
    #include "anim_trail.inc"
    #include "anim_trail_parity.inc"
    hooks->disconnect(state);
    sync.submit=nullptr;sync.submit_selection=postReload;
    registrations=0;refusePaint=true;declineDirect=true;
    Verify(!hooks->connect(state,&registry) && !air[31] && mealMotion && air[47],
        "N117 synchronized listener is independent of local paint");
    checkTrailConnection(true);
    Verify(module.event_mask==4 && reloadKey,"W94 selected input without repair");
    Verify(!boundDirect && air[49],"F026 legacy pulse fallback after refused direct registration");
    hooks->disconnect(state);
    registrations=0;refusePaint=false;refuseMeal=true;declineDirect=false;
    Verify(!hooks->connect(state,&registry) && air[31] && !mealMotion && !air[47],
        "N117 no local fallback on missing synchronized channel");
    checkTrailConnection(false);
    Verify(boundDirect && air[49],"F026 extended channel rebind");
    hooks->disconnect(state);
    registrations=0;refuseMeal=false;refuseQuote=true;
    Verify(!hooks->connect(state,&registry) && mealMotion && !air[47],
        "N117 declined quote leaves only the shared X097 channel");
    checkTrailConnection(true);
    hooks->disconnect(state);refuseQuote=false;
    registrations=0;refuseAnimDraw=true;
    Verify(!hooks->connect(state,&registry) && !visual[YR_B_ANIM_DRAW] &&
        visual[YR_B_KEEP_ANIM] && visual[YR_B_MOTION_RESULT] && mealMotion,
        "X081/X097 local draw refusal retains simulation subscriptions");
    checkTrailConnection(true);
    {
        YR_SidebarConfigV2 limbo{"",nullptr,[](void*,uint32_t layer,const char* sec,
            const char* key,char* buf,uint32_t cap)->int32_t {
            if (layer==YR_INI_ART && !strcmp(sec,"B") && !strcmp(key,"MakeInfantryOwner"))
                return std::snprintf(buf,cap,"Random");
            return layer==YR_INI_RULES && !strcmp(sec,"General") && !strcmp(key,"KeepAnimOnLimbo")
                ? std::snprintf(buf,cap,"yes") : 0;
        },nullptr};
        module.configure(module.user,&limbo,YR_TECHNO_UNIT,61,"Flamer");
        YR_BEventV1 e{sizeof(e)};
        e.stage=YR_B_KEEP_ANIM;e.type_index=0;e.data.scene.type_name="A";
        YR_BReplyV1 r{sizeof(r)};
        Verify(visual[e.stage](module.user,&e,&r)==YR_B_SET && r.value==1,
            "X081 keep decision independent of local draw");
        e.stage=YR_B_FIRE_OWNER;e.type_index=80;e.kind=1;e.data.scene.type_name="B";
        e.actor={19,333,81,YR_TECHNO_BUILDING};e.owner={0,1,19};r={sizeof(r)};
        Verify(air[44] && air[44](module.user,&e,&r)==YR_B_SET && r.value==1,
            "X082 allow native infantry owner without local draw");
        module.clear(module.user);
    }
    hooks->disconnect(state);refuseAnimDraw=false;
    Verify(!visual[YR_B_KEEP_ANIM] && !visual[YR_B_MOTION_RESULT],"X081/X097 disconnect");
    #include "client_repair_nohud.inc"
    // A plain marker can still paint other elements, but cannot measure
    // a numeric display. Keep shared reads and the legacy listener intact.
    for (bool plain : {true,false}) {
        plainMarkerOnly=plain;
        registrations=0;
        Verify(!hooks->connect(state,&registry) && air[21] && visual[YR_B_KEY],
            "U029 legacy and detailed marker registrations");
        YR_SidebarConfigV2 numeric{"",nullptr,[](void*,uint32_t source,const char* section,
                const char* key,char* dest,uint32_t n)->int32_t {
            if (source==YR_INI_RULES && !strcmp(section,"B") && !strcmp(key,"DigitalDisplayTypes"))
                return std::snprintf(dest,n,"U029NUM");
            return 0;
        },nullptr};
        module.clear(module.user);
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&numeric,YR_TECHNO_UNIT,2,"B");
        hud.input_options(&local,"Phobos",&input,sizeof(input));
        YR_BEventV1 toggle{sizeof(toggle),YR_B_KEY};
        toggle.owner={1,2,19};
        toggle.data.input.key=74;
        toggle.data.input.modifiers=0x100;
        YR_BReplyV1 answer{sizeof(answer)};
        const auto beforeToggle=word(module.user);
        const int handled=visual[YR_B_KEY](module.user,&toggle,&answer);
        Verify(handled==(plain ? YR_B_PASS : YR_B_SET) && beforeToggle==word(module.user),
            "U029 numeric shortcut needs details and recovers on rebind");
        hud.input_options(nullptr,"Phobos",&input,sizeof(input));
        hooks->disconnect(state);
        Verify(!air[21] && !visual[YR_B_KEY],"U029 marker and shortcut released");
    }
    #include "manual_reload_remote.inc"
#include "p08_cue_binding.inc"
}
