// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/scale_runtime.h"
static void CheckScaleRuntime() {
    using namespace PhobosScale;
    Runtime r;
    YR_TechnoRefV1 a{11,12,321,YR_TECHNO_UNIT};
    Hit h{.5,.25,10,4};
    r.hit(a,2,10,h);
    Verify(r.scale(a,2,10)==1000 && r.scale(a,2,12)==750,"smooth first hit");
    r.hit(a,2,12,h);
    Verify(r.scale(a,2,12)==750 && r.scale(a,2,14)==500 && r.scale(a,2,16)==250,
        "rapid hits stack against target");
    h.minimum=.6;
    r.hit(a,2,17,h);
    Verify(r.scale(a,2,19)==250 && r.scale(a,2,29)==625,"higher minimum never enlarges");
    h.minimum=.25;
    r.hit(a,2,29,h);
    Verify(r.scale(a,2,29)==625 && r.scale(a,2,33)==313,"hit during recovery starts from display");
    r.layers(a,2,33,2.,4);
    const auto digest=r.word();
    Verify(digest && r.scale(a,2,35)==469 && r.scale(a,2,35)==469 && r.word()==digest,
        "draw does not advance simulation");
    Verify(r.scale(a,3,35)==1000,"type mismatch");
    std::vector<uint8_t> data(Runtime::bytes);
    YR_ModulesV1 modules{sizeof(modules)};
    modules.persist=[](const YR_TechnoRefV1* v,YR_SavedActorV1* out)->int32_t {
        *out={v->id,v->kind};return 1;
    };
    Verify(r.save(data.data(),modules) && Runtime::read(data.data()),"scale state validated");
    data.back()=3;
    Verify(!Runtime::read(data.data()),"scale corrupt padding");
    data.back()=0;
    r.clear();
    Verify(Runtime::read(data.data(),&r,[](YR_SavedActorV1 v,YR_TechnoRefV1* out)->int32_t {
        *out={21,22,v.id,v.kind};return 1;
    }) && r.word()==digest && r.scale(a,2,35)==1000,"scale restore rebinding");
    a.generation=21;a.registration=22;
    Verify(r.scale(a,2,35)==469,"scale after reload");
    r.layers(a,2,37,1.,0);
    Verify(r.scale(a,2,37)==625 && r.scale(a,2,43)==1000,"effect removal and weapon expiry");
    r.advance(a.id,2,43);
    Verify(!r.word(),"expired scale retired");
    r.layers(a,2,50,.75,0);
    r.retire(a.id);
    Verify(!r.word() && r.scale(a,2,50)==1000,"scale removed with actor");
    auto b=a;++b.id;++b.registration;
    r.layers(a,2,51,.00001,0);
    r.layers(b,2,51,20.,0);
    Verify(r.scale(a,2,51)==1 && r.scale(b,2,51)==8000,"both voxel display limits");
    Verify(r.save(data.data(),modules),"two active scales");
    Runtime trial;
    Verify(!Runtime::read(data.data(),&trial,[](YR_SavedActorV1 v,YR_TechnoRefV1* out)->int32_t {
        *out={uint64_t(v.id),22,v.id,v.kind};return 1;
    }),"cross-session scale restore rejected");
    trial.clear();
    r.advance(a.id,3,52);
    Verify(r.scale(a,2,52)==1000 && r.scale(b,2,52)==8000,"type change retires only original actor");
    r.invalidate(b,2,52);
    Verify(!r.word(),"invalid layer read drops derived scale");
}
