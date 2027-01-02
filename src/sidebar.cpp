// SPDX-License-Identifier: GPL-3.0-or-later
#include "rule_views.h"
#include "simulation_rules.h"
#include "client_plans.h"
#include "phase3_rule_text.h"
#include "type_values.h"
#include "yrpp_ini.hpp"
// Native implementation of Phobos-Mix sidebar options (Phobos.INI.cpp,
// Ext/Side/Body.cpp and Misc/Hooks.UI.cpp). No engine C++ objects cross the ABI.
#include "extension.h"
#include "yrpp_services.hpp"
#include "yrpp_b3_plans.h"
const YR_UnitOverrideV1* PhobosUnitOverride() noexcept;
void PhobosClearDeathRules() noexcept;
#ifdef YRPP_S1_PROBE
#include "yrpp_sdk.hpp"
namespace {
YRpp::Runtime s1_runtime;
const auto& s1_reader=s1_runtime.Objects();
}
extern "C" __declspec(dllexport) uint64_t __cdecl YRPP_ControlProbe(uint64_t close)
{
    const auto* ui=s1_runtime.Controls();
    if (!ui) return 0;
    if (close) return ui->close(ui->context,close);
    const YR_ControlDescV1 button{sizeof(button),YR_UI_BUTTON,0,0,28,14,L"SDK"};
    auto id=ui->create(ui->context,&button);
    if (!id || ui->open(ui->context,id,YR_UI_PASS)) return id;
    ui->close(ui->context,id);
    return 0;
}
extern "C" __declspec(dllexport) int32_t __cdecl YRPP_ReadPose(
    const YR_TechnoRefV1* ref,int32_t expected,YR_ObjectPoseV1* out)
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    if (!ref) return YR_TECHNO_INVALID;
    YRpp::PoseView view;
    const auto status=s1_reader.ReadPose(*ref,view,expected);
    if (status==YR_TECHNO_OK) *out=view.value;
    return status;
}
extern "C" __declspec(dllexport) int32_t __cdecl YRPP_S1_Read(const YR_TechnoRefV1* ref, int32_t expected, YR_FootSnapshotV1* out) {
    return YRpp::InspectFoot(s1_reader, ref, expected, out);
}
extern "C" __declspec(dllexport) int32_t __cdecl YRPP_ReadArea(
    const YR_TechnoRefV1* observer, int32_t x, int32_t y, int32_t radius, int32_t layer, YR_AreaSnapshotV1* out)
{
    if (!out) return YR_TECHNO_INVALID;
    return s1_reader.ReadArea({x,y},radius,layer,observer,*out);
}
extern "C" __declspec(dllexport) int32_t __cdecl YRPP_ReadStatus(
    const YR_TechnoRefV1* ref,int32_t expected,int32_t slot,YR_ActorStatusV1* out)
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    if (!ref) return YR_TECHNO_INVALID;
    YRpp::StatusView view;
    const auto status=s1_reader.ReadStatus(*ref,view,slot,expected);
    if (status==YR_TECHNO_OK) *out=view.value;
    return status;
}
// Test-only. Keep the project's own legacy house mask and bridge semantics.
extern "C" __declspec(dllexport) int32_t __cdecl YRPP_CellEligible(
    const YR_TechnoRefV1* observer, int32_t x, int32_t y, uint8_t targets, uint8_t houses, int32_t* out)
{
    if (!out) return YR_TECHNO_INVALID;
    bool eligible = false;
    const auto status = YRpp::EnumFunctions::AreCellAndObjectsEligible(s1_reader, {x,y},
        static_cast<YRpp::AffectedTarget>(targets), static_cast<YRpp::AffectedHouse>(houses),
        observer, true, true, true, eligible);
    *out = eligible ? 1 : 0;
    return status;
}
#endif
#include "phase3_services.h"
#include "yrpp_b2_plans.h"
#include "power_enhancer.h"
#include "directional_armor.h"
#include "shield_policy.h"
extern "C" const YR_ShieldPolicyV1* PhobosShieldAPI();
extern "C" const YR_DirectionalArmorV1* PhobosArmorAPI();
#include "attach_effect.h"
#include "interceptor_policy.h"
extern "C" const YR_InterceptorV1* PhobosInterceptorAPI();
extern "C" const YR_AttachEffectV1* PhobosAttachAPI();
extern "C" const YR_PowerEnhancerV1* PhobosEnhancerAPI();
#include "factory_bars.h"
#include "cinema.h"
#include "../sdk/companion_ui.h"
#include "tooltip_api.h"
#include "techno_policy_api.h"
#include "map_variables.h"
#include "team_load_api.h"
#include "team_chrono_api.h"
#include "team_repair_api.h"
#include "team_flow_api.h"
#include "team_combat_api.h"
#include "team_decisions_api.h"
#include "ai_field_api.h"
extern "C" const PhobosAIFieldV1* PhobosAIFieldAPI();
extern "C" const PhobosAIFieldV1* PhobosAIFieldLegacyAPI();
extern "C" const PhobosTeamDecisionsV1* PhobosTeamDecisionsAPI();
extern "C" const PhobosTeamDecisionsV1* PhobosTeamDecisionsLegacyAPI();
#include "ai_conditions_api.h"
extern "C" const PhobosAIConditionsV1* PhobosAIConditionsAPI();
#include "team_raid_api.h"
extern "C" const PhobosTeamRaidV1* PhobosTeamRaidAPI();
extern "C" const PhobosTeamCombatV1* PhobosTeamCombatAPI();
#include "team_orders_api.h"
#include "map_actions_api.h"
#include "map_events_api.h"
#include "build_limits_api.h"
extern "C" const PhobosBuildLimitsV1* PhobosBuildLimitsAPI();
#include "banner_api.h"
extern "C" const PhobosBannerV1* PhobosBannerAPI();
#include "drop_crate_api.h"
extern "C" const PhobosDropCrateV1* PhobosDropCrateAPI();
#include "mission_api.h"
extern "C" const PhobosMissionV1* PhobosMissionAPI();
#include "house_actions_api.h"
extern "C" const PhobosHouseActionsV1* PhobosHouseActionsAPI();
#include "strike_api.h"
extern "C" const PhobosMapStrikeV1* PhobosMapStrikeAPI();
extern "C" const PhobosMapEventsV1* PhobosMapEventsAPI();
extern "C" const PhobosMapVariablesV1* PhobosMapVariablesAPI();
extern "C" const PhobosTeamLoadV1* PhobosTeamLoadAPI();
extern "C" const PhobosTeamChronoV1* PhobosTeamChronoAPI();
extern "C" const PhobosTeamRepairV1* PhobosTeamRepairAPI();
extern "C" const PhobosTeamFlowV1* PhobosTeamFlowAPI();
extern "C" const PhobosTeamOrdersV1* PhobosTeamOrdersAPI();
extern "C" const PhobosMapActionsV1* PhobosMapActionsAPI();
#include "queue_policy.h"
#include "range_policy.h"
#include "placing_api.h"
extern "C" const PhobosPlacingV1* PhobosPlacingAPI();
#include "adjacency_api.h"
extern "C" const PhobosAdjacencyV1* PhobosAdjacencyAPI();
#include "range_extras.h"
extern "C" const YR_RangeExtrasV1* PhobosRangeExtrasAPI();
extern "C" const YR_RangeFilterV1* PhobosProvidersAPI();
extern "C" const YR_QueuePolicyV1* PhobosQueuePolicyAPI();
const YR_BuildingPolicyV1* BuildingPolicyAPI();
extern "C" const PhobosTechnoPolicyV1* PhobosTechnoPolicyAPI();

