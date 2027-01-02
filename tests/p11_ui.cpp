// SPDX-License-Identifier: GPL-3.0-or-later
// No game, peer DLL, simulation fixture or graphics device required.
#include "../src/p11_income.h"
#include "../src/p11_receipts.h"
#include "../src/p11_damage.h"
#include "../src/p11_subtitles.h"
#include "../src/p11_display.h"
#include "../src/p11_selection.h"
#include "../src/p11_digital.h"
#include "../src/p11_local.h"
#include "../src/rule_views.h"
#include "../src/local_clock.h"
#include "factory_bars.h"
#include "selected_display_api.h"
#include "tooltip_api.h"
#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cwchar>

extern "C" const PhobosTooltipV1* PhobosTooltipAPI();
extern "C" const YR_FactoryBarsV1* PhobosFactoryBarsAPI();
extern "C" const void* PhobosSelectedAPI();
extern "C" uint32_t PhobosSelectedAPISize();
static int checks;
static void Verify(bool ok,const char* why) {
    if (!ok) { std::fprintf(stderr,"FAIL: %s\n",why); std::exit(1); }
    ++checks;
    static const bool trace=[] {
        size_t size{};
        return getenv_s(&size,nullptr,0,"YR_PHOBOS_TRACE_CHECKS")==0 && size>1;
    }();
    if (trace) std::printf("OK %s\n",why);
}
static const wchar_t* __cdecl Localize(void*,const char* s) {
    return !strcmp(s,"TXT_MINE") ? L"M%" : nullptr;
}
#include "factory_bars.inc"
#include "tooltip_check.inc"
#include "selected_extra.inc"
#include "income_notice.inc"

