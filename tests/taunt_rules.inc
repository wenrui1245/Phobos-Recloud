// SPDX-License-Identifier: GPL-3.0-or-later
#include <array>
#include "../src/taunt_runtime.h"
static void CheckTaunts() {
    using namespace PhobosTaunt;
    struct Input {
        std::string text(const char*) const {return "WH";}
        int integer(const char*,int) const {return -3;}
        std::array<std::string,3> list(const char*) const {return {"Tag","tag","Bad"};}
    };
    Rule rule;
    Verify(rule.bind(Input{},[](const char* s){return _stricmp(s,"Bad")!=0;}) &&
        rule.delay==1 && rule.required.size()==1 && rule.matches("TAG") && !rule.matches("Bad"),
        "taunt registered types, case folding and minimum delay");
    struct Window {
        const Rule* rule;
        Progress progress;
        int checked{},reads{},issued{},released{};
        uint32_t n=65,m=130;
        bool active=true;
        uint32_t sources() const {return n;}
        uint32_t layers() const {return m;}
        Source emitter(uint32_t i) {
            ++checked;
            return {i+1,1,active,i==n-1,progress,rule};
        }
        Marker marker(uint32_t i) {
            ++reads;
            return {i==1 ? 1 : 2,i!=3,i==0 ? "Other" : "Tag"};
        }
        void store(uint64_t,Progress p) {progress=p;}
        bool release(uint64_t) {++released;return true;}
        bool consider(uint64_t,int) {++issued;return true;}
    } v{&rule,{}};
    Round round;
    round.update(0,v);
    Verify(v.checked==64 && !v.reads && round.source==64,"source window");
    Runtime before,restored;
    before.round=round;
    YR_ModulesV1 modules{sizeof(modules)};
    modules.persist=[](const YR_TechnoRefV1*,YR_SavedActorV1*)->int32_t {return 0;};
    std::vector<uint8_t> bytes(Runtime::bytes);
    YR_BOrderedLayersV1 ordered{};
    Verify(before.save(bytes.data(),modules) && !Runtime::read(bytes.data(),false) &&
        !Runtime::read(bytes.data(),false,&restored) && restored.round.last==-1,
        "N160 no orphaned taunt cursor before or during restore");
    restored.api=&ordered;
    Verify(Runtime::read(bytes.data(),true,&restored),
        "save empty taunt window with pending source");
    round=restored.round;
    round.update(0,v);
    Verify(v.checked==64 && round.source==64,"reload skips same frame and resumes at source 65");
    bytes[0]=1;
    Verify(!Runtime::read(bytes.data(),true),"reject taunt v1 missing cursor");
    bytes[0]=2;bytes[11]=128;
    Verify(!Runtime::read(bytes.data(),true),"reject out-of-range taunt cursor");
    bytes[11]=0;bytes.back()=1;
    restored.clear();
    Verify(!Runtime::read(bytes.data(),true,&restored) && !restored.round.source && restored.round.last==-1,
        "corrupt tail cannot publish cursor");
    round.update(1,v);round.update(1,v);
    Verify(v.checked==65 && v.reads==128 && v.issued==125 && v.progress.remaining==2,
        "single emitter and single frame, skip self, offline and unrelated");
    const auto saved=v.progress;
    round.reset();
    v.n=1;v.progress=saved;
    round.update(2,v);
    Verify(v.reads==130 && v.progress.ready==3 && !v.progress.remaining,"resume unfinished scan");
    round.update(3,v);
    v.active=false;round.update(4,v);
    Verify(v.released==1 && !v.progress.remaining,"offline releases and cancels unfinished scan");
    v.n=0;round.update(5,v);
    Verify(!round.source,"last source removed");
    v.n=1;v.m=2;v.active=true;rule.delay=30;
    round.update(6,v);round.update(35,v);
    Verify(v.progress.ready==36 && v.reads==260,"completed scans wait exact delay");

    before.clear();restored.clear();
    before.round={1,37};
    before.emitters[70].carrier={9,101,1,YR_TECHNO_UNIT};
    before.emitters[90].carrier={9,102,2,YR_TECHNO_INFANTRY};
    before.store(70,{3,2,43});before.store(90,{7,0,51});
    before.own(70,{9,103,3,YR_TECHNO_UNIT});
    before.own(70,{9,104,4,YR_TECHNO_UNIT});
    before.own(90,{9,105,5,YR_TECHNO_UNIT});
    modules.persist=[](const YR_TechnoRefV1* ref,YR_SavedActorV1* id)->int32_t {
        *id={ref->id,ref->kind};return ref->generation==9;
    };
    const auto rebind=[](YR_SavedActorV1 id,YR_TechnoRefV1* ref)->int32_t {
        *ref={10,uint64_t(id.id+200),id.id,id.kind};return 1;
    };
    Verify(before.save(bytes.data(),modules) && Runtime::read(bytes.data(),true) &&
        Runtime::read(bytes.data(),true,&restored,rebind) && restored.digest==before.digest &&
        restored.round.source==1 && restored.round.last==37 &&
        restored.emitters.at(70).progress.remaining==2 && restored.emitters.at(90).progress.ready==51 &&
        restored.emitters.at(70).targets.back().id==4,"N160 preserve multiple emitters, timer and target order");
    restored.forget({9,103,3,YR_TECHNO_UNIT});
    Verify(restored.digest==before.digest,"X060 old target registration cannot revoke restored order");
    restored.retire(3);restored.retire(3);
    Verify(!restored.controlled.contains(3) && restored.controlled.at(4).at==0 &&
        restored.controlled.at(5).id==90 && restored.emitters.at(90).targets.size()==1,
        "X060 retirement repairs swapped target index without disturbing the other emitter");
    restored.forget({10,204,4,YR_TECHNO_UNIT});
    Verify(restored.emitters.at(70).targets.empty() && restored.controlled.size()==1,
        "X060 restored target write affects only its own emitter");
    restored.clear();
    Verify(restored.emitters.empty() && restored.controlled.empty() && !restored.digest &&
        !restored.round.source && restored.round.last==-1,"N160 reset across sessions");
}