extern "C" const PhobosTooltipV1* PhobosTooltipAPI();
extern "C" const void* PhobosCameoOrderAPI();
extern "C" uint32_t PhobosCameoOrderAPISize();

extern "C" const void* PhobosSelectedAPI();
extern "C" const YR_FactoryBarsV1* PhobosFactoryBarsAPI();
extern "C" uint32_t PhobosSelectedAPISize();
extern "C" const void* PhobosSWBarAPI();
extern "C" uint32_t PhobosSWBarAPISize();
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <new>

namespace {
#include "save_policy.inc"
#include "debug_session.inc"
// Ext/Sidebar/SelectedButton/SelectedInfoClass.cpp, SelectFactoryProductionTab.
// Explicit pages 4 and 5 do not select the mixed tab on a four-page HUD.
int32_t __cdecl FactoryPage(int32_t kind, int32_t configured, int32_t active, int32_t six) noexcept
{
    if (configured >= 0) return configured < (six ? 6 : 4) ? configured : -1;
    switch (kind) {
        case PH_TAB_BUILDING: return active == 0 ? 1 : 0;
        case PH_TAB_INFANTRY: return 2;
        case PH_TAB_UNIT: return 3;
        case PH_TAB_NAVAL: return six ? 4 : 3;
        case PH_TAB_AIRCRAFT: return six ? 5 : 3;
        default: return -1;
    }
}

int32_t __cdecl BindInput(const YR_SidebarConfigV2* cfg,const char* section,PH_InputOptionsV1* out,uint32_t n);
int32_t __cdecl BindSaveShot(const YR_SidebarConfigV2* cfg,YR_SaveShotPlanV1* out,uint32_t n) noexcept {
    if (!cfg || !cfg->read || !out || n<sizeof(*out)) return 0;
    YR_SaveShotPlanV1 plan{1,320,200};
    const auto option=[&](const char* key,int32_t& value,bool flag=false) {
        return YRpp::Ini::Read<80>(*cfg,"Phobos.SaveShot",key,YR_INI_PLAYER,YR_INI_PLAYER,[&](auto v) {
            return flag ? PhobosRules::Text::ParseBool(v,value) : YRpp::Ini::Integer(v,value);
        })!=YRpp::Ini::Result::Invalid;
    };
    if (!option("Enable",plan.enabled,true) || !option("Width",plan.width) ||
        !option("PreviewWidth",plan.preview)) return 0;
    plan.width=std::clamp(plan.width,96,640);
    plan.preview=std::clamp(plan.preview,120,420);
    *out=plan;
    return 1;
}
// Platform menu layout, matching the original Phobos UI toolbar. This policy
// is stateless. The engine owns the hit regions and all resource lifetimes.
int32_t __cdecl MenuLayout(int32_t w,int32_t h,int32_t gx,int32_t gy,int32_t category,
                           YR_MenuLayoutV1* out,uint32_t bytes) noexcept {
    if (!out || bytes<sizeof(*out) || w<276 || h<180 || category < -1 || category>2) return 0;
    constexpr int barWidth=44,barHeight=164;
    const int x=std::clamp(gx<0 ? w-barWidth-12 : gx-barWidth-8,8,w-barWidth-8);
    const int y=std::clamp(gx<0 ? (h-barHeight)/2 : gy-barHeight/2,8,h-barHeight-8);
    const int rows=category==0 ? 3 : category==1 ? 1 : 4;
    const int left=x-206;
    const int top=std::clamp(y+category*40,8,h-8-(rows*32+4));
    const int sub=left>=8 ? left : x+barWidth+6;
    if (sub+200>w) return 0;
    *out={x,y,sub,top,36,4,28,200,0x7396aa,0x102332,0x1b394b,0x346980,0xe7f2fa,0xffd77a,
        {"sidebar_full.pcx","protocol.pcx","zoom_in.pcx"}};
    return 1;
}

struct Sidebar {
    PhobosSimulation::State simulation;
    YR_BeamTrailsV1 boltTrails{{sizeof(YR_BeamTrailsV1),&simulation.trails,
        [](const void* p,int32_t tick,void* user,YR_BoltSinkV1 sink) {
            if (p && sink) static_cast<const PhobosTrails::Runtime*>(p)->visitBolts(
                tick,PhobosSimulation::local.hideTrails,user,sink);
        }},[](const void* p,int32_t tick,void* user,YR_RadSinkV1 sink) {
            if (p && sink) static_cast<const PhobosTrails::Runtime*>(p)->visitBeams(
                tick,PhobosSimulation::local.hideTrails,user,sink);
        }};
    YR_ExtensionHostV1 logger{};
    YR_PlatformHudV1 hud{{{{{sizeof(YR_PlatformHudV1), nullptr}, FactoryPage},
        PhobosRules::display_options, BindInput},nullptr,BindSaveShot},MenuLayout};
    PhobosCinema::Bridge cinema{};
    bool hideTotal = false, onlyTotal = false, percentage = false;
    double harvestYellow = 0.99, harvestRed = 0.50;
    uint32_t harvestGood = YR_TOOLTIP_RGB, harvestWarn = 0xffff00, harvestBad = 0xff0000;
    int hx = 50, hy = 2, offsetX = 0, offsetY = 0, gdi = -1;
    wchar_t harvestLabel[64] = L"\u26cf";
    int limit = 143;
    bool smooth = true, power = false, weeds = false;
    double yellow = 0.75, red = 1.0;
    int px = -70, py = 2, wx = 50, wy = 2;
    uint32_t green = 0x00ff00, warning = 0xffff00, danger = 0xff0000, grey = 0x808080;
    uint32_t weedColor = YR_TOOLTIP_RGB, align = YR_ALIGN_LEFT;
    wchar_t label[64] = L"\u26a1", blackout[64] = L"\u26a1\u274c";
};

int Boolean(const char* v, int fallback) {
    if (!_stricmp(v, "true") || !_stricmp(v, "yes") || !strcmp(v, "1")) return 1;
    if (!_stricmp(v, "false") || !_stricmp(v, "no") || !strcmp(v, "0")) return 0;
    return fallback;
}

struct Options {
    const YR_SidebarConfigV2& config;
    char value[256]{};

