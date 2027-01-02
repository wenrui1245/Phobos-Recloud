#include "combat_policy_api.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_actions_api.h"
#include "yrpp_a_space_api.h"
#include "stance_api.h"
#include "yrpp_b_api.h"
#include <set>
#include "yrpp_a_refs_api.h"
#include "module_input.h"
#include "client_repair.h"
#include "client_share.h"
#include "client_stance.h"
#include "client_altitude.h"
#include "cargo_runtime.h"
#include "grind_book.h"
#include "control_state.h"
#include "super_cadence.h"
#include "campaign_settings.h"
#include "parallel_lines.h"
#include "local_clock.h"
#include "p11_display.h"
#include "client_switches.h"
#include "p11_selection.h"
#include "p11_digital.h"
#include "p11_inspector.h"
#include "p11_local.h"
#include "client_distribution.h"
#include "p11_receipts.h"
#include "p11_damage.h"
#include "p11_subtitles.h"
#include "ini_keys.h"
#include "team_delay.h"
#include "ai_succession.h"
#include "ai_house_repairs.h"
#include "ini_keys.h"
#include "radar_clock.h"
#include "weapon_history.h"
#include "delayed_fire.h"
#include "ore_cooldowns.h"
#include "scale_runtime.h"
#include "taunt_runtime.h"
#include "return_state.h"
#include "laser_trail.h"
#include "anim_trail.h"
#include "anim_visual.h"
#include "virtual_path.h"
#include "projectile_rules.h"
#include "warhead_policy.h"
#include "impact_options.h"
#include "world_blast.h"
#include "radiation_config.h"
#include "post_hit.h"
#include "intercept_rules.h"
#include "carrier_hit.h"
#include "flh_rules.h"
#include "hit_orders.h"
#include "weapon_extras.h"
#include "ammo_effects.h"
#include "map_effects.h"
#include "parabola_path.h"
#include <unordered_set>
#include <unordered_map>
#include <climits>
#include <string>
#include <map>
#include <vector>

