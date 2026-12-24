// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,72,"Skater");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,73,"Skater");
    YR_BEventV1 e{sizeof(e)};
    YR_BReplyV1 r{};
    e.actor={19,303,72,YR_TECHNO_INFANTRY};e.owner={0,4,19};
    e.type_index=73;e.original=2;
    const auto send=[&](unsigned stage,int k) {
        e.stage=stage;e.kind=k;r={sizeof(r)};
        return visual[stage] ? visual[stage](module.user,&e,&r) : -100;
    };
    e.data.sequence_rate={0,3,4};
    Verify(send(YR_B_SEQUENCE_RATE,0)==YR_B_SET && r.value==7 && !r.dx,"invalid rate inherits");
    Verify(send(YR_B_SEQUENCE_RATE,9)==YR_B_SET && r.value==2 && r.dx==2,"normalize native");
    Verify(send(YR_B_SEQUENCE_RATE,41)==YR_B_SET && !r.value && r.dx==1,"still final action");
    Verify(send(YR_B_SEQUENCE_RATE,42)==YR_B_PASS,"unknown sequence");
    e.data.sequence_rate.frames=0;
    Verify(send(YR_B_SEQUENCE_RATE,0)==YR_B_PASS,"no sequence frames");
    e.actor.kind=YR_TECHNO_UNIT;e.type_index=72;
    e.data.scene={};e.data.scene.resource=5;e.data.scene.layer=19;
    Verify(send(YR_B_TURRET_FRAME,0)==YR_B_SET && r.value==4,"independent turret clock");
    e.data.scene.resource=0;
    Verify(send(YR_B_TURRET_FRAME,0)==YR_B_PASS,"no motion frames");
    e.data.scene.type_name="TNK";e.data.scene.facing=31;
    Verify(send(YR_B_TURRET_IMAGE,0)==YR_B_SET && !strcmp(r.shape_file,"TNKtur.shp"),"separate turret");
    e.owner.generation=20;
    Verify(send(YR_B_TURRET_IMAGE,0)==YR_B_PASS && !r.shape_file,"N128 mismatched epoch");
    e.owner.generation=19;
    e.data.scene.type_name="12345678901234567890123~";
    Verify(send(YR_B_TURRET_IMAGE,0)==YR_B_SET && strlen(r.shape_file)==31,"N128 maximum native basename");
    e.data.scene.type_name="1234567890123456789012345";
    Verify(send(YR_B_TURRET_IMAGE,0)==YR_B_PASS && !r.shape_file,"N128 no truncated turret");
    e.data.scene.type_name="../BAD";
    Verify(send(YR_B_TURRET_IMAGE,0)==YR_B_PASS,"turret traversal");
    e.data.scene.type_name="TNK";e.data.scene.facing=32;
    Verify(send(YR_B_TURRET_IMAGE,0)==YR_B_PASS,"turret bad facing");
    e.data.scene.facing=0;e.data.scene.type_name="A";
    Verify(send(YR_B_TURRET_IMAGE,0)==YR_B_SET && !strcmp(r.shape_file,"Atur.shp"),"N128 shorter name rebind");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,72,"Other");
    e.data.scene.resource=5;
    Verify(send(YR_B_TURRET_FRAME,0)==YR_B_PASS,"X127 type rebind releases old clock");
}