    const char* Read(uint32_t source, const char* section, const char* key) {
        value[0] = 0;
        if (section && *section) config.read(config.context, source, section, key, value, sizeof(value));
        value[sizeof(value) - 1] = 0;
        return value;
    }
    bool Enabled(const char* key, bool player = false) {
        const char* v = player ? Read(YR_INI_PLAYER, "Phobos", key) : Read(YR_INI_UI, "Sidebar", key);
        return Boolean(v, player) != 0;
    }
    double Ratio(const char* key, double fallback) {
        const char* v = Read(YR_INI_UI, "Sidebar", key);
        char* end = nullptr;
        const double result = std::strtod(v, &end);
        if (v == end || !std::isfinite(result)) return fallback;
        if (!strcmp(end, "%")) return result / 100.0;
        return *end ? fallback : result;
    }
    const char* Side(const char* key) { return Read(YR_INI_RULES, config.side, key); }
    void Label(const char* key, wchar_t (&out)[64], const char* section = "ToolTips") {
        const char* v = Read(YR_INI_UI, section, key);
        if (!*v || !_stricmp(v, "<none>") || !_stricmp(v, "none") || !config.localize) return;
        const auto* text = config.localize(config.context, v);
        if (text && *text) wcsncpy_s(out, text, _TRUNCATE);
    }
};

bool Number(const char*& p, int& out, bool comma = false)
{
    errno = 0;
    char* end = nullptr;
    const long result = std::strtol(p, &end, 10);
    if (p == end || errno == ERANGE) return false;
    end += std::strspn(end, " \t");
    if (*end != (comma ? ',' : '\0')) return false;
    p = end + (comma ? 1 : 0);
    out = int(result);
    return true;
}

void Offset(const char* v, int& x, int& y)
{
    int dx, dy;
    if (Number(v, dx, true) && Number(v, dy) && dx >= -32000 && dx <= 32000 && dy >= -32000 && dy <= 32000) {
        x += dx;
        y += dy;
    }
}

void Color(const char* v, uint32_t& rgb)
{
    int r, g, b;
    if (Number(v, r, true) && Number(v, g, true) && Number(v, b) &&
        unsigned(r) <= 255 && unsigned(g) <= 255 && unsigned(b) <= 255)
        rgb = (r << 16) | (g << 8) | b;
}

int32_t __cdecl Start(const YR_ExtensionHostV1* host, void** state)
{
    if (!host || host->struct_size < sizeof(*host) || host->abi_version != YR_EXTENSION_ABI_V2 || !state) return 1;
    *state = new (std::nothrow) Sidebar;
    if (!*state) return 1;
    static_cast<Sidebar*>(*state)->logger=*host;
    if (host->log) host->log(host->log_context, "Phobos-x64 native extensions ready (ABI 2)");
    return 0;
}

int32_t __cdecl BindInput(const YR_SidebarConfigV2* cfg,const char* section,PH_InputOptionsV1* out,uint32_t n) {
    if (!cfg) {
        const auto next=PhobosSimulation::local.damageRevision+1;
        PhobosSimulation::local={};
        DebugSession::settings={};
        PhobosSimulation::local.damageRevision=next;
    }
    const auto result=PhobosRules::input_options(cfg,section,out,n);
    if (result>=0 && cfg && cfg->read && section && !_stricmp(section,"Phobos")) {
        Options ini{*cfg};
        auto& preferences=PhobosSimulation::local;
        // Optional local WWKey mapping. The host still dispatches native commands first.
        auto binding=[&](const char* name)->uint32_t {
            return PhobosClient::binding(*cfg,name);
        };
        DebugSession::Bind(*cfg,binding);
        const char* delay=ini.Read(YR_INI_PLAYER,"Phobos","SkipFrameDelay");
        int32_t period{};
        preferences.skip=delay && YRpp::Ini::Integer(delay,period) && period>=2 ? period : 0;
        preferences.inspectorKey=PhobosClient::allowed(*cfg,"DebugToolEnabled",false) ? binding("CrimViewerEx"):0;
        preferences.reload=binding("Manual Reload Ammo");
        preferences.aggressive=binding("Toggle Aggressive Stance");
        preferences.ceaseFire=binding("Toggle Cease Fire Stance");
        preferences.display.bind(*cfg);
        preferences.damage=(preferences.display.defaults&PhobosClient::Damage)!=0;
        ++preferences.damageRevision;
        preferences.noMove.bind(*cfg,(out->present&32) && out->switch_no_move);
        const bool deselect=PhobosClient::allowed(*cfg,"DeselectObjectKeysEnabled");
        preferences.one=deselect ? binding("DeselectOne") : 0;
        preferences.five=deselect ? binding("DeselectFive") : 0;
        preferences.idle=PhobosClient::allowed(*cfg,"NextIdleHarvesterKeyEnabled") ? binding("Next Idle Harvester") : 0;
        preferences.captured=(out->present&16) && out->select_captured ? binding("Select Captured Units") : 0;
        preferences.clock.bind(*cfg);
        preferences.hideEffects.bind(*cfg);
        preferences.subtitles.bind(*cfg,binding("Toggle Message Label"));
        preferences.digital=Boolean(ini.Read(YR_INI_PLAYER,"Phobos","DigitalDisplay.Enable"),0)!=0;
        preferences.selectBox=Boolean(ini.Read(YR_INI_PLAYER,"Phobos","EnableSelectBox"),0)!=0;
        preferences.showBriefing=Boolean(ini.Read(YR_INI_PLAYER,"Phobos","ShowBriefing"),1)!=0;
        preferences.hideTrails=Boolean(ini.Read(YR_INI_PLAYER,"Phobos","HideLaserTrailEffects"),0)!=0;
    preferences.icons=Boolean(ini.Read(YR_INI_PLAYER,"Phobos","AE.StatusIcons"),0)!=0;
        preferences.selected=Boolean(ini.Read(YR_INI_PLAYER,"Phobos","AE.StatusIcons.OnlySelected"),0)!=0;
        const char* point=ini.Read(YR_INI_PLAYER,"Phobos","AE.StatusIcons.Offset");
        int x=0,y=-6;
        if (!point || !Number(point,x,true) || !Number(point,y)) {x=0;y=-6;}
        preferences.x=x;preferences.y=y;
        PhobosSimulation::local.playerSplit=Boolean(ini.Read(YR_INI_PLAYER,"Phobos","TypeSelectUseIFVMode"),1)!=0;
        PhobosSimulation::local.debugPaths=Boolean(ini.Read(YR_INI_RULES,"GlobalControls","DebugPlanningPaths"),0)!=0;
    }
    return result;
}

void __cdecl Stop(void* state) {
    if (state && DebugSession::active==&static_cast<Sidebar*>(state)->logger) {
        DebugSession::active=nullptr;DebugSession::settings={};
    }
    delete static_cast<Sidebar*>(state);
}

uint32_t __cdecl Configure(void* state, const YR_SidebarConfigV2* config)
{
    auto& s = *static_cast<Sidebar*>(state);
    const auto bridge = s.hud;
    const auto logger=s.logger;
    const auto cinema = s.cinema;
    auto rules=std::move(s.simulation);
    s = Sidebar{};
    s.boltTrails.base.context=&s.simulation.trails;
    s.simulation=std::move(rules);
    s.hud = bridge;
    s.simulation.notifications.translate(config);
    s.logger=logger;
    s.cinema = cinema;
    if (!config || !config->read) return 0;
    Options ini{*config};
    const char* step = ini.Read(YR_INI_UI, "Sidebar", "CreditsIndicator.MaxStep");
    Number(step, s.limit);
    const char* smooth = ini.Read(YR_INI_UI, "Sidebar", "CreditsIndicator.Smooth");
    s.smooth = _stricmp(smooth, "no") && _stricmp(smooth, "false") && strcmp(smooth, "0");
    uint32_t inputs = (!s.smooth || s.limit != 143) ? YR_UI_CREDITS : 0;
    s.power = ini.Enabled("PowerDelta.Show") && ini.Enabled("ShowPowerDelta", true);
    s.weeds = ini.Enabled("WeedsCounter.Show") && ini.Enabled("ShowWeedsCounter", true);
    if (s.power) {
        inputs |= YR_UI_POWER;
        s.yellow = ini.Ratio("PowerDelta.ConditionYellow", s.yellow);
        s.red = ini.Ratio("PowerDelta.ConditionRed", s.red);
        ini.Label("PowerLabel", s.label);
        ini.Label("PowerBlackoutLabel", s.blackout);
        Offset(ini.Side("Sidebar.PowerDelta.Offset"), s.px, s.py);
        Color(ini.Side("Sidebar.PowerDelta.ColorGreen"), s.green);
        Color(ini.Side("Sidebar.PowerDelta.ColorYellow"), s.warning);
        Color(ini.Side("Sidebar.PowerDelta.ColorRed"), s.danger);
        Color(ini.Side("Sidebar.PowerDelta.ColorGrey"), s.grey);
        const char* align = ini.Side("Sidebar.PowerDelta.Align");
        if (!_stricmp(align, "right")) s.align = YR_ALIGN_RIGHT;
        if (!_stricmp(align, "center") || !_stricmp(align, "centre")) s.align = YR_ALIGN_CENTER;
    }
    if (s.weeds) {
        inputs |= YR_UI_WEEDS;
        Offset(ini.Side("Sidebar.WeedsCounter.Offset"), s.wx, s.wy);
        Color(ini.Side("Sidebar.WeedsCounter.Color"), s.weedColor);
    }
    s.percentage = Boolean(ini.Read(YR_INI_RULES, "AudioVisual", "SuperWeaponTimer.Percentage"), 0) != 0;
    if (ini.Enabled("HarvesterCounter.Show") && ini.Enabled("ShowHarvesterCounter", true)) {
        inputs |= YR_UI_HARVEST;
        s.harvestYellow = ini.Ratio("HarvesterCounter.ConditionYellow", s.harvestYellow);
        s.harvestRed = ini.Ratio("HarvesterCounter.ConditionRed", s.harvestRed);
        ini.Label("HarvesterCounter.Label", s.harvestLabel, "Sidebar");
        Offset(ini.Side("Sidebar.HarvesterCounter.Offset"), s.hx, s.hy);
        s.hideTotal = Boolean(ini.Side("Sidebar.HarvesterCounter.HideMaxValue"), 0) != 0;
        s.onlyTotal = Boolean(ini.Side("Sidebar.HarvesterCounter.OnlyMaxValue"), 0) != 0;
        Color(ini.Side("Sidebar.HarvesterCounter.ColorGreen"), s.harvestGood);
        Color(ini.Side("Sidebar.HarvesterCounter.ColorYellow"), s.harvestWarn);
        Color(ini.Side("Sidebar.HarvesterCounter.ColorRed"), s.harvestBad);
    }
    if (ini.Enabled("ProducingProgress.Show")) {
        inputs |= YR_UI_PROGRESS;
        s.gdi = Boolean(ini.Side("Sidebar.GDIPositions"), -1);
        if (config->context)
            s.gdi = Boolean(ini.Read(YR_INI_MAP,config->side,"Sidebar.GDIPositions"),s.gdi);
        Offset(ini.Side("Sidebar.ProducingProgress.Offset"), s.offsetX, s.offsetY);
    }
    return inputs;
}

int32_t __cdecl Step(void* state, int32_t distance)
{
    const auto& s = *static_cast<const Sidebar*>(state);
    const int step = s.smooth ? std::max(1, distance / 8) : distance;
    return s.limit > 0 ? std::min(s.limit, step) : step;
}

void __cdecl Labels(void* state, const YR_SidebarValuesV2* v, YR_SidebarLabelsV2* out)
{
    const auto& s = *static_cast<const Sidebar*>(state);
    if (s.power && v->has_buildings) {
        auto& p = out->power;
        p.x = s.px;
        p.y = s.py;
        p.alignment = s.align;
        if (v->blackout) {
            p.rgb = s.grey;
            wcscpy_s(p.text, s.blackout);
        } else {
            const double ratio = v->output ? double(v->drain) / v->output : v->drain ? s.red * 2 : s.yellow;
            p.rgb = ratio < s.yellow ? s.green : ratio <= s.red ? s.warning : s.danger;
            swprintf_s(p.text, L"%ls%+lld", s.label, int64_t(v->output) - v->drain);
        }
    }
    if (s.weeds) {
        auto& w = out->weeds;
        w.x = s.wx;
        w.y = s.wy;
        w.rgb = s.weedColor;
        w.alignment = YR_ALIGN_CENTER;
        swprintf_s(w.text, L"%d", v->weeds);
    }
}
int32_t __cdecl Counted(void*, const YR_SidebarConfigV2* config, const char* type, int32_t normal)
{
    Options ini{*config};
    return Boolean(ini.Read(YR_INI_RULES, type, "Harvester.Counted"), normal);
}

void __cdecl Harvest(void* state, int32_t active, int32_t total, YR_SidebarLabelV2* out)
{
    const auto& s = *static_cast<Sidebar*>(state);
    const double ratio = total > 0 ? double(active) / total : 1.0;
    out->rgb = ratio > s.harvestYellow ? s.harvestGood : ratio > s.harvestRed ? s.harvestWarn : s.harvestBad;
    out->x = s.hx;
    out->y = s.hy;
    out->alignment = YR_ALIGN_CENTER;
    if (s.hideTotal || s.onlyTotal)
        swprintf_s(out->text, L"%ls%d", s.harvestLabel, s.hideTotal ? active : total);
    else
        swprintf_s(out->text, L"%ls%d/%d", s.harvestLabel, active, total);
}

void __cdecl Progress(void* state, int32_t side, YR_TabV2* tabs)
{
    const auto& s = *static_cast<Sidebar*>(state);
    const bool allied = s.gdi < 0 ? side == 0 : s.gdi != 0;
    for (int i = 0; i < 4; ++i) {
        auto& t = tabs[i];
        t.x = s.offsetX + (allied ? 26 + i * 29 : 20 + i * 32);
        t.y = s.offsetY + 197;
        t.frame = t.frames > 0 && t.stage >= 0
            ? int(int64_t(std::min(54, t.stage)) * (t.frames - 1) / 54) : -1;
    }
}

void __cdecl TimerStyle(void* state, const YR_SidebarConfigV2* config, const char* type, YR_TimerStyleV2* style)
{
    Options ini{*config};
    const char* priority = ini.Read(YR_INI_RULES, type, "ShowTimer.Priority");
    style->priority = 0;
    Number(priority, style->priority);
    style->percentage = Boolean(ini.Read(YR_INI_RULES, type, "ShowTimer.Percentage"), static_cast<Sidebar*>(state)->percentage);
}

void __cdecl TimerText(void*, int32_t remaining, int32_t duration, wchar_t* text, uint32_t capacity)
{
    const double fraction = duration > 0 ? std::clamp(1.0 - double(remaining) / duration, 0.0, 1.0) : 1.0;
    if (text && capacity) _snwprintf_s(text, capacity, _TRUNCATE, L"%.2f%%", fraction * 100.0);
}
} // namespace

extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t version)
{
    static const YR_ExtensionApiV2Display api = {
        {{sizeof(YR_ExtensionApiV2Display), YR_EXTENSION_ABI_V2, Start, Stop, nullptr}, Configure, Step, Labels},
        {Counted, Harvest, Progress, TimerStyle, TimerText}
    };
    return version == YR_EXTENSION_ABI_V2 ? &api.prefix.base : nullptr;
}

#include "airport_exit.inc"

extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t version)
{
    static const YR_ServiceHooksV1 hooks{
        sizeof(hooks), YR_SERVICES_ABI_V1,
        [](void* state, const YR_ServicesV1* registry) -> int32_t {
            if (!registry || registry->struct_size < sizeof(*registry) || !registry->publish ||
                registry->abi_version != YR_SERVICES_ABI_V1) return 1;
            if (!state || PhobosCinema::Publish(static_cast<Sidebar*>(state)->cinema, registry)) return 1;
            auto& hud = static_cast<Sidebar*>(state)->hud;
            auto& bolts=static_cast<Sidebar*>(state)->boltTrails;
            const auto* placing = PhobosPlacingAPI();
            auto publish = registry->publish;
            static constexpr YR_GroupOrderV1 group{sizeof(group),
        [](uint32_t stage,uint32_t count,int32_t type,int32_t owned,int32_t airborne)->int32_t {
            // Both own and allied transports qualify. The host enforces
            // force keys, available seats and the member-specific command.
            return (stage==YR_GROUP_HOVER || stage==YR_GROUP_CLICK) && count>=2 &&
                type>=0 && unsigned(owned)<=1 && unsigned(airborne)<=1;
        }};
    return publish(registry->context,YR_GROUP_ORDER_SERVICE,1,&group,sizeof(group))
        || publish(registry->context,YR_UNIT_OVERRIDE_SERVICE,1,PhobosUnitOverride(),sizeof(YR_UnitOverrideV1))
                || publish(registry->context, YR_ATTACH_EFFECT_SERVICE, 1, PhobosAttachAPI(), sizeof(YR_AttachEditsV1))
                || publish(registry->context,YR_BOLT_TRAILS_SERVICE,1,&bolts,sizeof(bolts))
                || publish(registry->context,YR_INTERCEPTOR_SERVICE,1,PhobosInterceptorAPI(),sizeof(YR_InterceptorV1))
                || publish(registry->context, PH_AIRPORT_EXIT_SERVICE, 1, &AirportExitAPI, sizeof(AirportExitAPI))
                || publish(registry->context, "Phobos.SelectedDisplay", 1, PhobosSelectedAPI(), PhobosSelectedAPISize())
                || publish(registry->context, YR_FACTORY_BARS_SERVICE, 1, PhobosFactoryBarsAPI(), sizeof(YR_ProgressBarsV1))
                || publish(registry->context, "Phobos.SWSidebar", 1, PhobosSWBarAPI(), PhobosSWBarAPISize())
                || publish(registry->context, "Phobos.Tooltips", 1, PhobosTooltipAPI(), PhobosTooltipAPI()->struct_size)
                || publish(registry->context, "Phobos.CameoOrder", 1, PhobosCameoOrderAPI(), PhobosCameoOrderAPISize())
                || publish(registry->context, PH_MAP_VARIABLES_SERVICE, 1, PhobosMapVariablesAPI(), sizeof(PhobosMapVariablesV1))
                || publish(registry->context, PH_TEAM_LOAD_SERVICE, 1, PhobosTeamLoadAPI(), sizeof(PhobosTeamLoadV1))
                || publish(registry->context, PH_TEAM_CHRONO_SERVICE, 1, PhobosTeamChronoAPI(), sizeof(PhobosTeamChronoV1))
                || publish(registry->context, PH_TEAM_REPAIR_SERVICE, 1, PhobosTeamRepairAPI(), sizeof(PhobosTeamRepairV1))
                || publish(registry->context, PH_AI_CONDITIONS_SERVICE, 1, PhobosAIConditionsAPI(), sizeof(PhobosTriggerRulesV1))
                || publish(registry->context, PH_TEAM_RAID_SERVICE, 1, PhobosTeamRaidAPI(), sizeof(PhobosTeamRaidV1))
                || publish(registry->context, PH_TEAM_COMBAT_SERVICE, 1, PhobosTeamCombatAPI(), sizeof(PhobosTeamCombatV1))
                || publish(registry->context, PH_TEAM_DECISIONS_SERVICE, 1, PhobosTeamDecisionsLegacyAPI(), sizeof(PhobosTeamDecisionsV1))
                || publish(registry->context, PH_TEAM_DECISIONS_SERVICE, 2, PhobosTeamDecisionsAPI(), sizeof(PhobosTeamDecisionsV1))
                || publish(registry->context, PH_AI_FIELD_SERVICE, 1, PhobosAIFieldLegacyAPI(), sizeof(PhobosAIFieldV1))
                || publish(registry->context, PH_AI_FIELD_SERVICE, 2, PhobosAIFieldAPI(), sizeof(PhobosAIFieldV1))
                || publish(registry->context, PH_TEAM_FLOW_SERVICE, 1, PhobosTeamFlowAPI(), sizeof(PhobosTeamFlowV1))
                || publish(registry->context, PH_TEAM_ORDERS_SERVICE, 1, PhobosTeamOrdersAPI(), sizeof(PhobosTeamOrdersV1))
                || publish(registry->context, PH_BUILD_LIMITS_SERVICE, 1, PhobosBuildLimitsAPI(), sizeof(PhobosBuildLimitsV1))
                || publish(registry->context, PH_BANNER_SERVICE, 1, PhobosBannerAPI(), sizeof(PhobosBannerV1))
                || publish(registry->context, PH_DROP_CRATE_SERVICE, 1, PhobosDropCrateAPI(), sizeof(PhobosDropCrateV1))
                || publish(registry->context, PH_MISSION_SERVICE, 1, PhobosMissionAPI(), sizeof(PhobosMissionV1))
                || publish(registry->context, PH_HOUSE_ACTIONS_SERVICE, 1, PhobosHouseActionsAPI(), sizeof(PhobosHouseActionsV1))
                || publish(registry->context, PH_STRIKE_SERVICE, 1, PhobosMapStrikeAPI(), sizeof(PhobosMapStrikeV1))
                || publish(registry->context, PH_MAP_EVENTS_SERVICE, 1, PhobosMapEventsAPI(), sizeof(PhobosMapEventsV1))
                || publish(registry->context, PH_MAP_ACTIONS_SERVICE, 1, PhobosMapActionsAPI(), sizeof(PhobosMapActionsV1))
                || publish(registry->context,YR_SHIELD_POLICY_SERVICE,1,PhobosShieldAPI(),sizeof(PH_ShieldBindingV1))
                || publish(registry->context,YR_DIRECTIONAL_ARMOR_SERVICE,1,PhobosArmorAPI(),sizeof(YR_DirectionalFactorV1))
                || publish(registry->context,YR_POWER_ENHANCER_SERVICE,1,PhobosEnhancerAPI(),sizeof(YR_PowerEnhancerV1))
                || publish(registry->context, PH_TECHNO_POLICY_SERVICE, 1, PhobosTechnoPolicyAPI(), sizeof(PH_TypePlanRulesV1))
                || publish(registry->context, YR_QUEUE_POLICY_SERVICE, 1, PhobosQueuePolicyAPI(), sizeof(YR_QueuePolicyV1))
                || publish(registry->context, PH_PLACING_SERVICE, 1, placing, placing->struct_size)
                || publish(registry->context, PH_ADJACENCY_SERVICE, 1, PhobosAdjacencyAPI(), sizeof(PhobosAdjacencyV1))
                || publish(registry->context,YR_DISGUISE_VIEW_SERVICE,1,&PhobosSimulation::disguiseView,sizeof(YR_DisguiseViewV1))
        || publish(registry->context, YR_RANGE_FILTER_SERVICE, 1, PhobosProvidersAPI(), sizeof(YR_RangeFilterV1))
                || publish(registry->context, YR_RANGE_EXTRAS_SERVICE, 1, PhobosRangeExtrasAPI(), sizeof(YR_RangeExtrasV1))
                || publish(registry->context,YR_PROJECTILE_RULES_SERVICE,1,PhobosProjectileRulesAPI(),sizeof(*PhobosProjectileRulesAPI()))
                || publish(registry->context,YR_SUPER_RULES_SERVICE,1,PhobosSuperRulesAPI(),PhobosSuperRulesAPI()->struct_size)
                || publish(registry->context,YR_WORLD_RULES_SERVICE,1,&WorldWithSavePlans(),sizeof(YR_MapPlansV1))
                || publish(registry->context,YR_AI_ROUTES_SERVICE,1,PhobosAIRoutesAPI(),sizeof(YR_TeamPlansV1))
                || publish(registry->context,YR_AI_PLANNING_SERVICE,1,PhobosAIPlanningAPI(),PhobosAIPlanningAPI()->struct_size)
                || publish(registry->context,YR_ART_RULES_SERVICE,1,PhobosArtRulesAPI(),sizeof(*PhobosArtRulesAPI()))
                || publish(registry->context,YR_LOCAL_SESSION_SERVICE,1,&DebugSession::api,sizeof(DebugSession::api))
                || publish(registry->context, "Phobos.HUD", 1, &hud, sizeof(hud));
        },
        [](void* state, const YR_ServicesV1* registry) -> int32_t {
            if (!YRpp::CanQuery(registry) || !state) return 1;
#ifdef YRPP_S1_PROBE
            s1_runtime.Connect(registry);
#endif
            if (!PhobosSimulation::Connect(static_cast<Sidebar*>(state)->simulation,registry)) return 1;
            auto& sidebar=*static_cast<Sidebar*>(state);
            sidebar.simulation.trajectoryLog=sidebar.logger.log;
            sidebar.simulation.trajectoryLogContext=sidebar.logger.log_context;
            DebugSession::active=&sidebar.logger;
            PhobosCinema::Connect(static_cast<Sidebar*>(state)->cinema, registry);
            auto& peer = static_cast<Sidebar*>(state)->hud.base.base.base.base.companion;
            peer = YRpp::FindV1<KaleidoscopeHudV1>(registry, "Kaleidoscope.HUD");
            return 0;
        },
        [](void* state) {
#ifdef YRPP_S1_PROBE
            s1_runtime.Disconnect();
#endif
            if (!state) return;
            static_cast<Sidebar*>(state)->hud.base.base.base.base.companion = nullptr;
            static_cast<Sidebar*>(state)->cinema.peer = nullptr;
            DebugSession::active=nullptr;DebugSession::settings={};
            PhobosSimulation::Disconnect(static_cast<Sidebar*>(state)->simulation);
            BuildingPolicyAPI()->reset();
            PhobosEnhancerAPI()->reset();
            PhobosArmorAPI()->begin(nullptr);
            PhobosShieldAPI()->begin(nullptr,nullptr);
            PhobosClearDeathRules();
            PhobosAttachAPI()->reset();
            PhobosInterceptorAPI()->reset();
        }
    };
    return version == YR_SERVICES_ABI_V1 ? &hooks : nullptr;
}