namespace PhobosSimulation {
struct Tunnel {
    int distance=-1,path=-1,height=0,speed=-1,down=-1,up=-1,start=-1,end=-1;
};
// Pure derived configuration, keyed by unit type index within one scenario.
struct VoiceNames {char pickup[96],grinder[96],freed[96];};
struct Air {
    char landing[96]{};
    int cruise=0,interval=-1;
    int shuffle=-1,noWobble=-1,spawn=0,retreat=0,altitude=-1,distance=INT_MIN;
};
struct Fall {double land,water; bool allow;};
struct CaseLess {
    using is_transparent=void;
    static const char* str(const std::string& s) {return s.c_str();}
    static const char* str(const char* s) {return s;}
    template<class L,class R> bool operator()(const L& l,const R& r) const {
        return _stricmp(str(l),str(r))<0;
    }
};
#include "battle_cues.inc"
struct Audience {
    int fallback=-1;
    std::map<std::string,int,CaseLess> countries;
    static int32_t __cdecl query(const char* country) noexcept;
};
inline Audience blink;
inline const YR_DisguiseViewV1 disguiseView{sizeof(YR_DisguiseViewV1),Audience::query};
inline int32_t __cdecl Audience::query(const char* country) noexcept {
    if (!country || !*country) return -1;
    auto it=blink.countries.find(country);
    return it==blink.countries.end() ? blink.fallback : it->second;
}
struct Group {char id[32]{};};
struct PodPlan {
    int angle,height,speed,delay,attach,land;
    char image[32],entry[96],puff[96],trail[96],weapon[96],ground[2][96];
};
struct StrafePlan {
    int enabled=-1,shots=-1,delay=-1;
    uint32_t flags{};
    bool custom() const {return shots>=0 || delay>=0 || flags;}
};
struct Runs {
    struct Cursor {YR_TechnoRefV1 actor;int weapon,mode,completed;};
    struct Row {YR_SavedActorV1 ref;int32_t weapon,mode,completed;};
    static_assert(sizeof(Row)==20);
    static constexpr uint32_t limit=4096,bytes=8+limit*sizeof(Row);
    uint64_t policy{},prepare{},result{},digest{};
    bool ready{},custom{};
    std::map<int,Cursor> active;
    std::unordered_map<int,StrafePlan> plans;
    std::map<std::string,bool,CaseLess> watched;
    std::map<std::string,bool,CaseLess> trajectories;
    void clear() {active.clear();digest=0;}
    void reset() {plans.clear();watched.clear();trajectories.clear();ready=custom=false;}
};
struct LandingPlan {int human,ai;};
struct ChutePlan {std::string name;int rate,cap;};
struct StrikeType {int color,tint,allow;};
struct SuperSequence {
    bool needsReadyNew{},needsUngrouped{};
    std::vector<YR_BSuccessorV1> rows;
    std::vector<float> chances;
    std::vector<std::vector<float>> thresholds;
};
struct SuperNotices {
    struct Cue {
        YR_BNoticeV1 data{sizeof(YR_BNoticeV1)};
        char label[64]{};
    };
    std::unordered_map<uint64_t,Cue> cues;
    void translate(const YR_SidebarConfigV2* cfg) noexcept;
};
struct SuperPrograms {
    uint64_t pick{};
    decltype(YR_BOperationsV1::air_sample) sample{};
    std::unordered_map<int,double> radii;
    uint64_t pulse{};
    std::unordered_map<int,int> pulseSlots;
    uint64_t plan{},next{},eligible{},dependency{};
    struct Requirement {
        int level{};
        std::vector<int> any,none;
    };
    const YR_BOperationsV1* counts{};
    std::unordered_map<int,Requirement> requirements;
    std::unordered_set<int> watched;
    // 0 before launch effects, 1 successors, 2 after successors.
    std::unordered_map<int,SuperSequence> sequence[3];
    std::vector<YR_BSuccessorV1> selected;
};
struct ConversionPlan {
    int mask{};
    bool neutral{};
    std::unordered_map<uint64_t,int> bySource;
};
struct ReleaseRule {
    ConversionPlan convert;
    PhobosScale::Hit filter;
    int flags{},capture{},ring=-1;
    int expel=-1;
    std::unordered_set<int> allow,deny;
};
struct WarpPlan {
    int trigger=-1,factor=-1,minimum=-1,threshold=-1,clear=-1,pre=-1,post=-1;
    int carrier=-1,keep=-1;
    int out=-1,in=-1,nearby=-1;
    bool lock{},cells{};
    std::vector<int> animation[5];
};
struct AutoChange {
    int ammo=-1,health=-1,fromHuman=-1,toHuman=-1;
    int low=-1,high=-1;
    double above=-1.,below=-1.;
};
struct EffectOptions {
    struct Weapon {int radius=-1,depth=-1,life{},mask{},follow{};};
    std::unordered_map<int,Weapon> weapons;
    std::map<std::string,int,CaseLess> systems,particles,systemIds;
    uint64_t key{},slot{},disk{},bolt{},reaim{},drift{},attached{};
    int32_t (__cdecl *session)(YR_SessionInfoV1*){};
    bool bound{},allow{},autoRemove{};
    void reset() {
        weapons.clear();systems.clear();particles.clear();systemIds.clear();
        bound=allow=autoRemove=false;
    }
};
struct GroundOptions {
    struct Entry {
        bool remap{},animated{},damaged{},crumble{},ignore{};
        char palette[32]{};
        int z{},length{},color=-1,sound=-1,anim=-1,fallSound=-1;
    };
    using Table=std::unordered_map<int,Entry>;
    Table types,overlays;
    double yellow=0.5;
    uint64_t overlay{},cycle{},crumble{},fallSound{},destroy{},sound{},minimap{};
    bool bound{};
    void reset() {bound=false;types.clear();overlays.clear();}
};
struct InputState {
    struct Type {int counted=-1;bool mouse[3]{};int alpha[3]{};};
    std::unordered_map<uint64_t,Type> types;
    std::vector<YR_TechnoRefV1> chosen;
    uint64_t keys{},pointer{},visual{},click{};
    bool chat{};
    uint8_t displayReady{};
    void reset() {types.clear();chosen.clear();chat=false;displayReady=0;}
};
struct Models {
    struct Row {
        double voxel=1,maxVoxel{},shp=1,maxShp{};
        YR_BPointV1 offset{};
        bool offsetSet{},turret{},suppressTurret{};
        int height=-1,maxFrame=-1,yellow{},red{},waterYellow{},waterRed{},mode{};
        int singleShadowFrame{}; // ART ShadowIndex.Frame when no multi-layer list is supplied
        std::vector<int> types,water;
        std::vector<double> thresholds;
        std::unordered_map<std::string,int> effectPriority;
        std::vector<YR_BShadowLayerV1> layers;
    };
    std::unordered_map<uint64_t,Row> rows;
    struct EffectImage {YR_TechnoRefV1 ref;int type,index;};
    std::unordered_map<int,EffectImage> effectImages;
    uint64_t image{},layers{},shp{},moved{};
    bool bound{},height{},overrideAir{};
    double yellow{},red{},minimum{},shadowLog{};
    int turret=-1;
    void reset() {bound=overrideAir=false;rows.clear();effectImages.clear();}
};
struct ActorEffects {
    struct Row {
        int makes=-1,wake=-2,grapple=-2,sink=-2;
        bool land{},secondaryLandOnly=true;
        std::vector<int32_t> veteran,elite;
    } defaults;
    int sparkle{},normal[4]{1,1,1,0};
    bool ready{};
    std::unordered_map<uint64_t,Row> types;
    std::map<std::string,int,CaseLess> debris;
    std::map<std::string,uint64_t,CaseLess> debrisTrails;
};
struct SequenceArt {
    struct Rate {int ticks=-1,mode{};};
    struct Table {Rate rows[42];} defaults;
    bool ready{},walkFirst=true;
    std::unordered_map<int,const Table*> infantry;
    std::map<std::string,Table,CaseLess> shared;
    std::unordered_set<int> independent;
    char turret[32]{};
};
struct Lighting {
    struct Tint {int rgb{},delta{};unsigned mask=15;};
    struct Flash {int level=-1,check=-1,black{};double chance=1;};
    bool bound{},rgb8{},direction{};
    int fixedVoxel=-1;
    int smudgeInterval{};
    PhobosClient::Altitude altitude;
    int light[3]{},force{},iron{};
    Flash base;
    std::unordered_map<uint64_t,Tint> rows;
    std::unordered_map<int,Flash> flashes;
};
struct BadgePosition {
    struct Offset {int x,y;};
    Offset foot{5,2},vehicle{10,6},building{10,6};
    bool selected{},bracket{},bound{};
    int anchor{};
};
struct BadgeStyle {
    std::array<int32_t,3> frames{-1,-1,-1};
    std::array<int32_t,3> explicitFrames{-1,-1,-1};
    YR_BBadgeV1 files[3]{};
};
struct BadgeModes {
    int capacity{};
    bool bySize{},passengers{};
    std::unordered_map<int,BadgeStyle> slots;
};
struct BadgeIndex {
    const YR_IniKeysV1* keys{};
    bool bound{};
    std::map<std::string,BadgeStyle,CaseLess> styles;
    std::unordered_map<uint64_t,const BadgeStyle*> named;
    std::unordered_map<uint64_t,BadgeModes> modes;
    YR_BBadgeV1 scratch{};
    void clear() {modes.clear();named.clear();styles.clear();bound=false;}
};
struct Landings {
    struct List {std::vector<std::string> pending;std::vector<int32_t> ids;bool set{},valid=true;};
    struct Row {
        List wake,splash;
        int layer=-1,crater=-1;
        bool hide{},explode{},blast{},random{};
    };
    std::unordered_map<int,Row> anim;
    std::map<std::string,Row,CaseLess> voxel;
    List normalWake,normalSplash;
    int crater=-1,projectile=-1;
    YR_BLandingV1 reply{};
};
struct DeathOptions {
    struct Row {int limit=-1,random=-1;std::vector<int> minima;};
    std::unordered_map<uint64_t,Row> rows;
    struct Fire {
        struct Group {int count=-1; Landings::List types;std::vector<int> chance,distance;};
        Group small,largeFire;
        int attach=-1,blocked=-1;
        bool constrain=true;
    };
    std::unordered_map<int,Fire> fire;
    Landings::List smallDefault,largeDefault;
    int random=1;
    bool ready{};
};
struct WreckageRules {
    struct Row {
        std::vector<int> types;
        double health=.1;
        int flags=3,owner{};
        bool water{},air{};
    };
    bool bound{},enabled{};
    double health=.1;
    std::map<std::string,int,CaseLess> names;
    std::unordered_map<uint64_t,Row> rows;
    std::unordered_set<int> suppress,activate;
};
struct State {
    PhobosDisplay::Inspector inspector;
    DeathOptions deathArt;
    WreckageRules wreckage;
    uint64_t deathChoice{},playback{},expiry{};
    Landings landings;
    uint64_t landing{},extraShadow{},animLayer{},crater{};
    BadgePosition badgeOptions;
    uint64_t badgePosition{};
    Lighting lighting;
    uint64_t tint{},colorize{},localArt{},lightStyle{},smudgeStamp{};
    SequenceArt sequences;
    uint64_t sequenceRate{},turretImage{},turretFrame{};
    ActorEffects actors;
    uint64_t wake{},promotion{},waterSequence{},sparkle{},debrisDelay{};
    Models models;
    InputState input;
    PhobosDisplay::SelectBoxes boxes;
    PhobosDisplay::Digital digits;
    uint64_t cameoArt{};
    PhobosDisplay::CountReader cardCounts{};
    uint64_t ringVisibility{};
    uint64_t rememberRadar{};
    PhobosDisplay::RadarRecall recall;
    uint64_t incomeReceipt{};
    PhobosIncome::Receipts receipts;
    uint64_t damageReceipt{};
    PhobosDisplay::DamageLabels damageLabels;
    PhobosDisplay::Subtitles subtitles;
    uint64_t damageRevision{};
    PhobosDisplay::Radial radial;
    struct ClientOptions {
        PhobosDisplay::Art cards;
        PhobosDisplay::SkirmishColors playerColors;
        bool bound{};
        int blink=-1,schemes{};
        std::unordered_map<int,YR_BNoticeV1> music;
    } client;
    const YR_IniKeysV1* entries{};
    uint64_t notice{};
    GroundOptions ground;
    EffectOptions effects;
    PhobosVisual::Animations visuals;
    std::unordered_map<uint64_t,AutoChange> autoChange;
    std::unordered_map<std::string,int> buildings;
    bool buildingsReady{};
    struct Mining {int load,guard; double dump;};
    std::unordered_map<int,Mining> mining;
    uint64_t economy{};
    bool sellCaptured=true;
    std::unordered_set<int> keepCaptured;
    std::unordered_set<uint64_t> skipDefence;
    uint64_t rebuildNode{},upgradeNode{};
    PhobosAI::Succession succession;
    bool firstAlly{};
    bool rebuildBound{},rebuildDefault=true,hunt=true,setCenter=true;
    std::unordered_set<int> noRebuild;
    std::unordered_set<int> noAutoRepair;
    uint64_t provoke{};
    std::unordered_set<int> suppressAI;
    bool economyReady{},repairCost{},scanDefault{};
    struct EaterPlan {int amount; float factor; bool underEMP; int delay;
        int audience{},x{},y{};
        bool animMove{};
        std::vector<std::string> animations;
    };
    struct MealLabel {
        uint64_t registration;
        int owner,type,tick,cash;
    };
    struct Meal {YR_TechnoRefV1 ref; YR_BHouseV1 owner; int type,tick;};
    struct Meals {
        std::unordered_map<uint64_t,EaterPlan> plans;
        // Local, latest posted delta only. Never captured or hashed.
        std::unordered_map<int,MealLabel> labels;
        std::unordered_map<int,int> last;
        std::vector<Meal> queue;
        const YR_BHarvestV1* active{};
        bool busy{};
        PhobosOre::Cooldowns clocks;
        // Configuration can follow Restore. Rebind only the transient work.
        void resetQueue() {labels.clear();queue.clear();last.clear();active=nullptr;}
        void clear() {resetQueue();clocks.clear();}
    } meals;
    uint64_t quote{},mealMotion{};
    struct Grinder {
        std::unordered_set<int> allow,deny;
        int sound=-1;
        bool silentDeath{};
        char weapon[96]{};
        int required{};
    };
    std::unordered_map<int,Grinder> grinders;
    std::map<std::string,int,CaseLess> grinderSounds;
    bool soundsIndexed{};
    uint64_t readyVoice{};
    uint64_t alertPreview{};
    struct AlertPolicy {
        int enabled=-1,vehicle=-1;
        bool feedback=true,attack=true,eva=true;
        std::string name;
        bool operator==(const AlertPolicy&) const = default;
    };
    struct Alerts {
        bool enabled{},ignoreBuildings=true,ignoreScreen=true,ignoreAllies=true,voice=true;
        int interval=150;
        AlertPolicy defaults;
        std::unordered_map<int,bool> suppression;
        std::unordered_map<uint64_t,AlertPolicy> types;
        struct Last {uint64_t generation{};int id=-1,tick=-1;};
        std::array<Last,32> last{};
    } alerts;
    bool globalVoice{},voiceConfigured{};
    std::unordered_map<uint64_t,int> createdSounds;
    uint64_t grindAudio{},grindResult{};
    GrindBook grindBook;
    int storageSlot=-1;
    std::unordered_set<int> normalRefineries,rescanMiners,storageRefineries,quickMiners;
    bool dumpBound{},idleBound{};
    std::unordered_map<int,YR_RateV1> idleRates;
    bool warpBound{};
    std::unordered_map<uint64_t,WarpPlan> warps;
    std::map<std::string,int,CaseLess> warpWeapons;
    ControlBook control;
    uint64_t controlChange{},controlRule{},controlBudget{};
    struct Capacity {bool weighted,replace;};
    std::map<std::string,Capacity,CaseLess> capacities;
    std::unordered_map<uint64_t,int> mindSizes;
    std::unordered_map<int,int> delays;
    std::unordered_set<uint64_t> resetControl;
    bool weightedControl{};
    uint64_t releaseHit{},changeHit{},parasiteExit{},delivery{};
    SuperNotices notifications;
    SuperPrograms supers;
    SuperCadence cadence;
    CampaignSettings missionUI;
    uint64_t animAction{},buildAction{};
    ParallelLines lines;
    TeamDelay teamDelay;
    struct {
        uint64_t match{},check{},release{};
        std::unordered_map<uint64_t,std::unordered_set<int>> aliases;
        std::unordered_map<int,int> byTeam;
        int onRelease{-1};
        void clear() noexcept {aliases.clear();byTeam.clear();onRelease=-1;}
    } recruit;
    uint64_t repairEntry{},naturalEntry{};
    bool repairBound{},repairBaseNodes{};
    PhobosAI::HouseRepairs houseRepairs;
    std::unordered_map<int,ConversionPlan> deliveries;
    std::unordered_map<int,ReleaseRule> releases;
    PhobosTaunt::Runtime taunts;
    const YR_TechnoReaderV1* reader{};
    struct Curtain {int mode=-1,warhead=-1;};
    struct Curtains {Curtain iron,force;};
    Curtains defaults;
    std::map<std::string,int,CaseLess> warheadIndex;
    std::unordered_map<uint64_t,Curtains> curtains;
    uint64_t veinPulse{};
    int veinWarhead=-1;
    bool veinDirect{};
    std::vector<YR_BPayloadV1> veinHits;
    struct ViewImpact {int reveal,cover;};
    std::unordered_map<int,ViewImpact> views;
    uint64_t areaView{};
    uint64_t revealRadius{},sightShare{};
    decltype(YR_TechnoReaderV1::read_house) sightHouse{};
    struct SightRules {
        std::unordered_map<int,int> radii;
        std::unordered_map<uint64_t,unsigned> types;
        std::map<std::string,unsigned,CaseLess> countries;
        unsigned fallback=UINT_MAX;
        bool ready{};
    } sight;
    struct Jam {
        unsigned mask=4;
        std::unordered_set<int> allow,deny;
    };
    PhobosRadar::Clock jamClock;
    WeaponHistory history;
    DelayedFire delay;
    bool jamRetire{};
    struct RadarRules {
        int delay=30;
        std::unordered_map<uint64_t,int> delays;
        unsigned normal=UINT_MAX;
        std::unordered_map<uint64_t,Jam> emitters;
        std::unordered_map<uint64_t,unsigned> stealth;
    } radar;
    uint64_t hitCredits{};
    std::unordered_map<int,int> transactions,rings;
    struct GatherFrame {int anim=-1,frames=15;};
    std::unordered_map<int,std::array<GatherFrame,4>> gather;
    std::unordered_map<int,YR_ParasiteV1> parasites;
    bool strikeReady{};
    int lineDefault=-1;
    std::unordered_map<int,int> targetMasks;
    std::unordered_map<uint64_t,StrikeType> strikeTypes;
    uint64_t plane{},special{},fallSpeed{};
    bool teamReady{};
    int temporalPower=-1;
    std::unordered_map<int,int> teams;
    std::unordered_map<uint64_t,LandingPlan> missions;
    Runs runs;
    PhobosScale::Runtime scales;
    std::unordered_map<int,PhobosScale::Hit> scaleHits;
    std::unordered_set<uint64_t> scaleTypes;
    uint64_t timing{},published{},pivot{},voxel{},shadow{},part{};
    struct HitOverride {int warhead,mode,keep;};
    std::vector<HitOverride> hitOverrides;
    std::unordered_map<int,int> abduct;
    int hitMode{},preserve{},scatter=-1;
    int frenzyMission=-1,controlled=-1;
    uint64_t frenzyHit{},fireOwner{},protection{};
    std::unordered_map<int,int> reports;
    struct Penetrate {int iron,force;};
    std::unordered_map<int,Penetrate> penetrate;
    std::unordered_set<uint64_t> undetectable;
    std::unordered_set<int> walkingFire,followFire;
    std::map<std::string,int,CaseLess> fireOwners;
    std::unordered_set<int> psychedelic;
    std::unordered_set<uint64_t> pursue;
    struct Placement {
        struct Row {
            int type;
            uint16_t facing;
            uint8_t owner;
            bool ground:1,require:1,inherit:1;
            bool turret{},path{},parachute{};
            int height=-1;
            char mission[64]="Guard",aiMission[64]{};
            std::vector<int32_t> animations;
        };
        std::unordered_map<int,Row> rows;
        bool bound{};
    } placement;
    struct {
        uint64_t policy{},hit{};
        std::vector<uint8_t> types;
        bool active() const noexcept {return policy || hit;}
    } animDamage;
    bool animsReady{};
    bool markerDetails{}; // Local subscription capability, independent of map bindings.
    uint64_t oreThreshold{},oreRamp{},oreColor{};
    struct OreRule {int ramp{-1},color{-1};};
    std::vector<OreRule> oreRules;
    bool oreReady{};
    std::unordered_map<int,int32_t> oreLimits;
    std::unordered_map<std::string,int> animNames,terrainNames;
    bool terrainReady{};
    struct Producer {YR_BSowV1 plan{};int length{},divisor{};};
    uint64_t sow{};
    bool sowReady{};
    YR_BSowV1 currentSow{};
    std::vector<YR_BPointV1> sowCells;
    std::vector<uint32_t> sowCounts;
    std::unordered_map<int,Producer> producers;
    uint64_t marker{},bar{},icons{},structure{};
    bool layeredArt{};
    uint64_t initialScan{},scanDelay{},searchScore{},followRoute{};
    const YR_SpaceV1* followSpace{};
    struct Delay {int low=-1,high=-1;bool set=false;};
    struct Clock {
        Delay jitter{};
        std::vector<int> waits,charge;
        bool suppress{},keep{},within{};
        int friendly=-1,cursor=-1;
    };
    uint64_t recoil{},sequence{},timer{};
    struct Mounts {
        struct Layout {
            int response=-1,ahead=-1,per{},extra{},arc=32768;
            int bodyAngle{};
            bool orient{},symmetric{},foundation{},idle{},mouse{};
            std::vector<YR_BPointV1> offsets;
            std::vector<int> lateral;
        };
        bool bound{},expand{},foundation{},idle{},mouse{};
        int restartMin{},restartMax{},intervalMin{},intervalMax{};
        std::unordered_map<int,Layout> types;
    } mounts;
    uint64_t rotation{},mountDraw{};
    uint64_t burstControl{},reloadTime{},infantryRate{};
    struct Rhythm {
        struct Windup {int frame;bool reset;};
        struct Scale {int veteran,elite;double normal,empty;};
        bool defaults{};
        double normal=1.,empty=1.;
        std::unordered_map<uint64_t,Scale> reload;
        std::unordered_set<int> skip;
        std::unordered_set<uint64_t> recount;
        int allRecount=-1;
        std::unordered_map<int,Windup> vehicles;
    } rhythm;
    Delay defaultJitter{};
    std::unordered_map<int,Clock> clocks;
    struct TargetOptions {
        std::unordered_map<int,std::string> underground;
        std::unordered_map<int,bool> walls;
        bool player{},first=true;
        int wallMode=1;
    } targeting;
    struct WeaponFilter {
        struct Rule {
            int targets{},houses{},ranks{},curtain{-1};
            double minimum{},maximum{1.};
            bool automatic{true},driver{true},filter{},self{};
        };
        std::unordered_map<int,Rule> rules;
        uint64_t eligible{},area{};
        bool human{true},computer{},automatic{true},checkAuto{},checkTarget{},checkSelf{};
    } weaponFilter;
    struct Secondary {
        struct Rule {
            int noAmmo=-1;
            bool allowAA{};
        };
        std::unordered_map<uint64_t,Rule> locked;
        uint64_t handle{};
    } secondary;
    struct Crushing {
        int crusher{},victim{},omni{},resistant{},building{},wall{};
        double cap{};
        bool ready{},skip{};
    } crushing;
    struct TurnTarget {
        std::unordered_set<int> units,omni;
        std::vector<std::pair<int,bool>> overrides;
        bool body{},tracking{},expand{};
    } turnTarget;
    struct Descent {
        struct Row {YR_TechnoRefV1 ref;int prev,next;};
        static constexpr uint32_t limit=4096,bytes=8+limit*sizeof(YR_SavedActorV1);
        static_assert(bytes==32776);
        uint64_t edge{},query{},digest{};
        int first{},last{};
        bool bound{},enabled{};
        // Never iterate the hash table to decide tie order.
        std::unordered_map<int,Row> active;
        std::vector<YR_TechnoRefV1> result;
        void clear() noexcept {active.clear();result.clear();digest=0;first=last=0;}
    } descent;
    struct GuardScan {
        using Mask=std::array<uint64_t,2>;
        using Pair=std::array<Mask,2>;
        std::unordered_map<int,Pair> modes;
        std::unordered_set<uint64_t> strong;
        uint64_t handle{};
        bool bound{},enhanced{};
    } guardScan;
    struct CombatGap { int walls{},controlRange{},updateTarget{}; };
    std::unordered_map<uint64_t,CombatGap> combatGaps;
    struct WeaponChoice {
        struct Entry {int slot,reach;};
        struct List {
            std::vector<Entry> order;
            bool modifiers{},fixed{};
        };
        struct Type {
            int cloaked=-1,emp=-1,defense=-1,naval=-1,decloakedNaval=-1,disguised=-1;
            int ground[4]{-1,-1,-1,-1},air[3]{-1,-1,-1};
            bool technoOnly=true;
            List ranges[2];
        };
        std::unordered_map<uint64_t,Type> types;
        std::unordered_set<int> defenses,naval;
        uint64_t techno{},point{};
    } weaponChoice;
    struct AttackRange {
        struct Promotion {double factor;int rank;};
        struct Weapon {
            int target{},firer{},pre{},keep{},stop{};
            bool flat{},closeOnly{},burst=true,human{},ai{};
            bool operator==(const Weapon&) const = default;
        } defaults;
        bool lock{};
        uint64_t handle{};
        std::unordered_map<uint64_t,Promotion> ranks;
        std::map<std::string,Weapon,CaseLess> weapons;
    } attackRange;
    struct Slots {
        uint64_t bits[2]{};
        int count{},select{};
        bool listed{},gattling{},gunner{},allowAA{};
        bool secondary(int slot) const noexcept {
            if (gattling) return slot%2!=0;
            return listed ? (bits[slot/64]>>(slot%64))&1u:slot!=0;
        }
    };
    std::unordered_map<uint64_t,Slots> multiSlots;
    struct SearchPolicy {
        struct Score {
            int zone{},area=-1,cap=4096;
            bool turret=true;
            double threat{},range{},distance{},facing{},lastDistance{},tail=-1.;
            std::vector<std::pair<int,double>> steps;
        };
        std::map<std::string,Score,CaseLess> scores[YR_TECHNO_BUILDING+1];
        std::unordered_set<uint64_t> alwaysThreat;
        std::unordered_map<uint64_t,unsigned> routeTypes;
        struct Timing {
            int delay[3][2]{{-1,-1},{-1,-1},{-1,-1}};
            int spread=-1;
        } defaults;
        bool aiOnly=true;
        std::unordered_map<uint64_t,Timing> clocks;
        struct Type {
            bool engineer{},rescan{};
            bool pursuit[2]{true,true};
            int stray[2]{-1,-1},stationary[2]{-1,-1};
        };
        bool bound{},follow{},extra{};
        bool pursuit[2]{true,true};
        double stationary[2]{-1.,-1.};
        std::unordered_map<uint64_t,Type> types;
    } search;
    struct StructurePolicy {
        bool bound{};
        int human=-1,ai=-1,moving{};
        std::unordered_map<uint64_t,unsigned> types;
        std::unordered_map<int,int> weapon;
    } structures;
    bool extendedBar{},barBound{};
    std::unordered_set<uint64_t> permanentBars;
    std::vector<std::string> weapons;
    BadgeIndex badges;
    uint64_t badge{};
    std::unordered_map<uint64_t,BadgeStyle> insignia;
    std::unordered_map<uint64_t,int> hiddenBars;
    uint64_t layer{},edit{};
    uint64_t pod{},chute{},ordnance{};
    const YR_ReferencesV1* refs{};
    struct Return {
        std::string weapon,parent;
        int damage,speed;
        bool apply;
        int index=-1;
        double gravity{};
        bool lobber{};
    };
    std::unordered_map<int,Return> returns;
    std::map<std::string,int,CaseLess> returnNames,childEffects;
    uint64_t shotBirth{},shotRetire{};
    uint64_t initial{},pathStep{};
    std::unordered_map<int,StraightPath> straight;
    ImpactOptions impacts;
    WorldBlast worldBlast;
    Radiation radiation;
    PostHit postHit;
    InterceptRules intercepts;
    CarrierHit carrierHit;
    std::vector<YR_LossRuleV1> deathSequences,crewLosses;
    FlhRules flh;
    HitOrders hitOrders;
    struct Revenge {
        struct Rule {std::string name;int mask=15,damage{};};
        struct Pending {
            YR_TechnoRefV1 victim,killer;
            YR_BHouseV1 house,opponent;
            int type,tick;
        };
        bool enabled{};
        std::unordered_map<uint64_t,Rule> types;
        std::unordered_map<int,std::unordered_set<std::string>> suppress;
        std::unordered_map<int,Pending> pending;
        void clear() {types.clear();suppress.clear();pending.clear();}
    } revenge;
    struct ShotActions {
        struct Weapon {
            char feedback[96]{};
            int damage{};
            bool transport{},reset{},extra{};
            double factor{};
        };
        uint64_t damage{};
        std::unordered_map<int,Weapon> weapons;
    } shots;
    BattleCues battle;
    WeaponExtras extras;
    AmmoEffects ammoEffects;
    MapEffects mapEffects;
    WarheadPolicy warheads;
    ProjectileRules projectiles;
    uint64_t endpoint{},flightRules{};
    struct FlightPlan {
        YR_BContactRulesV1 profile{};
        bool useDisperseCoord{};
        std::string warhead;
        std::vector<std::string> weapons,turns;
        uint64_t generation{};
    };
    std::unordered_map<int,FlightPlan> flightPlans;
    struct VisualScatter {
        std::set<std::string,CaseLess> weapons;
        int low=8,high=32;
        uint32_t random=0x914b5ad1u;
        // Presentation only. Never save this cursor or use the simulation stream.
        uint32_t next() noexcept {
            random^=random<<13;
            random^=random>>17;
            random^=random<<5;
            return random;
        }
    } visualScatter;
    StraightPath::Pending launchRoll;
    std::unordered_map<int,MissilePath> missiles;
    std::unordered_map<int,VirtualPath> virtualShots;
    std::unordered_map<int,ParabolaPath> arcs;
    uint64_t checkFlight{};
    MissileBook flights;
    PhobosTrails::Runtime trails;
    PhobosTrails::Animated motionArt;
    uint64_t trailMotion{},trailPath{},trailPaint{},trailPlan{},trailResult{};
    ReturnState returnState;
    YR_BPayloadV1 returnPayload{};
    bool chutesReady{};
    std::map<std::string,PodPlan,CaseLess> pods;
    std::unordered_map<int,ChutePlan> chutes;
    const YR_BEventsV1* events{};
    const YR_BOperationsV1* ops{};
    const YR_BCritOperationsV1* critOps{};
    const YR_BBounceV1* bounce{};
    struct Signals {
        struct Cue {char name[96]{};};
        struct Overload {
            std::vector<int> counts,damage,frames;
            Cue system;
            int sound=-2; // -2 native, -1 silent, otherwise the local catalog ordinal
            int particles=-1;
        };
        struct Type {
            std::unordered_map<int,Cue> attacks;
            Overload overload;
        };
        std::unordered_map<uint64_t,Type> types;
        uint64_t rule{},sound{};
        int particles=-1;
        bool bound{};
        void clear() {types.clear();particles=-1;bound=false;}
    } signals;
    uint64_t voice{},fall{},ui{},edge{},spawn{},draw{},rocket{},art{};
    std::unordered_map<int,Air> flight;
    bool countries{},split{},hasDefaults{};
    std::map<std::string,int,CaseLess> crew;
    std::map<std::string,std::vector<Group>,CaseLess> groups;
    std::unordered_map<uint64_t,Fall> falls;
    bool indexed{};
    std::unordered_map<std::string,int> byName;
    std::unordered_map<uint64_t,VoiceNames> sounds;
    const YR_CarrierActionsV1* carrier{};
    const YR_QuickActionsV1* quickActions{};
    const YR_ProjectileActionsV1* projectileActions{};
    void (__cdecl *trajectoryLog)(void*,const char*){};
    void* trajectoryLogContext{};
    PhobosCargo::Runtime cargo;
    const YR_ActionsV1* api{};
    ModuleInput commands;
    Repair repair;
    struct ManualAmmo {
        struct Rule {bool full,reset;int threshold;char warhead[96];};
        std::unordered_map<uint64_t,Rule> types;
        std::unordered_set<int> seated;
        int fix=-1;
        const YR_BOperationsV1* ops{};
        bool explosion{};
    } manual;
    bool shareControl{};
    PhobosClient::Stance stance;
    struct Change {int deploy,undeploy;};
    std::unordered_map<int,Change> infantry;
    std::unordered_map<int,Tunnel> types;
};
// HUD ABI 1 has no user pointer. The single game-thread session stores
// copied preferences only, never a reference to the primary UI provider.
struct Preferences {int skip{};uint32_t one{},five{},idle{},captured{},reload{},aggressive{},ceaseFire{};bool showBriefing=true,playerSplit=true,debugPaths=false,hideTrails=false,icons=false,selected=false;
    bool selectBox{};
    bool inspector{};uint32_t inspectorKey{};
    bool digital{};
    bool damage{};
    uint64_t damageRevision{};
    PhobosDisplay::Effects hideEffects;
    PhobosDisplay::SubtitleOptions subtitles;
    LocalClock clock;
    PhobosClient::Switches display;
    PhobosClient::NoMove noMove;
    int x=0,y=-6;};
inline Preferences local{};
void Disconnect(State& state) noexcept;
bool Connect(State& state,const YR_ServicesV1* registry) noexcept;
}
