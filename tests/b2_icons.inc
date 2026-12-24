// SPDX-License-Identifier: GPL-3.0-or-later
{
    static int reads=0;
    static int last=126;
    const auto savedActor=ops.actor;
    ops.actor=[](const YR_TechnoRefV1*,int slot,YR_BActorV1* v)->int32_t {
        ++reads;
        if (slot!=last) return 0;
        v->weapon=80;v->range=256;return 1;
    };
    stamps=reads=0;art.weapon_slots=127;
    air[25](module.user,&draw,nullptr);
    Verify(reads==127 && stamps==5 && !strcmp(names[1],"aerngp.shp"),"last native weapon slot, sampled once");
    stamps=reads=0;art.weapon_slots=65;last=64;
    air[25](module.user,&draw,nullptr);
    Verify(reads==65 && stamps==5 && !strcmp(names[1],"aerngp.shp"),"sparse slot beyond 64");
    stamps=reads=0;art.weapon_slots=128;
    air[25](module.user,&draw,nullptr);
    Verify(!reads && stamps==4 && !word(module.user),"invalid size affects only range, never simulation");
    art.weapon_slots=1;ops.actor=savedActor;
}
