// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the same saved mount under the existing full, no-paint,
// no-plan and no-harvest-quote connections. No wire offsets assumed.
std::vector<uint8_t> trailSeed,trailNext;
uint64_t trailSeedWord{},trailNextWord{};
const auto checkTrailConnection=[&](bool synchronized) {
    YR_SidebarConfigV2 ini{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t cap)->int32_t {
        if (layer!=YR_INI_ART) return 0;
        const char* v=nullptr;
        if (!strcmp(section,"Flamer") && !strcmp(key,"LaserTrail0.Type")) v="Smoke";
        if (!strcmp(section,"Smoke")) {
            if (!strcmp(key,"DrawType")) v="Anim";
            if (!strcmp(key,"SegmentLength")) v="64";
            if (!strcmp(key,"Anim.While")) v="B,A";
        }
        return v ? std::snprintf(buf,cap,"%s",v) : 0;
    },nullptr};
    const auto rebind=[](YR_SavedActorV1 a,YR_TechnoRefV1* out)->int32_t {
        if (a.id!=87 || a.kind!=YR_TECHNO_UNIT) return 0;
        *out={20,99,a.id,a.kind};return 1;
    };
    const auto configure=[&] {
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&ini,YR_TECHNO_UNIT,61,"Flamer");
    };
    static int position{},samples{};
    samples=0;
    YR_BEventV1 event{sizeof(event)};
    event.stage=YR_B_MOTION_PLAN;event.instance=87;event.type_index=61;
    event.owner={1,2,19};event.actor={19,63,87,YR_TECHNO_UNIT};
    event.data.motion.sample=[](YR_BPointV1,unsigned,YR_BMotionSampleV1* point)->int32_t {
        ++samples;point->point={position,400,0};return 1;
    };
    module.clear(module.user);configure();
    Verify(!word(module.user) && bool(mealMotion)==synchronized,
        "X097 isolated connection state");
    const auto size=module.state_size;
    const bool first=trailSeed.empty();
    if (!first) Verify(size==trailSeed.size(),"X097 identical wire length after reconnect");
    if (!synchronized) {
        Verify(!first && !module.validate(module.user,trailSeed.data(),size) &&
            !module.restore(module.user,trailSeed.data(),size,rebind) && !word(module.user),
            "X097 nonempty anchors require synchronized motion on restore");
        event.stage=YR_B_MOTION;event.tick=31;position=300;
        Verify(air[31] && air[31](module.user,&event,nullptr)==YR_B_PASS &&
            !word(module.user) && !samples,"X097 no local substitute for simulation");
    } else {
        YR_BReplyV1 reply{sizeof(reply),-1};
        if (first) {
            event.tick=31;position=300;
            Verify(mealMotion(module.user,&event,&reply)==YR_B_PASS &&
                reply.value==-1 && samples==1,"X097 seed without transition");
            trailSeed.resize(size);
            trailSeedWord=word(module.user);
            Verify(trailSeedWord && module.save(module.user,trailSeed.data(),size),
                "X097 active mount saved on full connection");
        }
        module.clear(module.user);
        Verify(module.validate(module.user,trailSeed.data(),size) &&
            module.restore(module.user,trailSeed.data(),size,rebind) &&
            word(module.user)==trailSeedWord,"X097 active mount crosses local service changes");
        configure();
        std::vector<uint8_t> bytes(size);
        Verify(module.save(module.user,bytes.data(),size) && bytes==trailSeed,
            "X097 rebind preserves exact wire bytes");
        event.owner.generation=20;event.actor={20,99,87,YR_TECHNO_UNIT};
        event.tick=32;position=365;samples=0;
        Verify(mealMotion(module.user,&event,&reply)==YR_B_SET && samples==1 &&
            reply.count==1 && reply.emissions && reply.emissions[0].position.x==365 &&
            reply.emissions[0].count==2 && reply.emissions[0].animations &&
            reply.emissions[0].animations[0]==1 && reply.emissions[0].animations[1]==0,
            "X097 same ordered choices after restoring an interval");
        Verify(module.save(module.user,bytes.data(),size) && bytes!=trailSeed &&
            word(module.user)!=trailSeedWord,"X097 mount advances from restored point");
        if (first) {trailNext=bytes;trailNextWord=word(module.user);}
        else Verify(bytes==trailNext && word(module.user)==trailNextWord,
            "X097 same simulation with or without local paint and harvest quote");
    }
    module.clear(module.user);
    module.configure(module.user,nullptr,0,-1,nullptr);
};
checkTrailConnection(true);
