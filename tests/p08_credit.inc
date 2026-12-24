// SPDX-License-Identifier: GPL-3.0-or-later
// Reuse public timing, retirement and loadout hooks. No offsets into the module.
{
    const auto originalSource=attacker;
    const auto originalVictim=recipient;
    const auto originalHouse=party;
    const auto facts=ops.target_facts;
    const auto bindHouse=objects.bind_house;
    std::vector<uint8_t> first(module.state_size),renewed(module.state_size),snapshot(module.state_size);
    auto encode=[&](auto& data) {
        return module.save(module.user,data.data(),module.state_size) &&
            module.validate(module.user,data.data(),module.state_size);
    };

    hit(92,1);
    const auto initial=word(module.user);
    Verify(initial && encode(first),"X148 first mark, live invoker and deadline");
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(module.validate(module.user,first.data(),module.state_size) && word(module.user)==initial,
        "X148 mark preflight is independent of the current map");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,19,"T");
    attacker={19,113,17,YR_TECHNO_UNIT};
    ops.target_facts=[](YR_BHouseV1,const YR_TechnoRefV1*,const YR_TechnoRefV1*,int,int,YR_BTargetFactsV1* f)->int32_t {
        if (f->struct_size<sizeof(YR_BTargetDetailsV1)) return 0;
        f->owner={6,60,19};
        reinterpret_cast<YR_BTargetDetailsV1*>(f)->verses_nonzero=1;return 1;
    };
    hit(92,2);
    Verify(word(module.user)==initial && encode(snapshot) && snapshot==first,
        "X148 stale owner slot cannot replace a live mark or extend the deadline");
    ops.target_facts=facts;
    hit(92,3);
    const auto fresh=word(module.user);
    Verify(fresh && fresh!=initial && encode(renewed) && renewed!=first,"X148 valid second hit refreshes credit");
    onRetire(module.user,16);
    after(module.user,37,6);
    Verify(word(module.user)==fresh && encode(snapshot) && snapshot==renewed,
        "X148 superseded owner retirement and expiry leave exact save intact");
    party={7,71,19};
    Verify(ask(0,7)==YR_B_SET && r.owner.id==60 && r.owner.slot==5 && r.target.id==17 &&
        r.target.registration==113 && ask(0,7)==YR_B_PASS,"X148 victim capture keeps original invoker house exactly once");
    party=originalHouse;

    objects.bind_house=[](const YR_SavedHouseV1* h,YR_WorldHouseV1* live)->int32_t {
        *live={19,h->slot+1,h->id};return 1;
    };
    Verify(!module.restore(module.user,renewed.data(),module.state_size,rebind) && !word(module.user) &&
        ask(0,7)==YR_B_PASS,"X148 reject stale credited house slot on rebind");
    objects.bind_house=bindHouse;
    Verify(!module.restore(module.user,renewed.data(),module.state_size,
        [](YR_SavedActorV1 v,YR_TechnoRefV1* ref)->int32_t {
            *ref={v.id==17 ? 20ull:19ull,uint64_t(v.id+900),v.id,v.kind};return 1;
        }) && !word(module.user),"X148 mixed generation rebind is atomic");
    Verify(module.restore(module.user,renewed.data(),module.state_size,rebind) && word(module.user)==fresh &&
        encode(snapshot) && snapshot==renewed && ask(0,7)==YR_B_PASS,
        "X148 rebind exact bytes, stale registration cannot consume");
    recipient.registration=915;
    after(module.user,37,6);
    party={7,71,19};
    Verify(ask(0,7)==YR_B_SET && r.owner.id==60 && r.owner.slot==5 && r.target.id==17 &&
        r.target.registration==917 && ask(0,7)==YR_B_PASS,"X148 rebound capture retains the saved house and new registration");
    party=originalHouse;

    Verify(module.restore(module.user,renewed.data(),module.state_size,rebind),"X148 restore before retirement");
    onRetire(module.user,17);
    Verify(encode(snapshot) && snapshot!=renewed && word(module.user)!=fresh,"X148 retire only unit credit");
    module.clear(module.user);
    Verify(module.restore(module.user,snapshot.data(),module.state_size,rebind) &&
        ask(0,7)==YR_B_SET && !r.target.registration && r.owner.id==60 && r.owner.slot==5,
        "X148 retired invoker remains absent after another save and restore");
    Verify(module.restore(module.user,renewed.data(),module.state_size,rebind),"X148 restore before clock drain");
    after(module.user,37,7);
    Verify(word(module.user)==fresh,"X148 refreshed mark live one tick before expiry");
    after(module.user,37,8);
    Verify(!word(module.user) && ask(0,8)==YR_B_PASS,"X148 refreshed mark expires on exact tick after restore");
    recipient=originalVictim;
    attacker=originalSource;
    hit(91,9,YR_B_AT_RECEIVE);
    party={7,71,19};
    Verify(ask(0,10)==YR_B_SET && !r.owner.generation && !r.target.registration,
        "X148 Target replacement delegates ownership to the captured victim at death");
    party=originalHouse;
    module.clear(module.user);
}
