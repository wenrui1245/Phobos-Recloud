// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto shot=born,hit=impact;
    shot.type_index=hit.type_index=94;
    factor=.5;
    air[28](module.user,&shot,&reply);
    const double speed=.45*std::sqrt(30.);
    Verify(air[26](module.user,&hit,&reply)==YR_B_SET && reply.actions->damage==12 &&
        std::abs(reply.actions->vx-.6*speed)<1.e-10 && std::abs(reply.actions->vy-.8*speed)<1.e-10 &&
        std::abs(reply.actions->vz-12.5/speed)<1.e-10,"lobbed floater return uses impact origin");
    const auto beforeLoad=*reply.actions;
    const auto original=word(module.user);
    Verify(original && module.save(module.user,blob.data(),module.state_size) &&
        module.validate(module.user,blob.data(),module.state_size),"save lobbed parent in flight");
    module.clear(module.user);++shotRegistration;
    factor=3.;
    // An adjusted explosion center is distinct from the bullet location.
    hit.position={1010,1012,1005};
    Verify(module.restore(module.user,blob.data(),module.state_size,noActors) &&
        word(module.user)==original && air[26](module.user,&hit,&reply)==YR_B_SET &&
        reply.count==1 && reply.actions->position.x==10 && reply.actions->position.y==12 &&
        reply.actions->position.z==5 && reply.actions->destination.x==13 &&
        reply.actions->destination.y==16 && reply.actions->destination.z==5 &&
        reply.actions->damage==beforeLoad.damage && reply.actions->vx==beforeLoad.vx &&
        reply.actions->vy==beforeLoad.vy && reply.actions->vz==beforeLoad.vz,
        "rebound lob starts at the accepted bullet location with launch-time factor");
    factor=.5;
    hit.data.ordnance.previous={13,16,8};
    Verify(air[26](module.user,&hit,&reply)==YR_B_SET && !reply.actions->vx && !reply.actions->vz,
        "vertical return has no horizontal solution");
    ++shotRegistration;
    Verify(air[26](module.user,&hit,&reply)==YR_B_PASS,"retired identity cannot inherit factor");
    air[29](module.user,&gone,&reply);
    auto normalFind=objects.find;
    objects.find=[](uint32_t kind,int id,YR_ObjectRefV1* out)->int32_t {
        if (kind!=YR_REF_BULLET || id<1) return 0;
        *out={19,shotRegistration,id,kind};return 1;
    };
    hit=impact;hit.type_index=70;shot=born;
    for (int id=1;id<=4096;++id) {
        shot.instance=id;
        air[28](module.user,&shot,&reply);
    }
    hit.instance=4096;
    Verify(air[26](module.user,&hit,&reply)==YR_B_SET && module.save(module.user,blob.data(),module.state_size) &&
        module.validate(module.user,blob.data(),module.state_size),"last eligible slot persists");
    const auto full=word(module.user);
    hit.instance=shot.instance=4097;
    air[28](module.user,&shot,&reply);
    Verify(air[26](module.user,&hit,&reply)==YR_B_PASS && full==word(module.user),"full table refuses without eviction");
    air[29](module.user,&gone,&reply);
    air[28](module.user,&shot,&reply);
    Verify(air[26](module.user,&hit,&reply)==YR_B_SET,"retirement frees exactly one slot");
    module.clear(module.user);
    Verify(!word(module.user),"clear full return table");
    objects.find=normalFind;
}
