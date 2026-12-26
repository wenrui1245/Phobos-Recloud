// SPDX-License-Identifier: GPL-3.0-or-later
// Standalone checks for the actual retained trail renderer and the animated
// trail's persistent/indexed book. No game objects or extension peers linked.
#include "../src/anim_trail.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
namespace {
unsigned checks{};
void Check(bool ok,const char* why) {++checks;if (!ok) {std::fprintf(stderr,"FAIL ae trails: %s\n",why);std::exit(1);}}
struct Art {
    std::map<std::pair<std::string,std::string>,std::string> fields;
    void set(const char* section,const char* key,const char* value) {fields[{section,key}]=value;}
    static int32_t __cdecl read(void* raw,uint32_t source,const char* section,const char* key,char* out,uint32_t cap) {
        if (source!=YR_INI_ART) {if (out && cap) *out=0;return 0;}
        const auto& fields=static_cast<Art*>(raw)->fields;const auto found=fields.find({section,key});
        return std::snprintf(out,cap,"%s",found==fields.end() ? "" : found->second.c_str());
    }
    YR_SidebarConfigV2 config() {YR_SidebarConfigV2 c{};c.context=this;c.read=read;return c;}
};
YR_BPointV1 point{};int sampled{};bool underground{},sensed=true,colorAvailable=false;
int ownerRgb=0x123456;uint32_t requestedSample{};
int32_t __cdecl sample(YR_BPointV1,uint32_t,YR_BMotionSampleV1* out) {
    ++sampled;requestedSample=out->struct_size;
    *out={sizeof(*out),point,underground,0,0,0,sensed,0,0};
    if (colorAvailable && requestedSample>=sizeof(YR_BMotionColorV1)) {
        auto* color=reinterpret_cast<YR_BMotionColorV1*>(out);color->house_rgb=ownerRgb;out->struct_size=sizeof(*color);
    }
    return 1;
}
void Parse() {
    Art art;auto cfg=art.config();PhobosTrails::Style style;
    Check(PhobosTrails::parse({cfg,"Default"},style,nullptr,true) && style.width==4 && style.length==128 && style.life==64,"registered default laser style");
    art.set("Animated","DrawType","Anim");art.set("Animated","Anim.Start","Start");
    art.set("Animated","Anim.While","a,b,c,d,e,f,g,h");art.set("Animated","Anim.Stop","Stop");
    PhobosTrails::Style anim;
    Check(PhobosTrails::parse({cfg,"Animated"},anim,nullptr,true) && anim.animation && anim.animation->start.size()==1 && anim.animation->step.size()==8 && anim.animation->stop.size()==1,"AE Anim owns complete transition and directional choice lists");
    art.set("Animated","Anim.While","n");
    PhobosTrails::Style single;
    Check(PhobosTrails::parse({cfg,"Animated"},single,nullptr,true) && single.animation->step[0]=="n","none recognition does not consume name prefixes");
    art.set("Unsupported","DrawType","Unknown");PhobosTrails::Style bad;
    Check(!PhobosTrails::parse({cfg,"Unsupported"},bad,nullptr,true),"unknown renderer declines without substitute primitives");
    art.set("House","IsHouseColor","yes");art.set("House","IsIntense","yes");PhobosTrails::Style house;
    Check(PhobosTrails::parse({cfg,"House"},house,nullptr,true) && house.house && house.intense,"AE-only house color and intensity flags read art");
    PhobosTrails::Style legacy;Check(!PhobosTrails::parse({cfg,"House"},legacy),"AE flags do not expand original global trail catalog");
    art.set("Beam","DrawType","RadBeam");PhobosTrails::Style beam;
    Check(PhobosTrails::parse({cfg,"Beam"},beam,nullptr,true) && beam.beam && beam.life==15 && beam.beam_rgb==-1 && beam.amplitude==40.,"AE RadBeam defaults retain native Rules.RadColor fallback");
    art.set("Beam","Beam.Color","12,34,56");art.set("Beam","Beam.Amplitude","5000");art.set("Beam","FadeDuration","0");
    PhobosTrails::Style configured;Check(PhobosTrails::parse({cfg,"Beam"},configured,nullptr,true) && configured.beam_rgb==0x0c2238 && configured.amplitude==4096. && configured.life==1,"beam explicit color amplitude and period bounds");
    art.set("Beam","Beam.Amplitude","nan");PhobosTrails::Style invalid;
    Check(!PhobosTrails::parse({cfg,"Beam"},invalid,nullptr,true),"non-finite beam amplitude rejects style");
}
void Laser() {
    using Runtime=PhobosTrails::Runtime;Runtime r;PhobosTrails::Style style;style.lease=10;
    const YR_TechnoRefV1 ref{1,2,7,YR_TECHNO_UNIT};
    YR_BEventV1 e{};e.struct_size=sizeof(e);e.actor=ref;e.instance=7;e.owner.generation=1;e.owner.id=20;e.tick=1;e.type_index=0;e.data.motion.sample=sample;
    sampled=0;r.observeAttached(e,false);Check(!sampled && r.active.empty(),"unrelated actor performs no sampling or track allocation");
    r.setAttached(ref,{style});point={0,0,0};r.observeAttached(e,false);
    e.tick=2;point={256,0,0};r.observeAttached(e,false);
    Check(r.segments.size()==1 && sampled==2,"AE mount emits through actual retained laser path");
    r.setAttached(ref,{style});Check(r.active.size()==1,"same lease refresh preserves anchor");
    style.lease=11;r.setAttached(ref,{style});Check(!r.active.begin()->second.anchors[0].valid,"new identical-looking lease invalidates old anchor");
    e.tick=3;point={512,0,0};r.observeAttached(e,false);Check(r.segments.size()==1,"replacement rebases before generating another segment");
    const int before=sampled;r.observeAttached(e,false);Check(sampled==before,"paused tick never resamples");
    e.tick=4;e.data.motion.cloaked=1;point={768,0,0};r.observeAttached(e,false);
    e.tick=5;e.data.motion.cloaked=0;point={1024,0,0};r.observeAttached(e,false);
    Check(r.segments.size()==1,"cloak interval does not leave a visible bridge");
    e.tick=6;point={1280,0,0};r.observeAttached(e,false);Check(r.segments.size()==2,"trail resumes after cloak rebase");
    style.lease=0;r.setAttached(ref,{style});e.tick=7;point={1536,0,0};r.observeAttached(e,false);
    r.setAttached(ref,{style});Check(!r.active.begin()->second.anchors[0].valid,"old host without identity conservatively rebases on publication");
    r.setAttached(ref,{});Check(r.attached.empty() && r.active.empty() && r.segments.size()==2,"detachment releases mount while previously drawn segments fade");
    r.setAttached(ref,{style});r.clear();Check(r.attached.empty() && r.active.empty() && r.types.empty() && r.segments.empty(),"restore or unload releases all AE-derived visual state");
}
uint32_t renderedColor{},renderedCount{};bool renderFog{};
int32_t __cdecl project(YR_BPointV1 world,YR_BPointV1* screen) {*screen={world.x,world.y,renderFog ? 0 : 1};return 1;}
int32_t __cdecl draw(const YR_BPrimitiveV1* rows,uint32_t count) {renderedCount+=count;if (count) renderedColor=rows[0].color;return 1;}
struct BeamVisit {size_t count{};YR_RadTrailV1 last{};};
int32_t __cdecl beamSink(void* raw,const YR_RadTrailV1* row) {auto& visit=*static_cast<BeamVisit*>(raw);++visit.count;visit.last=*row;return 1;}
void ColorAndBeam() {
    using Runtime=PhobosTrails::Runtime;Runtime r;const YR_TechnoRefV1 ref{1,2,7,YR_TECHNO_UNIT};
    PhobosTrails::Style style;style.lease=55;style.house=true;style.intense=true;style.width=1;
    style.rgb[0]=70;style.rgb[1]=80;style.rgb[2]=90;r.setAttached(ref,{style});
    YR_BEventV1 e{};e.struct_size=sizeof(e);e.actor=ref;e.owner.generation=1;e.owner.id=20;e.instance=7;e.type_index=0;e.tick=1;e.data.motion.sample=sample;
    colorAvailable=true;point={0,0,0};r.observeAttached(e,false);e.tick=2;point={256,0,0};r.observeAttached(e,false);
    Check(requestedSample==sizeof(YR_BMotionColorV1) && r.segments.back().style.rgb[0]==0x12 && r.segments.back().style.rgb[1]==0x34 && r.segments.back().style.rgb[2]==0x56,"only house AE samples request and copy optional current owner RGB");
    YR_BEventV1 render{};render.struct_size=sizeof(render);render.tick=2;render.data.render.width=4096;render.data.render.height=4096;render.data.render.project=project;render.data.render.draw=draw;
    renderedCount=0;renderFog=false;r.render(render,false);
    Check(renderedCount==1 && renderedColor==((0x24u>>3)<<11 | (0x68u>>2)<<5 | (0xacu>>3)),"IsIntense doubles channels with native saturation before fading");
    renderedCount=0;renderFog=true;r.render(render,false);Check(!renderedCount,"retained intense laser still respects current fog");renderFog=false;
    colorAvailable=false;e.tick=3;point={512,0,0};r.observeAttached(e,false);
    Check(r.segments.back().style.rgb[0]==70 && r.segments.back().style.rgb[1]==80 && r.segments.back().style.rgb[2]==90,"old or colorless host falls back to configured RGB");
    r.types.emplace(1,Runtime::List{style});e.tick=4;point={768,0,0};r.observe(e,1,false);
    Check(requestedSample==sizeof(YR_BMotionSampleV1),"intrinsic trails keep original motion sample prefix request");
    r.clear();style={};style.lease=77;style.beam=true;style.life=3;r.setAttached(ref,{style});
    e.tick=5;point={0,0,0};r.observeAttached(e,false);e.tick=6;point={256,0,0};r.observeAttached(e,false);
    Check(r.beams.size()==1 && r.segments.empty() && r.bolts.empty(),"RadBeam retains a dedicated primitive queue");
    BeamVisit visit;r.visitBeams(6,false,&visit,beamSink);
    Check(visit.count==1 && visit.last.period==3 && visit.last.age==0 && visit.last.rgb==-1 && visit.last.amplitude==40.,"native beam visitor receives lifetime age and default color amplitude");
    visit={};r.visitBeams(6,true,&visit,beamSink);Check(!visit.count,"hidden RadBeam queue does not reach host sink");
    r.expire(9);Check(r.beams.empty(),"beam period expires on logic time");
    style.life=4096;style.lease=78;r.setAttached(ref,{style});
    for (size_t i=0;i<Runtime::beamCapacity+100;++i) {e.tick=int(10+i);point={int(i*256),0,0};r.observeAttached(e,false);}
    Check(r.beams.size()==Runtime::beamCapacity,"beam retention has fixed capacity");
    visit={};r.visitBeams(e.tick,false,&visit,beamSink);Check(visit.count==Runtime::beamDrawBudget,"beam callback work has fixed per-draw budget");
    r.clear();Check(r.beams.empty(),"restore disconnect clear the beam queue");
}
int32_t __cdecl persist(const YR_TechnoRefV1* ref,YR_SavedActorV1* out) {*out={ref->id,ref->kind};return 1;}
int32_t __cdecl rebind(YR_SavedActorV1 saved,YR_TechnoRefV1* out) {*out={8,9,saved.id,saved.kind};return 1;}
void AnimationBook() {
    using Book=PhobosTrails::Animated;Book b;const YR_TechnoRefV1 ref{8,9,7,YR_TECHNO_UNIT};
    Book::Mount native;native.step={1};b.types.emplace(1,Book::List{native}); // native type 0, kind Unit
    Book::Mount extra;extra.step={2,3};extra.lease=100;b.setAttached(ref,0,{extra});
    Check(b.attached.at(7).mounts.size()==2 && b.attached.at(7).mounts[0].lease==0 && b.attached.at(7).mounts[1].lease==100,"AE animation mounts merge with intrinsic mounts in stable order");
    Book::Track t{ref,0,1,2,20};t.anchors={{{10,20,30},true,true},{{40,50,60},true,false}};t.leases={0,100};t.hasAttached=true;
    t.hash=Book::begin(t);for (size_t i=0;i<t.anchors.size();++i) t.hash=Book::add(t.hash,t.anchors[i],t.leases[i]);
    b.digest=t.hash;b.used=2;b.actors.emplace(7,t);
    b.setAttached(ref,0,{extra});Check(b.actors.size()==1,"same animation lease preserves timers and anchors");
    std::vector<uint8_t> data(Book::bytes);YR_ModulesV1 api{};api.persist=persist;
    Check(b.save(data.data(),api) && Book::read(data.data(),true),"animation AE identity and anchors serialize and validate");
    Book restored;Check(Book::read(data.data(),true,&restored,rebind) && restored.digest==b.digest && restored.actors.at(7).leases==t.leases,"animation AE save roundtrip preserves digest and serial identities");
    restored.types=b.types;restored.setAttached(ref,0,{extra});
    Check(restored.actors.size()==1 && restored.attached.size()==1,"committed layer republication rebinds saved AE mounts without resetting anchors");
    restored.setAttached(ref,0,{});Check(restored.attached.empty() && restored.actors.at(7).anchors.size()==1 && !restored.actors.at(7).hasAttached && restored.actors.at(7).anchors[0].valid,"upgrade to no animated AE releases dynamic anchors and preserves intrinsic progress");
    extra.lease=101;b.setAttached(ref,0,{extra});Check(b.actors.at(7).anchors[0].valid && !b.actors.at(7).anchors[1].valid,"replacement animation lease resets only its own anchor");
    auto corrupt=data;uint64_t duplicate=100;
    std::memcpy(corrupt.data()+8+offsetof(Book::Saved,lease),&duplicate,8);
    Check(!Book::read(corrupt.data(),true),"duplicate AE lease identities rejected before restore");
    corrupt=data;corrupt.back()=1;Check(!Book::read(corrupt.data(),true),"hidden data in unused animation rows rejected");
    uint32_t old=1;std::memcpy(data.data(),&old,4);Check(!Book::read(data.data(),true),"old animated-trail save layout rejected");
    b.forget(7);Check(b.attached.empty(),"retirement removes animation mount lookup even before sampling");
}
}
int main() {Parse();Laser();ColorAndBeam();AnimationBook();std::printf("PASS AE trails (%u checks)\n",checks);}
