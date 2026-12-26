// SPDX-License-Identifier: GPL-3.0-or-later
namespace DebugSession {
// One connected provider per DLL. Host logger belongs to Start..Stop.
// No actor or INI pointer is held between calls.
struct Settings {
    struct Speed {int period{},normal{},change{};} speeds[7]{};
    uint32_t toggle{},info{},viewer{},one{},five{},ten{},fifteen{},thirty{},sixty{};
    int campaign=-1;
    bool custom{};
};
Settings settings;
YR_ExtensionHostV1* active{};
template<class Binding>
void Bind(const YR_SidebarConfigV2& cfg,Binding key) {
    using PhobosRules::Rules;
    Settings next;
    const Rules general{cfg,"General"},controls{cfg,"GlobalControls"};
    if (controls.flag("DebugKeysEnabled",0)) {
        next.toggle=key("FrameByFrame");
        next.info=key("Dump ObjectInfo");
        next.one=key("Step1Frames");next.five=key("Step5Frames");
        next.ten=key("Step10Frames");next.fifteen=key("Step15Frames");
        next.thirty=key("Step30Frames");next.sixty=key("Step60Frames");
    }
    if (controls.flag("DebugToolEnabled",0)) next.viewer=key("CrimViewerEx");
    YRpp::Ini::Read<48>(cfg,"Phobos","CampaignDefaultGameSpeed",YR_INI_PLAYER,YR_INI_PLAYER,[&](auto v) {
        int32_t speed{};
        if (!YRpp::Ini::Integer(v,speed) || unsigned(speed)>6) return false;
        next.campaign=6-speed;return true;
    });
    next.custom=general.flag("CustomGS",0)!=0;
    // Seven fixed speed slots, only when explicitly enabled.
    if (next.custom) for (int n=0;n<=6;++n) {
        auto& r=next.speeds[6-n];
        char k[48]{};
        sprintf_s(k,"CustomGS%d.DefaultDelay",n);r.normal=6-general.number(k,n,0,6);
        sprintf_s(k,"CustomGS%d.ChangeDelay",n);r.change=6-general.number(k,n,0,6);
        sprintf_s(k,"CustomGS%d.ChangeInterval",n);r.period=general.number(k,0,1,INT_MAX);
    }
    settings=next;
}
int32_t __cdecl Delay(int32_t frame,int32_t native,int32_t campaign) noexcept {
    if (!active || frame<0 || unsigned(native)>6 || unsigned(campaign)>1) return -1;
    const int speed=campaign && native==2 && settings.campaign>=0 ? settings.campaign : native;
    if (!settings.custom) return speed==native ? -1 : speed;
    const auto& r=settings.speeds[speed];
    return r.period && frame%r.period==0 ? r.change : r.normal;
}
int32_t __cdecl Key(uint32_t plain,uint32_t mods,int32_t held) noexcept {
    if (!active || !plain || (plain&mods) || (plain|mods)>65535 || unsigned(held)>1) return 0;
    const auto key=plain|mods;
    if (key==settings.toggle) return YR_LOCAL_TOGGLE;
    if (key==settings.info && active->log) return YR_LOCAL_INSPECT;
    if (key==settings.viewer && active->log) {PhobosSimulation::local.inspector=!PhobosSimulation::local.inspector;return YR_LOCAL_TOOL;}
    if (!held) return 0;
    return key==settings.one ? 1 : key==settings.five ? 5 : key==settings.ten ? 10 :
        key==settings.fifteen ? 15 : key==settings.thirty ? 30 : key==settings.sixty ? 60 : 0;
}
int32_t __cdecl Inspect(int32_t request,const YR_LocalObjectV1* p) noexcept {
    if (!active || !active->log || !((request==YR_LOCAL_INSPECT && settings.info) ||
        (request==YR_LOCAL_TOOL && settings.viewer))) return 0;
    if (!p) {active->log(active->log_context,"Phobos: no hovered or selected object");return 1;}
    if (p->struct_size<sizeof(*p) || !p->actor.generation || !p->actor.registration || !p->name ||
        !*p->name || strnlen(p->name,128)>=128 || strpbrk(p->name,"\r\n")) return 0;
    char buffer[512]{};
    const int n=std::snprintf(buffer,sizeof(buffer),
        "Phobos %s frame=%d %s %s id=%d type=%d owner=%d hp=%d/%d ammo=%d mission=%d xyz=%d,%d,%d",
        request==YR_LOCAL_TOOL ? "viewer" : "inspect",p->frame,p->hovered ? "hover" : "selection",
        p->name,p->actor.id,p->type,p->owner,p->health,p->maximum,p->ammo,p->mission,p->x,p->y,p->z);
    if (n<=0 || n>=int(sizeof(buffer))) return 0;
    active->log(active->log_context,buffer);
    return 1;
}
const YR_LocalSessionV1 api{sizeof(api),Key,Inspect,Delay};
}
