// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(postHooks[0] && postHooks[1] && postHooks[2] && air[16],"post hit subscription group");
    auto savedLayer=ordered.ordered_layer;
    ordered.ordered_layer=[](int,YR_BLayerRecordV1*)->int32_t {return 0;};
    const auto oldActor=ops.actor;const auto oldAsset=ops.asset;
    const auto oldFacts=ops.target_facts;const auto oldStep=ops.step;
    static YR_BPointV1 position;
    static bool blocked;
    static int facing;
    blocked=false;position={640,640,0};facing=0;
    ops.actor=[](const YR_TechnoRefV1*,int,YR_BActorV1* a)->int32_t {
        if (a->struct_size<sizeof(YR_BActorStateV1)) return 0;
        auto& v=*reinterpret_cast<YR_BActorStateV1*>(a);
        a->position=position;a->owner={5,60,19};a->strength=40;
        v.active=1;v.maximum=90;v.rank=1;return 1;
    };
    ops.asset=[](uint64_t generation,int kind,const char* name,int id)->int32_t {
        if (generation!=19) return -1;
        if (kind==YR_TYPE_WARHEAD && !name) return id-90;
        return kind==YR_TYPE_WEAPON && name && !strcmp(name,"GUN") ? 0:-1;
    };
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1* out)->int32_t {
        if (out->struct_size<sizeof(YR_BTargetDetailsV1)) return 0;
        out->owner={5,60,19};reinterpret_cast<YR_BTargetDetailsV1*>(out)->verses_nonzero=1;return 1;
    };
    ops.step=[](const YR_TechnoRefV1*,YR_BHouseV1,YR_BPointV1,YR_BShiftProbeV1* p)->int32_t {
        p->from=position;p->facing=facing;p->falling=position.z>0;
        p->can_enter=!blocked && !p->falling;return 1;
    };
    module.clear(module.user);
    YR_TechnoRefV1 recipient{19,111,15,YR_TECHNO_UNIT},attacker{19,112,16,YR_TECHNO_UNIT};
    YR_BHouseV1 party{5,60,19};
    YR_BReplyV1 r{};
    YR_BPointV1 center{1664,640,0};
    auto hit=[&](int head,int tick,int phase=YR_B_AT_DETONATION) {
        YR_BEventV1 e{sizeof(e)};e.stage=YR_B_TARGET_TIMING;e.kind=phase;e.tick=tick;
        e.target=recipient;e.actor=head==94 ? recipient:attacker;e.owner=party;
        e.position=center;e.data.hit_policy.victim=party;
        e.type_index=head;e.instance=YR_B_TIMING_FACTS|YR_B_TIMING_NONZERO;
        r={sizeof(r)};
        Verify(air[16](module.user,&e,&r)==YR_B_PASS,"timing does not redirect damage");
    };
    auto ask=[&](int hook,int tick,int committed=0) {
        YR_BEventV1 e{sizeof(e)};
        e.stage=hook==0 ? YR_B_DEATH_LOADOUT:hook==1 ? YR_B_DISPLACE:YR_B_DISPLACE_RESULT;
        e.actor=recipient;e.owner=party;e.position=position;e.tick=tick;e.original=committed;
        r={sizeof(r)};return postHooks[hook](module.user,&e,&r);
    };
    auto rebind=[](YR_SavedActorV1 v,YR_TechnoRefV1* ref)->int32_t {
        *ref={19,uint64_t(v.id+900),v.id,v.kind};return 1;
    };
