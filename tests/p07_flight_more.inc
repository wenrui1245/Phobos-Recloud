// SPDX-License-Identifier: GPL-3.0-or-later
// Compare uninterrupted movement with a fresh module restore at the
// boundary between an accepted segment and the next proposal. Native
// position and velocity come from the host event, never the DLL save.
{
    const auto oldSurface=ops.surface;
    const auto oldMark=markX;
    auto compare=[&](int type,YR_BPointV1 muzzle,YR_BPointV1 aim,int lastX,int lastZ,int steps) {
        auto e=born;e.tick=101;e.stage=YR_B_INITIAL;e.type_index=type;e.position=muzzle;
        e.data.flight={};e.data.flight.warhead=90;e.data.flight.destination=aim;
        markX=180;
        if (type==79) e.target={19,77,22,YR_TECHNO_UNIT};
        YR_BReplyV1 init{sizeof(init)};
        Verify(air[33](module.user,&e,&init)==YR_B_STOP && !word(module.user),"reload profile launch");
        if (init.value==YR_B_MANAGED_ORIGIN) e.position={init.dx,init.dy,int(init.count)};
        e.data.flight.vx=init.vx;e.data.flight.vy=init.vy;e.data.flight.vz=init.vz;
        e.stage=YR_B_CREATE;
        air[28](module.user,&e,nullptr);
        Verify(word(module.user)!=0,"reload profile has a registered clock");
        e.data.path={muzzle,aim,init.vx,init.vy,init.vz};
        auto propose=[&](YR_BEventV1& current) {
            YR_BReplyV1 action{sizeof(action)};
            current.stage=YR_B_PATH;
            Verify(air[34](module.user,&current,&action)==YR_B_STOP,"reload segment present");
            return action;
        };
        auto commit=[&](YR_BEventV1& current,const YR_BReplyV1& action) {
            auto& path=current.data.path;
            path.source=current.position;
            current.position={action.dx,action.dy,int(action.count)};
            path.vx=action.vx;path.vy=action.vy;path.vz=action.vz;
            current.stage=YR_B_PATH_RESULT;
            air[32](module.user,&current,nullptr);
            path.source=muzzle;
        };
        ++e.tick;
        const auto first=propose(e);
        Verify(first.value==YR_B_MANAGED,"first segment is nonterminal");
        commit(e,first);
        const auto stamp=word(module.user);
        const auto checkpoint=e;
        if (type==79) markX=46;
        ++e.tick;
        const auto pending=propose(e);
        Verify(stamp && stamp==word(module.user) && module.save(module.user,blob.data(),module.state_size) &&
            module.validate(module.user,blob.data(),module.state_size),"save excludes an uncommitted proposal");
        struct Step {int x,y,z,mode;double vx,vy,vz;uint64_t digest;};
        Step expected[3]{};
        auto run=[&](bool loaded) {
            auto current=checkpoint;
            // The next target vanished before the proposed segment won.
            current.target={};
            for (int i=0;i<steps;++i) {
                ++current.tick;
                const auto a=propose(current);
                if (i+1<steps) Verify(a.value==YR_B_MANAGED,"never advance after a terminal segment");
                commit(current,a);
                auto& point=expected[i];
                if (!loaded) point={a.dx,a.dy,int(a.count),a.value,a.vx,a.vy,a.vz,word(module.user)};
                else Verify(point.x==a.dx && point.y==a.dy && point.z==int(a.count) && point.mode==a.value &&
                    point.vx==a.vx && point.vy==a.vy && point.vz==a.vz && point.digest==word(module.user),
                    "same position, velocity, segment mode and cursor after restore");
            }
            if (current.position.x!=lastX || current.position.y!=10 || current.position.z!=lastZ)
                std::fprintf(stderr,"flight %d load %d at (%d,%d,%d) expected (%d,10,%d)\n",type,int(loaded),
                    current.position.x,current.position.y,current.position.z,lastX,lastZ);
            Verify(current.position.x==lastX && current.position.y==10 && current.position.z==lastZ,
                "known endpoint independent of reload comparison");
            if (type==79) {
                current.stage=YR_B_FLIGHT;current.data.flight={};current.data.flight.warhead=90;
                YR_BReplyV1 end{sizeof(end)};
                Verify(air[35](module.user,&current,&end)==YR_B_PASS,"tracer active one tick before expiry");
                ++current.tick;
                Verify(air[35](module.user,&current,&end)==YR_B_STOP && end.value==YR_B_REMOVE,
                    "peaceful expiry survives target loss and restore");
            } else Verify(expected[steps-1].mode==YR_B_END_SEGMENT,"exact terminal segment");
        };
        run(false);
        module.clear(module.user);++shotRegistration;
        Verify(!word(module.user) && module.restore(module.user,blob.data(),module.state_size,noActors) &&
            word(module.user)==stamp,"reload at matching registration epoch");
        commit(e,pending);
        Verify(word(module.user)==stamp,"late pre-load receipt cannot commit after restore");
        run(true);
        air[29](module.user,&gone,nullptr);
        Verify(!word(module.user),"retire after restored flight");
    };
    compare(76,{10,10,5},{310,10,5},138,5,2);       // missile range ends before the target
    compare(78,{10,10,220},{310,10,8},110,8,1);    // bridge to floor, then cliff
    compare(79,{10,10,0},{180,10,0},170,0,2);      // last accepted aim, then peaceful removal
    compare(80,{10,10,1000},{410,10,1000},410,1000,2); // proximity snap precedes landing
    ops.surface=[](uint64_t g,YR_BPointV1 at,YR_BSurfaceV1* v)->int32_t {
        if (g!=19) return 0;
        v->height=at.x>=410 ? 1017 : 700;
        return 1;
    };
    compare(80,{10,10,1000},{610,10,1000},410,1017,3); // descending floor crossing
    ops.surface=oldSurface;markX=oldMark;
}