namespace {
int reads,owner=7,status=YR_TECHNO_OK,siteType=91;
int32_t __cdecl Snapshot(const YR_TechnoRefV1* ref,int type,YR_TechnoSnapshotV1* out) {
    ++reads;
    if (type!=YR_TECHNO_ANY_TYPE || ref->registration!=24) return YR_TECHNO_EXPIRED;
    *out={siteType,owner,1,0};
    return status;
}
void Income() {
    PhobosIncome::Sites sites;
    YR_TechnoReaderV1 reader{offsetof(YR_TechnoReaderV1,read_effect_summary),Snapshot};
    YR_BEventV1 e{sizeof(e),YR_B_SETTLED};
    e.kind=YR_B_SETTLED_ORE;e.type_index=2;e.original=37;
    e.actor={1,24,11,YR_TECHNO_BUILDING};e.owner={3,7,1};
    auto resolve=[&]{return sites.resolve(e,&reader);};
    Verify(!resolve() && !reads,"U019 no configuration, no read");
    YR_SidebarConfigV2 cfg{};
    cfg.read=[](void*,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        const char* value="";
        if (!strcmp(section,"AudioVisual") && !strcmp(key,"DisplayIncome.AllowAI")) value="no";
        if (!strcmp(section,"ORE") && !strcmp(key,"DisplayIncome")) value="yes";
        if (!strcmp(section,"ORE") && !strcmp(key,"DisplayIncome.Offset")) value=layer==YR_INI_MAP ? "8,-9":"1,1";
        return std::snprintf(out,n,"%s",value);
    };
    auto parse=[](std::string_view){return -1;};
    sites.bind({cfg,"ORE"},91,parse);
    const auto* style=resolve();
    Verify(style && style->x==8 && style->y==-9 && !style->allowAI && reads==1 && e.original==37,
        "U019 actual site from snapshot, global AI veto, unchanged cash");
    e.kind=YR_B_SETTLED_GRIND;e.type_index=-1;e.original=INT_MIN;
    Verify(resolve() && e.original==INT_MIN && reads==2,"U019 signed grind is never negated");
    e.kind=YR_B_SETTLED_SHIELD;
    Verify(!resolve() && reads==2,"U019 no shield read");
    e.kind=YR_B_SETTLED_ORE;e.original=0;
    Verify(!resolve() && reads==2,"U019 no estimated cash");
    e.original=1;--e.struct_size;
    Verify(!resolve() && reads==2,"U019 short event");
    ++e.struct_size;--reader.struct_size;
    Verify(!resolve() && !sites.resolve(e,nullptr) && reads==2,"U019 missing or short reader");
    ++reader.struct_size;reader.read=nullptr;
    Verify(!resolve() && reads==2,"U019 absent reader callback");
    reader.read=Snapshot;owner=8;
    Verify(!resolve(),"U019 capture invalidates old receipt");
    e.owner.id=8;status=YR_TECHNO_LIMBO;
    Verify(!resolve(),"U019 temporary removal");
    status=YR_TECHNO_OK;siteType=2;
    Verify(!resolve(),"U019 conversion cannot use stale type or ore slot");
    siteType=91;e.actor.registration=23;
    Verify(!resolve(),"U019 expired identity");
    e.actor.registration=24;
    Verify(resolve()!=nullptr,"U019 restored current owner");
    sites.bind({cfg,"OFF"},91,parse);
    Verify(!resolve(),"U019 explicit rebind");
    sites.bind({cfg,"ORE"},91,parse);
    sites={};
    Verify(!resolve() && !sites.bound,"U019 disconnect and new scenario");
}
void SubtitleLimits() {
    PhobosDisplay::Subtitles state;
    PhobosDisplay::SubtitleOptions cfg;
    YR_SidebarConfigV2 ini{};
    ini.read=[](void*,uint32_t layer,const char*,const char* key,char* dst,uint32_t n)->int32_t {
        if (layer==YR_INI_RULES && !strcmp(key,"ToggleMessageListKeyEnabled")) return std::snprintf(dst,n,"no");
        if (layer!=YR_INI_PLAYER) return 0;
        if (!strcmp(key,"MessageDisplayInCenter")) return std::snprintf(dst,n,"yes");
        if (!strcmp(key,"MessageDisplayInCenter.LabelsCount")) return std::snprintf(dst,n,"-5");
        if (!strcmp(key,"MessageDisplayInCenter.RecordsCount")) return std::snprintf(dst,n,"0");
        if (!strcmp(key,"MessageDisplayInCenter.BoardOpacity")) return std::snprintf(dst,n,"300");
        return 0;
    };
    cfg.bind(ini,81);
    Verify(cfg.center && !cfg.hover && cfg.labels==1 && cfg.records==4 && cfg.opacity==100 && !cfg.key,
        "U016 settings bounds and U037 gate");
    YR_ControlsV1 controls{sizeof(controls)};
    state.attach(&controls);
    Verify(!state.ui && !state.toggle(cfg,5),"X143 missing functions");
    controls.struct_size=PhobosDisplay::Subtitles::Prefix-1;
    state.attach(&controls);
    Verify(!state.ui && !state.panel,"X143 short table");
    state.attach(nullptr);
    Verify(!state.generation && state.lines.empty(),"X143 disconnect");
}
void SkirmishColors() {
    PhobosDisplay::SkirmishColors policy;
    YR_BEventV1 e{sizeof(e),YR_B_UI_OPTION};
    e.kind=YR_B_UI_SCHEME;e.current=e.original=-1;
    YR_BReplyV1 r{sizeof(r)};
    auto choose=[&](int id,int count,int paired) {
        r.value=-77;e.instance=id;e.type_index=count;
        int code=policy.answer(e,r,paired);
        return code==YR_B_SET ? r.value : code==YR_B_PASS && r.value==-77 ? -1 : -2;
    };
    Verify(choose(6,36,36)==-1,"M016 default off");
    policy.enabled=true;
    Verify(choose(0,36,36)==1 && choose(6,36,36)==13,"M016 paired shaded lookup");
    Verify(choose(17,36,36)==35 && choose(18,36,36)==-1,"M016 beyond sixteen and boundary");
    Verify(choose(-2,36,36)==-1 && choose(-1,36,36)==-1,"M016 observer or random");
    Verify(choose(0,36,0)==-1 && choose(0,37,37)==-1 && choose(0,36,34)==-1,
        "M016 key service absent, unpaired or custom palette");
    Verify(choose(INT_MAX,36,36)==-1 && choose(INT_MAX/2-1,INT_MAX-1,INT_MAX-1)==INT_MAX-2,
        "M016 multiplication guarded");
    e.current=4;
    Verify(choose(8,36,36)==-1,"M016 prior UI provider wins");
    e.current=-1;e.kind=YR_B_UI_TIMER_BLINK;
    Verify(choose(8,36,36)==-1,"M016 other option untouched");
    e.kind=YR_B_UI_SCHEME;r.struct_size=0;
    Verify(choose(8,36,36)==-1,"M016 short response");
}
void DamageLabels() {
    static_assert(sizeof(YR_BEventV1)==192 && offsetof(YR_BEventV1,data)==112);
    static_assert(sizeof(YR_BEventV1{}.data.shield_settled)==8);
    PhobosDisplay::Digits number;
    Verify(number.damage(INT_MIN) && !strcmp(number.text,"+2147483648"),"M003 minimum heal");
    Verify(number.damage(15) && !strcmp(number.text,"-15") && !number.damage(0),"M003 sign and zero");
    PhobosDisplay::DamageLabels rows;
    YR_SidebarConfigV2 cfg{};
    cfg.read=[](void*,uint32_t src,const char* section,const char* key,char* dest,uint32_t cap)->int32_t {
        if (strcmp(key,"HiddenDamageNumbers")) return 0;
        if (src==YR_INI_ART && !strcmp(section,"ART")) return std::snprintf(dest,cap,"yes");
        if (src==YR_INI_RULES && !strcmp(section,"BAD")) return -1;
        if (src==YR_INI_RULES && !strcmp(section,"MAP")) return std::snprintf(dest,cap,"yes");
        if (src==YR_INI_MAP && !strcmp(section,"MAP")) return std::snprintf(dest,cap,"no");
        return 0;
    };
    rows.begin(5);
    rows.bind({cfg,"ART"},0);rows.bind({cfg,"MAP"},1);
    rows.bind({cfg,"BAD"},2);rows.bind({cfg,"OTHER"},3);
    Verify(!rows.visible[0] && rows.visible[1] && !rows.visible[2] && rows.visible[3] &&
        !rows.visible[4],"X113 art, map, failed, default, skipped catalog");
    static int reads,owner,type,tiles,y;
    static bool gray,red,green,cyan;
    reads=tiles=0;owner=7;type=81;
    YR_TechnoReaderV1 reader{sizeof(reader)};
    reader.read=[](const YR_TechnoRefV1* ref,int,YR_TechnoSnapshotV1* o)->int32_t {
        ++reads;
        if (ref->registration!=23) return YR_TECHNO_EXPIRED;
        *o={type,owner,50,0};return YR_TECHNO_OK;
    };
    reader.read_session=[](YR_SessionInfoV1* session)->int32_t {
        session->generation=9;session->local_id=7;session->local_slot=1;return YR_TECHNO_OK;
    };
    reader.read_owner=[](const YR_TechnoRefV1*,YR_OwnerInfoV1* o)->int32_t {
        o->id=owner;o->slot=1;return YR_TECHNO_OK;
    };
    YR_BEventV1 hit{sizeof(hit),YR_B_DAMAGED};
    hit.target={9,23,4,YR_TECHNO_UNIT};hit.actor={9,24,5,YR_TECHNO_INFANTRY};
    hit.owner={2,8,9};hit.original=15;hit.tick=20;
    auto add=[&](int ordinal=1){rows.receive(hit,&reader,9,ordinal);};
    add(-1);add(0);add(4);add(5);
    Verify(!reads && rows.windows.empty(),"X113 no reader on unknown or hidden ordinals");
    reader.struct_size=offsetof(YR_TechnoReaderV1,read_session);add();reader.struct_size=sizeof(reader);
    Verify(!reads && rows.windows.empty(),"X113 short prefix");
    owner=8;add();owner=7;
    Verify(rows.windows.empty(),"M003 foreign victim rejected");
    add();hit.original=-8;add();hit.original=15;
    Verify(rows.windows.size()==1 && rows.windows.at(23).hull.loss==15 &&
        rows.windows.at(23).heal.loss==-8,"M003 uses victim and keeps both channels");
    YR_BEventV1 shield{sizeof(shield),YR_B_SETTLED};
    shield.kind=YR_B_SETTLED_SHIELD;shield.actor=hit.target;shield.tick=20;shield.original=4;
    rows.receive(shield,&reader,9,1);
    Verify(rows.windows.at(23).shield.loss==4,"X113 confirmed shield loss");
    YR_BRenderV1 canvas{640,480};
    canvas.blend=[](const YR_BRasterV1* t)->int32_t {
        ++tiles;y=t->y;
        for (uint32_t i=0;i<t->count;++i) {
            auto color=t->pixels[i];
            gray|=color==0xff808080u;red|=color==0xffff0000u;
            green|=color==0xff00ff00u;cyan|=color==0xff16ffffu; // Mix GeneralUtils::DisplayDamageNumberString
        }
        return 1;
    };
    YR_BEventV1 m{sizeof(m),YR_B_MARKER};
    m.kind=YR_B_MARKER_AFTER;m.actor=hit.target;m.owner={1,7,9};m.position={140,160,0};
    m.data.marker.flags=YR_B_MARKER_OWN;m.data.marker.render=&canvas;m.data.marker.strength=10;
    auto draw=[&](int t){tiles=0;m.tick=t;rows.draw(m,&reader,9);return tiles;};
    Verify(draw(20)==3 && y==123 && gray && red && green && cyan,"X113 three colors and gray shadow");
    Verify(draw(30)==3 && y==118,"M003 rise");
    Verify(!draw(96) && rows.windows.empty(),"M003 expiry");
    // Mix: explicit zero bypasses the label, even if a forced break consumed
    // real HP. Damage uses the pre-residue value, including the sign.
    auto& detail=shield.data.shield_settled;
    detail={sizeof(detail),0};
    const int beforeBreak=reads;
    rows.receive(shield,&reader,9,1);
    Verify(rows.windows.empty() && reads==beforeBreak,"Mix forced shield break has no damage label");
    detail.display=125;
    rows.receive(shield,&reader,9,1);
    Verify(rows.windows.size()==1 && rows.windows.at(23).shield.loss==125,
        "Mix overkill label uses the clamped hit rather than remaining shield HP");
    shield.original=0;detail.display=-17;
    rows.receive(shield,&reader,9,1);
    Verify(rows.windows.at(23).shield.loss==-17 && rows.windows.at(23).heal.tick==-1,
        "Mix signed shield repair can have zero actual loss");
    detail.struct_size=sizeof(detail)-1;detail.display=567;
    shield.original=9;
    rows.receive(shield,&reader,9,1);
    Verify(rows.windows.at(23).shield.loss==9,"Mix short shield detail falls back to actual loss");
    shield.original=-11;
    rows.receive(shield,&reader,9,1);
    Verify(rows.windows.at(23).shield.loss==9,"Mix legacy negative loss is not a shield label");
    rows.notice(nullptr,9);
    add();type=82;
    Verify(!draw(22) && rows.windows.empty(),"X113 converted before draw");
    add();m.data.marker.flags|=YR_B_MARKER_OBSERVER;
    Verify(!draw(23) && rows.windows.empty(),"X113 observer rejected");
    m.data.marker.flags=YR_B_MARKER_OWN;
    add();YR_LocalNoticeV1 n{sizeof(n),YR_NOTICE_OBJECT,YR_NOTICE_OWNER_CHANGED,0,9};
    n.subject=hit.target;rows.notice(&n,9);
    Verify(!draw(21),"X113 captured and returned");
    add();n.channel=YR_NOTICE_SESSION;n.event=YR_NOTICE_RESTORED;rows.notice(&n,9);
    Verify(rows.windows.empty(),"M003 no prior text on restore");
    add();rows.notice(nullptr,9);
    Verify(rows.windows.empty(),"M003 invalidation on missing notice");
}
void ReceiptLabels() {
    PhobosDisplay::Digits label;
    Verify(label.money(INT64_MIN) && !strcmp(label.text,"-$9223372036854775808") && label.length==21,
        "U019 negative extrema never wrap");
    Verify(!label.money(0) && label.money(100) && !strcmp(label.text,"+$100"),"U019 signed display");
    PhobosIncome::Receipts receipts;
    receipts.watching=true;
    static int delay,tiles,left,top,ownerId,slot;
    static bool controlled,green,red;
    delay=15;tiles=0;ownerId=7;slot=3;controlled=true;
    YR_SidebarConfigV2 cfg{};
    cfg.read=[](void*,uint32_t layer,const char* section,const char* key,char* dest,uint32_t cap)->int32_t {
        if (layer!=YR_INI_RULES) return 0;
        if (!strcmp(section,"AudioVisual") && !strcmp(key,"DisplayIncome.AllowAI")) return std::snprintf(dest,cap,"no");
        if (strcmp(section,"ORE")) return 0;
        if (!strcmp(key,"DisplayIncome")) return std::snprintf(dest,cap,"yes");
        if (!strcmp(key,"DisplayIncome.Houses")) return std::snprintf(dest,cap,"owner");
        if (!strcmp(key,"DisplayIncome.Delay")) return std::snprintf(dest,cap,"%d",delay);
        if (!strcmp(key,"DisplayIncome.Offset")) return std::snprintf(dest,cap,"8,-9");
        return 0;
    };
    auto bind=[&]{receipts.bind({cfg,"ORE"},91,[](auto){return 1;});};
    bind();
    YR_TechnoReaderV1 reader{sizeof(reader)};
    reader.read=[](const YR_TechnoRefV1* f,int type,YR_TechnoSnapshotV1* o)->int32_t {
        if (f->registration!=24 || (type!=-1 && type!=91)) return YR_TECHNO_EXPIRED;
        *o={91,ownerId,99,0};return YR_TECHNO_OK;
    };
    reader.read_session=[](YR_SessionInfoV1* s)->int32_t {
        s->generation=11;s->local_id=7;s->local_slot=slot;return YR_TECHNO_OK;
    };
    reader.read_owner=[](const YR_TechnoRefV1*,YR_OwnerInfoV1* out)->int32_t {
        out->id=ownerId;out->slot=3;out->flags=controlled?YR_OWNER_HUMAN_CONTROL:0;return YR_TECHNO_OK;
    };
    YR_BEventV1 paid{sizeof(paid),YR_B_SETTLED};
    paid.actor={11,24,91,YR_TECHNO_BUILDING};paid.owner={3,7,11};paid.kind=YR_B_SETTLED_ORE;
    auto add=[&](int tick,int amount) {paid.tick=tick;paid.original=amount;receipts.settled(paid,&reader);};
    YR_LocalNoticeV1 life{sizeof(life),YR_NOTICE_SESSION,YR_NOTICE_READY,0,11};
    add(10,100);Verify(receipts.windows.empty(),"U019 no offline session, no notification");
    receipts.notice(&life);
    controlled=false;add(10,100);controlled=true;
    Verify(receipts.windows.empty(),"U019 AI veto");
    slot=-1;add(10,100);slot=3;
    Verify(receipts.windows.empty(),"U019 missing local player veto");
    reader.struct_size=offsetof(YR_TechnoReaderV1,read_session);add(10,100);reader.struct_size=sizeof(reader);
    Verify(receipts.windows.empty(),"U019 missing live local owner prefix");
    YR_BRenderV1 canvas{640,480};
    canvas.blend=[](const YR_BRasterV1* r)->int32_t {
        ++tiles;left=r->x;top=r->y;green=red=false;
        for (unsigned i=0;i<r->count;++i) {
            green|=r->pixels[i]==0xff00ff00u;
            red|=r->pixels[i]==0xffff0000u;
        }
        return 1;
    };
    YR_BEventV1 marker{sizeof(marker),YR_B_MARKER};marker.kind=YR_B_MARKER_AFTER;
    marker.actor=paid.actor;marker.owner=paid.owner;marker.position={100,251,0};
    marker.data.marker.flags=YR_B_MARKER_OWN;marker.data.marker.render=&canvas;marker.data.marker.strength=99;
    auto show=[&](int tick){marker.tick=tick;tiles=0;receipts.draw(marker,&reader);return tiles;};
    add(11,40);paid.kind=YR_B_SETTLED_GRIND;add(13,60);
    Verify(!show(14) && show(15)==1 && green && !red && left==93 && top==242,"U019 coalesced centered +$100 on interval");
    Verify(show(21)==1 && top==236 && show(90)==1 && !show(91) && receipts.windows.empty(),"U019 movement and expiry");
    add(92,20);add(93,-20);Verify(!show(105),"U019 net zero");
    add(106,-25);Verify(show(120)==1 && !green && red,"U019 negative delta");
    life.channel=YR_NOTICE_OBJECT;life.event=YR_NOTICE_OWNER_CHANGED;life.subject=paid.actor;receipts.notice(&life);
    Verify(!show(121) && receipts.windows.empty(),"U019 captured and recaptured between draws");
    add(123,1);life.event=YR_NOTICE_LEFT;receipts.notice(&life);
    Verify(!show(135),"U019 temporary removal");
    add(136,2);ownerId=8;Verify(!show(150) && receipts.windows.empty(),"U019 changed owner before draw");ownerId=7;
    slot=2;add(151,3);marker.data.marker.flags=0;
    Verify(!show(165) && receipts.windows.size()==1,"U019 owner-only income hidden from enemies on paint");
    marker.data.marker.flags=YR_B_MARKER_ALLY;
    Verify(!show(165),"U019 owner-only income hidden from allies");
    marker.data.marker.flags=YR_B_MARKER_OBSERVER;
    Verify(show(165)==1,"U019 visible observer receives the same authorized marker");
    slot=3;marker.data.marker.flags=YR_B_MARKER_OWN;
    delay=1;bind();
    for (int i=200;i<400;++i) add(i,i);
    Verify(receipts.windows.at(24).slots.size()==77 && show(399)==76,"U019 bounded live windows");
    life.channel=YR_NOTICE_SESSION;life.event=YR_NOTICE_RESTORED;receipts.notice(&life);
    Verify(!show(400),"U019 restore never replays stale amounts");
    add(401,5);life.event=YR_NOTICE_UNAVAILABLE;receipts.notice(&life);add(402,6);
    Verify(!show(402) && receipts.windows.empty(),"U019 missing object invalidations disable overlay");
    life.event=YR_NOTICE_READY;receipts.notice(&life);
    delay=INT_MAX;bind();add(INT_MAX-1,INT_MAX);
    Verify(show(INT_MAX)==1,"U019 interval arithmetic at frame limit");
}
void Cards() {
    struct Data {const char* file;const char* frames;const char* palette;} data{"bad/over.pcx","2,3,x,8",""};
    YR_SidebarConfigV2 cfg{nullptr,&data};
    cfg.read=[](void* context,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        const auto& d=*static_cast<Data*>(context);
        const bool map=layer==YR_INI_MAP;
        const char* v=!strcmp(key,"MissingCameo") ? (map ? d.file : "base.pcx") :
            !strcmp(key,"Cameo.OverlayShapes") ? "cover.shp" :
            !strcmp(key,"Cameo.OverlayFrames") ? (map ? d.frames : "-1,-1,5,6") :
            !strcmp(key,"Cameo.OverlayPalette") ? d.palette : "";
        return std::snprintf(out,n,"%s",v);
    };
    PhobosDisplay::Art art;
    art.bind(cfg);
    YR_BEventV1 e{sizeof(e),YR_B_CAMEO};
    YR_BReplyV1 r{sizeof(r)};
    auto ask=[&](int kind){e.kind=kind;r={sizeof(r)};return art.answer(&e,&r);};
    Verify(ask(0)==YR_B_SET && !strcmp(r.shape_file,"base.pcx") && !r.count,"U047 invalid map keeps base");
    e.position={1,1,0};
    Verify(ask(2)==YR_B_SET && r.count==6,"X105 four frames atomic");
    e.position.y=0;
    Verify(ask(2)==YR_B_SET && r.count==5,"X105 grey has prerequisites");
    Verify(ask(1)==YR_B_PASS && ask(3)==YR_B_PASS && ask(4)==YR_B_PASS,"X105 no synthetic facts");
    data={"override.SHP","1,2,-1,0",""};art.bind(cfg);
    Verify(ask(0)==YR_B_SET && !strcmp(r.shape_file,"override.SHP") && ask(2)==YR_B_PASS,"U047 SHP and X105 negative");
    e.position.y=1;
    Verify(ask(2)==YR_B_SET && !r.count,"X105 zero is a valid frame");
    data={"XXICON.SHP","1,2,3,4","foreign.pal"};art.bind(cfg);
    Verify(!ask(0) && !ask(2),"U047 native and X105 unavailable palette");
    e.position.z=1;
    Verify(ask(2)==YR_B_SET && r.dx==1 && r.count==4 && !strcmp(r.shape_file,"cover.shp"),"X105 retain overlay file");
    Verify(ask(6)==YR_B_PASS,"X105 no palette for a PCX layer");
    e.position.z=2;
    Verify(ask(6)==YR_B_SET && !r.count && !strcmp(r.palette_file,"foreign.pal"),"X105 palette reply");
    e.position.z=0;
    e.struct_size--;
    Verify(!ask(0) && !art.answer(nullptr,nullptr),"U047 short event");
    e.struct_size++;
    data={"","2,0,8",""};art.bind(cfg);
    e.position={1,1,0};
    Verify(ask(2)==YR_B_SET && r.count==8,"U048 locked three entries keep grey fallback");
    data.frames="2,0,8,-1";art.bind(cfg);
    Verify(ask(2)==YR_B_PASS,"U048 explicit negative suppresses locked fallback");
    static int queries=0,active=0,req=0,virt=0,status=1;
    queries=active=req=virt=0;status=1;
    YR_BOperationsV1 ops{sizeof(ops)};
    ops.prerequisite=[](YR_BHouseV1 h,int kind,int id,YR_BPrerequisiteV1* out)->int32_t {
        ++queries;
        if (kind!=YR_TECHNO_BUILDING || id!=12 || h.generation!=9 || h.slot!=3 || h.id!=31) return -1;
        *out={sizeof(*out),10,7,active,virt,req};
        return status;
    };
    const auto layer=[&](int k){
        e.kind=k;r={sizeof(r)};
        return art.answer(&e,&r,[](int layer,int id) noexcept {return id==12 && (layer==3 || layer==4);},
                          PhobosDisplay::CountCallback(&ops));
    };
    e.type_index=12;e.instance=7;e.owner={3,31,9};e.position={};
    Verify(layer(3)==YR_B_SET && !r.count && !queries,"X105 auto frame zero without counts");
    e.position={1,0,0};
    Verify(layer(3)==YR_B_PASS && !queries,"X105 grey excludes auto");
    Verify(layer(4)==YR_B_PASS && queries==1,"X105 limbo owned only suppressed");
    active=3;req=1;
    Verify(layer(4)==YR_B_SET && r.count==2 && queries==2,"X105 active on grey uses frame not quantity");
    active=0;
    Verify(layer(4)==YR_B_SET && r.count==2,"X105 native upgrade requirement");
    virt=1;
    Verify(layer(4)==YR_B_PASS,"X105 virtual-only requirement cannot qualify");
    virt=0;active=1;status=-1;
    Verify(layer(4)==YR_B_PASS,"X105 expired owner no cached result");
    status=1;
    const int before=queries;
    e.instance=40;
    Verify(layer(4)==YR_B_PASS && queries==before,"X105 equal unit and building id stay separate");
    e.instance=7;
    ops.struct_size=uint32_t(offsetof(YR_BOperationsV1,prerequisite)+sizeof(ops.prerequisite)-1);
    Verify(layer(4)==YR_B_PASS && queries==before,"X105 short operations prefix");
    ops.struct_size++;ops.prerequisite=nullptr;
    Verify(layer(4)==YR_B_PASS && queries==before,"X105 absent optional callback");
    static const char* greyFile="lock.PCX";
    static int greyReads=0;
    greyFile="lock.PCX";greyReads=0;
    YR_SidebarConfigV2 artCfg{};
    artCfg.read=[](void*,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        if (layer!=YR_INI_ART || strcmp(section,"ALT") || strcmp(key,"GreyCameoPCX")) return 0;
        ++greyReads;
        return std::snprintf(out,n,"%s",greyFile);
    };
    const auto bindGrey=[&]{art.bindGrey({artCfg,"ALT"},12*4+YR_TECHNO_BUILDING);};
    bindGrey();e.position={1,1,0};
    Verify(ask(1)==YR_B_SET && !strcmp(r.shape_file,"lock.PCX") && !r.count && greyReads==1,
        "U048 X105 locked PCX independent of disabled fourth SHP");
    e.instance=16;
    Verify(ask(1)==YR_B_PASS,"U048 same-index infantry cannot borrow building PCX");
    e.instance=7;e.position.y=0;
    Verify(ask(1)==YR_B_PASS && greyReads==1,"U048 ordinary grey no locked PCX or draw-time read");
    e.position.y=1;greyFile="../bad.pcx";bindGrey();
    Verify(ask(1)==YR_B_PASS && greyReads==2,"U048 invalid replacement removes old PCX");
    greyFile="abc.pcx";bindGrey();
    data.frames="2,0,8";art.bind(cfg);bindGrey();
    Verify(ask(1)==YR_B_PASS && greyReads==3,"U048 no fourth slot clears PCX and skips ART read");
    art.bind({});
    Verify(!ask(0) && !ask(2),"U047 X105 clean rebind");
}
char note[32]{};
int staged,width,lines;
void Notes() {
    struct Data {const char* map;const char* global;const char* country;int only;int reads;} d{"","", "Nation",0,0};
    YR_SidebarConfigV2 cfg{nullptr,&d};
    cfg.read=[](void* context,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        auto& src=*static_cast<Data*>(context);
        ++src.reads;
        const bool map=layer==YR_INI_MAP;
        const char* v="";
        if (map && !strcmp(key,"UseMapTipsOnly")) v=src.only ? "yes":"no";
        if (!map && !strcmp(key,"TipBarTwoLines")) v="true";
        if (!map && !strcmp(key,"TipBarWidth")) v="512";
        if (!strcmp(key,"Tip0")) v=map ? src.map : !strcmp(section,"General") ? src.global:src.country;
        if (map && !strcmp(key,"Tip2")) v="after_gap";
        return std::snprintf(out,n,"%s",v);
    };
    YR_BEventV1 e{sizeof(e),YR_B_UI_OPTION};e.kind=YR_B_UI_LOADING_NOTE;e.position={800,480,0};
    e.data.page={&cfg,"Nation",0,0,[](const char* key,int w,int h)->int32_t {
        ++staged;strcpy_s(note,key);width=w;lines=h;return 1;
    }};
    const auto run=[&]{staged=0;d.reads=0;PhobosDisplay::LoadingNote(e,234);return staged;};
    Verify(run()==1 && !strcmp(note,"Nation") && width==512 && lines==2,"X111 country and double line");
    e.data.page.campaign=1;
    Verify(!run(),"X111 campaign excludes country, contiguous only");
    e.data.page.campaign=0;e.data.page.observer=1;
    Verify(!run(),"X111 observer excludes country");
    d.global="Global";
    Verify(run()==1 && !strcmp(note,"Global"),"X111 observer reads global");
    d.only=1;
    Verify(!run() && d.reads==2,"X111 map-only no fallback");
    d.map="Map";e.position={100,48,0};
    Verify(run()==1 && width==100 && lines==1 && !strcmp(note,"Map"),"X111 clipped panel");
    d.map="NOSTR:x";Verify(!run(),"X111 reject literals");
    d.map="12345678901234567890123456789012";Verify(!run(),"X111 reject long key");
    d.map="Map";e.data.page.stage=nullptr;
    Verify(!run() && !d.reads,"X111 absent stage");
}
void Boundaries() {
    const auto* tips=PhobosTooltipAPI();
    PhobosTipOptions opt{};
    tips->configure(nullptr,&opt);
    Verify(!opt.enabled && opt.opacity==100 && !tips->blur_size(nullptr),"U057 missing settings");
    YR_SidebarConfigV2 cfg{"Side",nullptr};
    cfg.read=[](void*,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        if (!strcmp(key,"UIDescription")) {
            if (layer==YR_INI_RULES) return std::snprintf(out,n,"TXT_OK");
            return std::snprintf(out,n,"%0130d",1);
        }
        if (!strcmp(key,"UIDescription.Unbuildable")) {
            if (layer==YR_INI_RULES) return std::snprintf(out,n,"TXT_LOCK");
            std::snprintf(out,n,"<none>");return -1;
        }
        if (!strcmp(key,"ToolTip.Background.Opacity"))
            return std::snprintf(out,n,"%s",!strcmp(section,"Side") ? "999999999999999" : "61");
        if (!strcmp(key,"SelectedDisplay.MaxCameo")) return std::snprintf(out,n,"99999999999999");
        return 0;
    };
    tips->configure(&cfg,&opt);
    Verify(opt.opacity==61,"U057 overflowing side opacity inherits global");
    PhobosTipKeys keys{};
    tips->keys(&cfg,YR_INI_RULES,"Type",&keys);
    tips->keys(&cfg,YR_INI_MAP,"Type",&keys);
    Verify(!strcmp(keys.normal,"TXT_OK") && !strcmp(keys.unbuildable,"TXT_LOCK"),
        "U048 overlong and failed map descriptions retain both labels");
    wchar_t text[5]{L'?',0,0,0,L'!'};
    PhobosTipValues values{L"ab\U0001f642"};
    tips->format(&opt,&values,text,4);
    Verify(!wcscmp(text,L"ab") && text[4]==L'!',"U057 truncation never splits a surrogate");
    tips->format(&opt,nullptr,text,4);
    Verify(!text[0],"U057 missing values clear stale text");
    const auto* selected=static_cast<const PhobosSelectedV1*>(PhobosSelectedAPI());
    PhobosSelectedOptions choice{};
    selected->configure(&cfg,&choice);
    Verify(choice.maxCameos==10,"X103 bad count keeps default");
    choice.enabled=1;
    PhobosSelectedView v{800,600,1,1,0,0,253,1,1,1,60,18};
    PhobosSelectedLayout pos{};
    selected->layout(&choice,&v,&pos);
    const auto hit=[&]{return selected->hit(&v,&pos,pos.protocolX,pos.protocolY);};
    Verify(hit()==PH_PROTOCOL,"X130 live entry");
    v.observer=1;
    Verify(hit()!=PH_PROTOCOL,"X130 observer transition between layout and input");
    v.observer=0;v.protocolWidth=INT_MAX;
    Verify(hit()!=PH_PROTOCOL,"X130 invalid button cannot retain input");
    v.width=INT_MIN;
    selected->layout(&choice,&v,&pos);
    Verify(!pos.width && pos.protocolX<0,"X103 invalid geometry resets old panel");
    PH_EntryStyleV1 entry{};
    cfg.read=[](void*,uint32_t layer,const char*,const char* key,char* out,uint32_t n)->int32_t {
        return !strcmp(key,"UniqueTechno") ? std::snprintf(out,n,layer==YR_INI_MAP ? "no":"yes") : 0;
    };
    Verify(PhobosRules::entry_style(&cfg,"T",&entry,sizeof(entry))==1 &&
        (entry.present&1) && !entry.unique_techno,"X104 per-type override, no implied icon creation");
}
void SelectionBoxes() {
    PhobosDisplay::SelectBoxes boxes;
    struct Options {int hide=0;bool singular=false;} options;
    YR_SidebarConfigV2 cfg{"",&options};
    cfg.read=[](void* user,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        if (layer==YR_INI_MAP) return 0;
        const char* v="";
        if (!strcmp(section,"AudioVisual") && !strcmp(key,"DefaultUnitSelectBox")) v="Pick";
        if (!strcmp(section,"Pick")) {
            if (!strcmp(key,"Shape")) v="pick.shp";
            if (!strcmp(key,static_cast<Options*>(user)->singular ? "Frame" : "Frames")) v="2,5,9";
            if (!strcmp(key,"DrawAboveTechno")) v="false";
            if (!strcmp(key,"Offset")) v="4,-6";
            if (!strcmp(key,"VisibleToHouses")) v="team";
            if (!strcmp(key,"VisibleToHouses.Observer")) v="no";
        }
        if (!strcmp(section,"Actor")) {
            if (!strcmp(key,"Strength")) v="4";
            if (!strcmp(key,"PixelSelectionBracketDelta")) v="3";
            if (!strcmp(key,"HideSelectBox") && static_cast<Options*>(user)->hide) v="yes";
        }
        return std::snprintf(out,n,"%s",v);
    };
    auto bind=[&]{boxes.bind({cfg,"Actor"},YR_TECHNO_UNIT,91,[](auto v){return v=="team"?3:0;});};
    bind();
    YR_TechnoReaderV1 reader{sizeof(reader),Snapshot};
    YR_BVisibleArtV1 art{sizeof(art)};
    static int count;
    static YR_BLocalShapeV1 shot;
    count=0;
    art.stamp=[](const YR_BLocalShapeV1* v)->int32_t {shot=*v;++count;return 1;};
    YR_BEventV1 e{sizeof(e),YR_B_VISIBLE_ART};
    e.actor={1,24,11,YR_TECHNO_UNIT};e.position={10,40,0};e.data.visible_art=&art;
    reads=0;
    auto show=[&](int flags){e.kind=flags;boxes.draw(e,&reader,.5,.25);};
    show(YR_B_MARKER_HOVER);
    Verify(!reads && !count,"U012 skip before snapshot");
    show(YR_B_MARKER_SELECTED|YR_B_MARKER_OWN);
    Verify(reads==1 && count==1 && shot.frame==9 && shot.x==15 && shot.y==33 &&
        !strcmp(shot.image,"pick.shp") && !strcmp(shot.palette,"palette.pal"),"U012 owner red frame and displacement");
    show(YR_B_MARKER_SELECTED|YR_B_MARKER_ALLY);
    show(YR_B_MARKER_SELECTED);
    show(YR_B_MARKER_SELECTED|YR_B_MARKER_OBSERVER|YR_B_MARKER_OWN);
    Verify(count==2,"U012 team only, observer veto");
    e.position.x=INT_MAX;show(YR_B_MARKER_SELECTED|YR_B_MARKER_OWN);
    e.position.x=10;--art.struct_size;show(YR_B_MARKER_SELECTED|YR_B_MARKER_OWN);
    Verify(count==2,"U012 coordinate overflow and short art table");
    ++art.struct_size;
    e.kind=YR_B_MARKER_SELECTED|YR_B_MARKER_OWN|YR_B_SELECTION_BEFORE;
    boxes.draw(e,&reader,.5,.25,true);
    Verify(count==3 && shot.frame==9,"U012 below-body shape drawn before selected unit");
    e.kind=YR_B_MARKER_SELECTED|YR_B_MARKER_OWN;
    boxes.draw(e,&reader,.5,.25,true);
    Verify(count==3,"U012 below-body shape omitted from second pass");
    options.hide=1;bind();show(YR_B_MARKER_SELECTED|YR_B_MARKER_OWN);
    Verify(count==3 && boxes.rows.empty(),"U012 rebind suppresses old shape");
    options={0,true};bind();
    e.kind=YR_B_MARKER_SELECTED|YR_B_MARKER_OWN|YR_B_SELECTION_BEFORE;
    boxes.draw(e,&reader,.5,.25,true);
    Verify(count==4 && shot.frame==9,"U012 singular Frame selects the same below-body frame");
}
void DigitalMarkers() {
    PhobosDisplay::Digits t;
    Verify(t.format(0,150,15,true,false,false) && !strcmp(t.text,"0:00"),"U005 zero timer");
    Verify(t.format(1,150,15,true,false,false) && !strcmp(t.text,"0:01"),"U005 timer minimum");
    Verify(t.format(54930,60000,15,true,true,false) && !strcmp(t.text,"1:01:02"),"U005 hour format");
    Verify(t.format(INT_MAX,1,1,false,true,false) && !strcmp(t.text,"214748364700%"),"U005 percent uses wide product");
    Verify(t.format(INT_MAX,INT_MAX,1,false,false,false) && t.length==21 &&
        !strcmp(t.text,"2147483647/2147483647"),"U005 bounded full width");
    Verify(!t.format(-1,10,1,false,false,false) && !t.format(10,0,1,false,false,false) &&
        !t.format(10,20,0,false,false,false),"U005 invalid source");
    PhobosDisplay::Digital digits;
    int mode=0;
    YR_SidebarConfigV2 cfg{"",&mode};
    cfg.read=[](void* ctx,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        const auto mode=*static_cast<int*>(ctx);
        const char* v="";
        if (layer==YR_INI_MAP) {
            if (!strcmp(key,"Offset")) v="2,3,broken";
        } else if (!strcmp(section,"AudioVisual") && !strcmp(key,"Vehicles.DefaultDigitalDisplayTypes")) v="Stock";
        else if (!strcmp(section,"Actor")) {
            if (mode==1 && !strcmp(key,"DigitalDisplay.Disable")) v="yes";
            if (mode>=2 && !strcmp(key,"DigitalDisplayTypes")) v=mode==2?"Spec":mode==4?"Spec,Spec":"Stock,Spec";
        } else if (!strcmp(section,"Stock")) {
            if (!strcmp(key,"VisibleToHouses.Observer")) v="no";
            if (!strcmp(key,"VisibleToHouses")) v="team";
            if (!strcmp(key,"ShowType")) v="cursorhover";
            if (!strcmp(key,"Offset")) v="3,-4";
            if (!strcmp(key,"Text.Color.ConditionYellow")) v="33,66,99";
            if (!strcmp(key,"Text.Background")) v="yes";
            if (!strcmp(key,"InfoType")) v="Spawns";
            if (!strcmp(key,"InfoIndex")) v="2";
        } else if (!strcmp(section,"Spec")) {
            if (!strcmp(key,"InfoType")) v="Shield";
            if (!strcmp(key,"Percentage")) v="yes";
            if (!strcmp(key,"Align")) v="left";
        }
        return std::snprintf(out,n,"%s",v);
    };
    const auto bind=[&]{digits.bind({cfg,"Actor"},YR_TECHNO_UNIT,91,[](auto v){return v=="team"?3:0;});};
    bind();
    YR_TechnoReaderV1 reader{sizeof(reader),Snapshot};
    YR_BRenderV1 canvas{640,480};
    static int calls,tiles,x,y,width,metric,index;
    static bool fail,yellow,background,shield;
    static int shieldReads,deltaReads,delta;
    static bool hasDelta;
    canvas.blend=[](const YR_BRasterV1* row)->int32_t {
        ++tiles;x=row->x;y=row->y;width=row->width;
        background=row->pixels[0]==0xff000000u;
        yellow=false;
        for (unsigned i=0;i<row->count;++i) if (row->pixels[i]==0xff214263u) yellow=true;
        return 1;
    };
    YR_BEventV1 e{sizeof(e),YR_B_MARKER};
    e.actor={1,24,11,YR_TECHNO_UNIT};e.kind=YR_B_MARKER_AFTER;e.position={100,100,0};
    auto& m=e.data.marker;
    m.strength=20;m.maximum=30;m.offset=4;m.render=&canvas;
    m.measure=[](int k,int i,int* n,int* max)->int32_t {
        if (k==YR_B_MARKER_SHIELD) {
            if (i==1) {
                ++deltaReads;
                *n=delta;
                *max=1;
                return hasDelta?1:0;
            }
            ++shieldReads;
            if (!shield) return 0;
        }
        ++calls;metric=k;index=i;*n=4;*max=10;return fail?0:1;
    };
    calls=tiles=reads=shieldReads=0;
    deltaReads=0; delta=8; hasDelta=false;
    fail=shield=false;
    auto show=[&](int flags){m.flags=flags;digits.draw(e,&reader,.5,.25);};
    constexpr int mine=YR_B_MARKER_NATIVE|YR_B_MARKER_DETAILS|YR_B_MARKER_OWN;
    show(mine&~YR_B_MARKER_DETAILS);show(mine&~YR_B_MARKER_NATIVE);
    Verify(!reads && !tiles && !calls && !shieldReads,"U005 unsupported view does not read");
    show(YR_B_MARKER_DETAILS|YR_B_MARKER_NATIVE|YR_B_MARKER_HOVER);
    Verify(reads==1 && !tiles && !calls && !shieldReads,"U005 enemy type lookup without unauthorized measurements");
    show(mine|YR_B_MARKER_SELECTED);show(mine|YR_B_MARKER_OBSERVER|YR_B_MARKER_HOVER);
    Verify(!calls && !tiles && !shieldReads,"U005 observer veto and hover only");
    show(mine|YR_B_MARKER_HOVER);
    Verify(tiles==1 && calls==1 && metric==PH_VALUE_SPAWNS && index==2 && x==96 && y==60 &&
        yellow && background && width==25,"U005 actual default label, anchor, override and color");
    fail=true;show(mine|YR_B_MARKER_HOVER);fail=false;
    e.actor.registration=25;show(mine|YR_B_MARKER_HOVER);e.actor.registration=24;
    Verify(calls==2 && shieldReads==2 && tiles==1,"U005 no reuse on measure failure or expiry");
    shield=true;mode=2;bind();
    show(mine|YR_B_MARKER_SELECTED);
    Verify(tiles==2 && metric==YR_B_MARKER_SHIELD && x==118 && y==50 && width==19 && !background,
        "U005 shield replacement and percent");
    mode=3;bind();show(mine|YR_B_MARKER_HOVER);
    Verify(tiles==4 && shieldReads==4,"U005 explicit list shares one shield measurement");
    e.position.x=INT_MAX;show(mine|YR_B_MARKER_HOVER);
    e.position.x=100;e.position.y=0;show(mine|YR_B_MARKER_HOVER);
    Verify(tiles==4,"U005 no partial or overflow raster");
    mode=1;bind();e.position.y=100;
    reads=0;show(mine|YR_B_MARKER_HOVER);
    Verify(!reads && tiles==4,"U005 disabled rebind clears type");
    const int previous=deltaReads;
    mode=4;bind();hasDelta=true;delta=-7;
    show(mine|YR_B_MARKER_SELECTED);
    Verify(tiles==6 && deltaReads==previous+1 && y==43,
        "Mix shield labels use the signed current shield bracket once per display");
    hasDelta=false;show(mine|YR_B_MARKER_SELECTED);
    Verify(tiles==8 && deltaReads==previous+2 && y==50,"older marker host ignores unconfirmed bracket");
    hasDelta=true;delta=INT32_MAX;show(mine|YR_B_MARKER_SELECTED);
    Verify(tiles==8 && deltaReads==previous+3,"shield offset cannot wrap marker coordinates");
    shield=false;show(mine|YR_B_MARKER_SELECTED);
    Verify(tiles==8 && deltaReads==previous+3,"no bracket read for inactive shield");
    digits={};
    Verify(digits.defaults[YR_TECHNO_UNIT].empty() && !digits.ready[YR_TECHNO_UNIT],"U005 scenario clear");
}
void LocalVisibility() {
    PhobosDisplay::Radial rings;
    PhobosDisplay::Effects hide;
    int mode=0;
    YR_SidebarConfigV2 cfg{"",&mode};
    cfg.read=[](void* p,uint32_t layer,const char* sect,const char* key,char* dst,uint32_t n)->int32_t {
        int mode=*static_cast<int*>(p);
        const char* v="";
        if (layer==YR_INI_PLAYER && !strcmp(sect,"Phobos")) {
            if (!strcmp(key,"HideLightFlashEffects")) v=mode==1?"true":"malformed";
            if (!strcmp(key,"HideShakeEffects")) v=mode==2?"on":"0";
        }
        if (!strcmp(sect,"AudioVisual") && !strcmp(key,"RadialIndicatorVisibility")) {
            if (layer==YR_INI_RULES && mode==1) v="enemy";
            if (layer==YR_INI_MAP && mode) v=mode==2?"neutral":"bad";
        }
        return std::snprintf(dst,n,"%s",v);
    };
    auto bind=[&]{
        rings.bind(cfg,[](auto v){return v=="enemy"?4:v=="neutral"?8:-1;});
        hide.bind(cfg);
    };
    YR_BEventV1 e{sizeof(e),YR_B_RING};
    YR_BReplyV1 out{sizeof(out)};
    auto allow=[&](int kind) {e.kind=kind;out.value=17;return rings.answer(&e,&out)==YR_B_SET && out.value==1;};
    Verify(!allow(1) && out.value==17,"F019 unconfigured pass");
    bind();
    Verify(allow(1) && !allow(2) && !allow(3),"F019 default ally mask");
    mode=1;bind();
    Verify(!allow(1) && allow(2) && !allow(3),"F019 bad map preserves rule");
    e.original=1;
    Verify(!allow(2) && out.value==17,"F019 preserve native control");
    e.original=0;e.data.scene.observer=1;
    Verify(allow(3) && !allow(4) && !allow(-1),"F019 observer only for valid relations");
    e.data.scene.observer=0;
    e.stage=YR_B_FLASH;e.kind=YR_B_SHAKE;
    Verify(!hide.suppress(&e,&out),"U018 not coupled to light");
    e.kind=YR_B_COMBAT_LIGHT;
    Verify(hide.suppress(&e,&out) && !out.value,"U018 hide light");
    mode=2;bind();
    Verify(!hide.suppress(&e,&out),"U018 invalid replacement clears prior light");
    e.kind=YR_B_SHAKE;
    Verify(hide.suppress(&e,&out) && !out.value,"U018 shake only");
    --out.struct_size;
    Verify(!hide.suppress(&e,&out),"U018 short reply");
    ++out.struct_size;e.stage=YR_B_RING;
    Verify(!hide.suppress(&e,&out) && allow(3) && !allow(2),"F019 map neutral only");
    --e.struct_size;
    Verify(!allow(3),"F019 short event");
    ++e.struct_size;mode=3;bind();
    Verify(!allow(1) && !allow(3) && rings.mask==-1,"F019 invalid only preserves native");
}
void RadarHistory() {
    PhobosDisplay::RadarRecall rules;
    int mode=0;
    YR_SidebarConfigV2 cfg{"",&mode};
    cfg.read=[](void* p,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        if (strcmp(section,"General") || strcmp(key,"IgnoreCenterMinorRadarEvent")) return 0;
        const int k=*static_cast<int*>(p);
        if (layer==YR_INI_RULES && k) return std::snprintf(out,n,"true");
        if (layer==YR_INI_MAP && k>1) return std::snprintf(out,n,"%s",k==2?"no":"bad");
        return 0;
    };
    YR_BEventV1 e{sizeof(e),YR_B_REMEMBER_RADAR};
    e.position={37,65,0};e.original=1;
    YR_BReplyV1 out{sizeof(out)};
    auto suppress=[&](int type){
        e.type_index=type;out.value=1;
        const int result=rules.answer(&e,&out);
        return result==YR_B_SET && !out.value;
    };
    rules.bind(cfg);Verify(!suppress(6) && out.value==1,"X134 off by default");
    mode=1;rules.bind(cfg);
    constexpr bool hide[]={false,false,false,false,false,false,true,false,true,true,true,false,false,false,true,true,false};
    for (unsigned n=0;n<std::size(hide);++n) {
        Verify(suppress(int(n))==hide[n] && out.value==int(!hide[n]),"X134 six minor events, eleven regular events");
    }
    Verify(!suppress(-1) && !suppress(17) && !suppress(INT_MAX),"X134 unknown kinds pass");
    mode=2;rules.bind(cfg);Verify(!suppress(14),"X134 explicit map opt-out");
    mode=3;rules.bind(cfg);Verify(suppress(15),"X134 broken override retains valid global");
    --out.struct_size;Verify(!suppress(6),"X134 short reply");
    ++out.struct_size;--e.struct_size;Verify(!suppress(10),"X134 short event");
    ++e.struct_size;e.stage=YR_B_RADAR_ORIGIN;
    Verify(!suppress(8) && e.position.x==37 && e.position.y==65,"X134 panel and marker never moved");
    rules.bind({});e.stage=YR_B_REMEMBER_RADAR;
    Verify(!suppress(6),"X134 clear between sessions");
}
void Input() {
    YR_SidebarConfigV2 cfg{};
    cfg.read=[](void*,uint32_t layer,const char* section,const char* key,char* out,uint32_t n)->int32_t {
        if (layer!=YR_INI_PLAYER || strcmp(section,"Phobos")) return 0;
        const char* v=!strcmp(key,"ScrollSidebarStripInTactical") ? "no" :
            !strcmp(key,"ScrollSidebarStripWhenHoldCtrl") ? "true" :
            !strcmp(key,"ScrollSidebarStripWhenHoldAlt") ? "bad" :
            !strcmp(key,"ScrollSidebarStripWhenHoldShift") ? "0" : "";
        return std::snprintf(out,n,"%s",v);
    };
    PH_InputOptionsV1 o{};
    Verify(PhobosRules::input_options(&cfg,"Phobos",&o,sizeof(o)-1)==-1,"U042 short view");
    Verify(PhobosRules::input_options(&cfg,"Phobos",&o,sizeof(o))==1 &&
        o.present==13 && !o.scroll_sidebar_strip_in_tactical && o.hold_ctrl && !o.hold_shift,
        "U042 independent modifiers, malformed Alt keeps default");
}
}
int main(int argc,char** argv) {
    if (argc==2 && !std::strcmp(argv[1],"--cards")) {
        Cards();
        std::printf("P11 cameo: %d checks passed\n",checks);
        return 0;
    }
    CheckIncomeNotice(Verify);
    Income();
    ReceiptLabels();
    DamageLabels();
    SkirmishColors();
    SubtitleLimits();
    Input();
    Cards();
    Notes();
    Boundaries();
    SelectionBoxes();
    DigitalMarkers();
    LocalVisibility();
    RadarHistory();
    const auto* bars=PhobosFactoryBarsAPI();
    Verify(bars && bars->struct_size>=sizeof(YR_ProgressBarsV1),"X128 progress prefix");
    CheckFactoryBars(*bars);
    auto style=reinterpret_cast<const YR_ProgressBarsV1*>(bars)->style;
    Verify(style!=nullptr,"X128 progress tail");
    YR_FactoryStyleV1 item{};
    style(nullptr,YR_PROGRESS_BUILDING_IRON,&item);
    Verify(!item.enabled && item.frame==4 && item.visibility==7,"X128 reset after scenario change");
    CheckTooltips(*PhobosTooltipAPI());
    Verify(PhobosSelectedAPISize()>=sizeof(PhobosSelectedV1),"X103 service prefix");
    CheckSelectedExtra(*static_cast<const PhobosSelectedV1*>(PhobosSelectedAPI()));
    std::printf("P11 isolated UI: %d checks passed\n",checks);
}