#include "p08_rebind.inc"
#include "p08_credit.inc"
    hit(92,1);
    attacker.id=17;attacker.registration=113;
    hit(92,3);
    const auto updated=word(module.user);
    onRetire(module.user,16);
    after(module.user,37,6);
    Verify(updated && word(module.user)==updated && ask(0,6)==YR_B_SET && r.target.id==17 &&
        !word(module.user),"a refreshed mark ignores the old source and old deadline");
    hit(92,6);hit(91,7,YR_B_AT_RECEIVE);
    onRetire(module.user,17);
    after(module.user,37,11);
    Verify(ask(0,11)==YR_B_SET && !r.owner.generation && !word(module.user),
        "permanent victim credit detaches both old links");
    attacker.id=16;attacker.registration=112;
    hit(92,11,YR_B_AT_RECEIVE);Verify(!word(module.user),"wrong timing ignored");
    hit(92,12);Verify(ask(0,14)==YR_B_SET && r.dx==0 && r.owner.id==60 && r.target.id==16 &&
        ask(0,14)==YR_B_PASS,"invoker credit and one consumption");
    hit(92,15);Verify(ask(0,20)==YR_B_PASS && !word(module.user),"exact expiry");
    hit(91,21,YR_B_AT_RECEIVE);
    Verify(ask(0,100)==YR_B_SET && !r.owner.generation && !r.target.registration,"permanent victim ownership");
    blocked=true;hit(93,101);Verify(ask(1,101)==YR_B_PASS && !word(module.user),"blocked destination");
    blocked=false;hit(93,102);hit(92,102);
    auto digest=word(module.user);
    Verify(digest && ask(1,102)==YR_B_SET && r.value==YR_B_SHIFT_ARC && r.displace->to.y==896 &&
        r.displace->to.z==128 && r.displace->owner.id==60 && word(module.user)==digest,"arc proposal does not advance state");
    const auto proposal=*r.displace;
    std::vector<uint8_t> image(module.state_size);
    Verify(!module.save(module.user,image.data(),module.state_size),"uncommitted motion cannot be saved");
    position=proposal.to;ask(2,102,1);
    Verify(ask(1,102)==YR_B_PASS && word(module.user)!=digest,"one step per frame");
    digest=word(module.user);
    Verify(module.save(module.user,image.data(),module.state_size) &&
        module.validate(module.user,image.data(),module.state_size) &&
        !module.validate(module.user,image.data(),Save24::PostHit.begin),"post hit segment and old length");
    constexpr uint32_t at=Save24::PostHit.begin;
    withPostHit=image;
    {
        auto mixed=image;
        Verify(withDelay.size()==mixed.size(),"W97 complete delay fixture");
        std::memcpy(mixed.data()+Save24::Delay.begin,withDelay.data()+Save24::Delay.begin,Save24::Delay.bytes);
        Verify(module.validate(module.user,mixed.data(),module.state_size) &&
            module.restore(module.user,mixed.data(),module.state_size,rebind),"W97 delay with mark and arc");
        const auto combined=word(module.user);
        auto copy=image;
        Verify(combined && combined!=digest && module.save(module.user,copy.data(),module.state_size) &&
            copy==mixed,"W97 mixed canonical image and digest");
        mixed[at+Save24::PostHit.bytes-1]=1;
        Verify(!module.validate(module.user,mixed.data(),module.state_size) && word(module.user)==combined &&
            !module.restore(module.user,mixed.data(),module.state_size,rebind) &&
            !word(module.user),"W97 invalid final padding clears earlier clocks");
    }
    image[at+32+28]^=1;
    Verify(module.validate(module.user,image.data(),module.state_size) &&
        !module.restore(module.user,image.data(),module.state_size,rebind) && !word(module.user),
        "X148 mismatched weapon fails bound restore and clears state");
    image[at+32+40]=2;
    Verify(!module.validate(module.user,image.data(),module.state_size),"X148 invalid credit mode at preflight");
    image[at+32+40]=withPostHit[at+32+40];
    image[at+32+28]^=1;
    image[at+32+1024*48+24]=3;
    Verify(!module.validate(module.user,image.data(),module.state_size),"invalid shift age");
    image[at+32+1024*48+24]=1;
    Verify(!module.restore(module.user,image.data(),module.state_size,[](YR_SavedActorV1,YR_TechnoRefV1*)->int32_t {
        return 0;}) && !word(module.user),"failed restore clears both indices");
    Verify(module.restore(module.user,image.data(),module.state_size,rebind) && word(module.user)==digest,
        "stable digest after rebind");
    Verify(ask(0,103)==YR_B_PASS,"old registration rejected");
    recipient.registration=915;attacker.registration=916;
    onRetire(module.user,16);
    Verify(ask(0,103)==YR_B_SET && r.owner.id==60 && !r.target.registration,"retired invoker retains original house");
    Verify(ask(1,103)==YR_B_SET && r.value==YR_B_SHIFT_ARC && r.displace->to.z==0 &&
        r.displace->to.y==1152,"continue falling after restore");
    position=r.displace->to;ask(2,103,1);Verify(!word(module.user),"landing finishes arc");
    position={640,640,0};hit(94,120);
    Verify(ask(1,120)==YR_B_SET && r.value==YR_B_SHIFT_STEP && r.displace->to.x==768,"traction first sample");
    ask(2,120,0);Verify(!word(module.user),"rejected step restores native movement");
    hit(94,121);
    for (int n=0;n<2;++n) {
        Verify(ask(1,121+n)==YR_B_SET && r.displace->to.x==768+128*n,"traction budget");
        position=r.displace->to;ask(2,121+n,1);
    }
    Verify(!word(module.user) && position.x==896,"half a cell cannot pay for another whole step");
    position={641,642,0};center={1664,1664,0};hit(94,124);
    Verify(ask(1,124)==YR_B_SET && r.displace->to.x==732 && r.displace->to.y==733,"diagonal candidate preserves subcell");
    position=r.displace->to;ask(2,124,1);
    Verify(ask(1,125)==YR_B_SET,"second diagonal sample");
    position=r.displace->to;ask(2,125,1);
    Verify(ask(1,126)==YR_B_SET && r.displace->to.x==897 && r.displace->to.y==898,"exact diagonal landing");
    position=r.displace->to;ask(2,126,1);
    position={640,640,0};center={1664,640,0};blocked=true;
    hit(94,127);Verify(!word(module.user),"occupied pull destinations skipped");
    blocked=false;hit(94,128);
    Verify(ask(1,128)==YR_B_SET && ask(1,129)==YR_B_PASS && !word(module.user),"missing result cancels without advancement");
    auto size=ops.struct_size;ops.struct_size=offsetof(YR_BOperationsV1,step);
    hit(93,130);Verify(!word(module.user),"short step prefix");
    ops.struct_size=size;
    hit(92,131);after(module.user,37,Save24::Repair.bytes);
    auto drained=[&] {
        if (!module.save(module.user,image.data(),module.state_size)) return false;
        uint32_t marks{},paths{};
        std::memcpy(&marks,image.data()+at+4,4);
        std::memcpy(&paths,image.data()+at+8,4);
        return marks==0 && paths==0;
    };
    Verify(drained(),"expired clock removed before death event");
    Verify(!word(module.user) && ask(0,Save24::Repair.bytes)==YR_B_PASS,"expired effect removed from digest");
    hit(94,140);party.id=61;Verify(ask(1,140)==YR_B_PASS && !word(module.user),"capture cancels shift");
    party.id=60;hit(94,142);hit(92,142);onRetire(module.user,15);
    Verify(!word(module.user),"recipient retirement clears both effects");
    auto oldRecipient=recipient;
    for (int n=0;n<1024;++n) {
        recipient.id=1000+n;recipient.registration=10000+n;
        hit(92,200);
    }
    auto fullDigest=word(module.user);
    Verify(fullDigest && module.save(module.user,image.data(),module.state_size) &&
        module.validate(module.user,image.data(),module.state_size),"1024 pending replacement clocks");
    auto duplicate=image;
    std::memcpy(duplicate.data()+at+32+48,duplicate.data()+at+32,4);
    Verify(!module.validate(module.user,duplicate.data(),module.state_size),"duplicate post-hit identity");
    recipient.id=3000;recipient.registration=13000;
    hit(92,200);Verify(word(module.user)==fullDigest && ask(0,201)==YR_B_PASS,"capacity fallback");
    onRetire(module.user,attacker.id);
    Verify(word(module.user)!=fullDigest,"all and only associated credits are retired");
    after(module.user,37,205);
    Verify(drained() && !word(module.user),"due clock drain");
    Verify(module.restore(module.user,withPostHit.data(),module.state_size,rebind),"W97 restore before type rebind");
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    Verify(word(module.user)==digest && module.validate(module.user,withPostHit.data(),module.state_size) &&
        module.save(module.user,image.data(),module.state_size) && image==withPostHit,
        "W97 type rebind retains restored marks and paths");
    recipient=oldRecipient;
    ordered.ordered_layer=savedLayer;
    ops.step=oldStep;ops.actor=oldActor;ops.target_facts=oldFacts;ops.asset=oldAsset;
    module.clear(module.user);
}
