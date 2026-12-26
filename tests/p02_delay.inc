// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct DelaySetting {const char *rule,*map;} values{"3",""};
    auto delayed=cfg;
    delayed.localize=nullptr;
    delayed.context=&values;
    delayed.read=[](void* ctx,uint32_t layer,const char* section,const char* key,char* buf,uint32_t cap)->int {
        const auto& d=*static_cast<DelaySetting*>(ctx);
        const char* v="";
        if (!strcmp(section,"Timer")) {
            if (!strcmp(key,"TiberiumEater.TransDelay"))
                v=layer==YR_INI_RULES ? d.rule : layer==YR_INI_MAP ? d.map : "";
            if (layer==YR_INI_RULES && !strcmp(key,"TiberiumEater.AmountPerCell")) v="3";
            if (layer==YR_INI_RULES && !strcmp(key,"TiberiumEater.CashMultiplier")) v="0.5";
        }
        return std::snprintf(buf,cap,"%s",v);
    };
    auto bindTimer=[&] {module.configure(module.user,&delayed,YR_TECHNO_UNIT,32,"Timer");};
    bindTimer();
    const auto baseline=word(module.user);
    const int old=debits;
    run(15);run(15);
    const auto start=word(module.user);
    Verify(debits==old+1 && start!=baseline,"N117 first deposit immediate, duplicate motion ignored");
    suppressed=1;run(16);suppressed=0;
    Verify(word(module.user)==start,"N117 disabled miner pauses clock");
    e.data.motion.removed=1;run(17);e.data.motion.removed=0;
    Verify(word(module.user)==start,"N117 temporary removal pauses clock");
    run(18);
    const auto remaining=word(module.user);
    Verify(remaining!=start && remaining!=baseline && debits==old+1,"N117 first eligible tick");
    std::vector<uint8_t> saved(module.state_size),copy(module.state_size);
    constexpr uint32_t offset=Save24::Meal.begin;
    const auto ok=[&](const auto& data){return module.validate(module.user,data.data(),module.state_size);};
    Verify(module.save(module.user,saved.data(),module.state_size) && ok(saved) &&
        !module.validate(module.user,saved.data(),offset),"N117 snapshot and prior length");
    withMeals=saved;
    copy=saved;copy[offset]=0;
    Verify(!ok(copy) && word(module.user)==remaining,"N117 wrong version has no side effects");
    copy=saved;copy[offset+4]=2;
    std::memcpy(copy.data()+offset+16,copy.data()+offset+8,8);
    Verify(!ok(copy),"N117 reject duplicate permanent ID");
    copy=saved;copy[offset+15]|=0xc0;
    Verify(!ok(copy),"N117 reject building cooldown");
    copy=saved;copy[offset+8]=0;
    Verify(!ok(copy),"N117 reject zero time");
    copy=saved;copy[offset+16]=1;
    Verify(!ok(copy),"N117 reject padding");
    auto rebind=[](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t {
        *out={19,121,id.id,id.kind};return 1;
    };
    Verify(!module.restore(module.user,saved.data(),module.state_size,
        [](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t {
            *out={19,121,id.id+1,id.kind};return 1;
        }) && !word(module.user),"N117 identity mismatch clears all state");
    Verify(module.restore(module.user,saved.data(),module.state_size,rebind) && word(module.user)==remaining &&
        module.save(module.user,copy.data(),module.state_size) && copy==saved,"N117 rebinding preserves remaining time and bytes");
    run(19);
    Verify(debits==old+1 && word(module.user)==remaining,"N117 stale registration cannot consume time");
    e.actor.registration=121;
    run(20);run(21);
    Verify(debits==old+2 && word(module.user)==start,"N117 exact third active tick after save");
    onRetire(module.user,32);
    Verify(word(module.user)==baseline,"N117 permanent departure removes clock");
    suppressed=2;run(22);suppressed=0;
    Verify(debits==old+2 && word(module.user)==baseline,"N117 refused transfer never starts cooldown");
    run(23);
    Verify(debits==old+3,"N117 first success after refusal");
    onRetire(module.user,32);
    values.map="-1";bindTimer();run(24);
    Verify(debits==old+3 && word(module.user)==baseline,"N117 negative map value disables rules delay");
    values.map="1";bindTimer();run(25);run(26);
    Verify(debits==old+5 && word(module.user)==baseline,"N117 one-frame delay has no durable row");
    values.map="2147483647";bindTimer();run(27);run(28);
    Verify(debits==old+6 && word(module.user)!=baseline,"N117 largest interval without frame overflow");
    module.clear(module.user);
    Verify(!word(module.user),"N117 scenario cleanup");
    // Materialize a full valid persistent section once. No need to spawn
    // thousands of fake movers or run unrelated per-frame callbacks.
    const uint32_t full=8192;
    copy=saved;
    std::memcpy(copy.data()+offset+4,&full,4);
    for (unsigned i=0;i<full;++i) {
        const auto id=i+1==full ? uint32_t(INT_MAX) : 1000u+i;
        const uint64_t packed=(uint64_t(i%3)<<62)|(uint64_t(id)<<31)|INT_MAX;
        std::memcpy(copy.data()+offset+8+i*8,&packed,8);
    }
    Verify(ok(copy) && !module.restore(module.user,copy.data(),module.state_size,
        [](YR_SavedActorV1 id,YR_TechnoRefV1* out)->int32_t {
            *out={uint64_t(id.id==1001 ? 20 : 19),121,id.id,id.kind};return 1;
        }) && !word(module.user),"N117 mixed generations undo earlier restored rows");
    Verify(module.restore(module.user,copy.data(),module.state_size,rebind) &&
        module.save(module.user,saved.data(),module.state_size) && saved==copy,
        "N117 full table, all mobile families, max ID and maximum delay round trip");
    ++copy[offset+4];
    Verify(!ok(copy),"N117 count above fixed section capacity");
    const int beforeFull=tries;
    run(29);
    Verify(tries==beforeFull && debits==old+6,"N117 full clock table cannot authorize a debit");
    onRetire(module.user,1000);run(30);
    Verify(debits==old+7,"N117 retirement releases exactly one slot");
    uint64_t firstRow=0;
    Verify(module.save(module.user,copy.data(),module.state_size) && ok(copy),
        "N117 reused capacity saves in canonical order");
    std::memcpy(&firstRow,copy.data()+offset+8,sizeof(firstRow));
    Verify(firstRow==((uint64_t(YR_TECHNO_UNIT)<<62)|(uint64_t(32)<<31)|INT_MAX),
        "N117 reused node drops old actor kind, ID and interval");
    onRetire(module.user,32);
    const auto released=word(module.user);
    suppressed=2;run(31);run(32);suppressed=0;
    Verify(debits==old+7 && word(module.user)==released &&
        module.save(module.user,copy.data(),module.state_size) && ok(copy) &&
        !copy[offset+8+8*(full-1)],"N117 refused retries retain no saved or sync row");
    run(33);
    Verify(debits==old+8 && word(module.user)!=released,
        "N117 failed reservations do not consume the last slot");
    onRetire(module.user,32);
    module.clear(module.user);
    Verify(!word(module.user),"N117 no carry-over after full table");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,32,"EatOff");
}
