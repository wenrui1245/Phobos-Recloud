// SPDX-License-Identifier: GPL-3.0-or-later
{
    #include "client_altitude.inc"
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,81,"Paint");
    YR_BEventV1 e{sizeof(e)};YR_BReplyV1 r{};
    const auto send=[&](unsigned stage,int k) {
        e.stage=stage;e.kind=k;r={sizeof(r)};
        return visual[stage] ? visual[stage](module.user,&e,&r) : -100;
    };
    Verify(send(YR_B_ART_LOCAL,3)==YR_B_SET && r.value==1 &&
        send(YR_B_ART_LOCAL,4)==YR_B_SET && r.value==250000 &&
        send(YR_B_ART_LOCAL,5)==YR_B_SET && r.value==-1000000 &&
        send(YR_B_ART_LOCAL,6)==YR_B_SET && !r.value,"voxel direction");
    e.type_index=0;
    Verify(send(YR_B_ART_LOCAL,2)==YR_B_SET && !strcmp(r.palette_file,"rock~~~.pal"),"overlay disguise palette");
    e.type_index=1;
    Verify(send(YR_B_ART_LOCAL,1)==YR_B_PASS,"missing remap scheme");
    e.actor={19,404,81,YR_TECHNO_UNIT};e.type_index=81;
    e.data.tint={0xff0000,0,255,-1,YR_B_IRON|YR_B_BERSERK};
    Verify(send(YR_B_TINT,0)==YR_B_SET && r.value==0xf81f,"combined RGB565");
    e.data.tint.flags|=YR_B_AIRSTRIKE;
    Verify(send(YR_B_TINT,0)==YR_B_PASS,"missing effect palette");
    e.data.tint={0x400000,0x002000,0x000010,0x008000,15};
    Verify(send(YR_B_TINT,0)==YR_B_SET && r.value==0x4502,"four effect colors use all RGB565 channels");
    e.data.tint.flags=16;
    Verify(send(YR_B_TINT,0)==YR_B_PASS,"unknown tint flag retains native color");
    e.original=31;e.data.color={};auto& view=e.data.color;view.effects.flags=YR_B_IRON;
    Verify(send(YR_B_COLORIZE,YR_B_COLOR_TURRET)==YR_B_SET && r.value==0xfc1f && r.dx==375,"turret composite");
    view.owner_slot=2;view.effects.flags=YR_B_FORCE;
    Verify(send(YR_B_COLORIZE,YR_B_COLOR_SHP)==YR_B_SET && r.value==31 && r.dx==-500,"enemy cannot see team tint");
    view.effects.flags=0;view.allied=1;view.observer=1;
    Verify(send(YR_B_COLORIZE,YR_B_COLOR_VOXEL)==YR_B_PASS,"no implicit observer grant");
    view.observer=0;
    Verify(send(YR_B_COLORIZE,YR_B_COLOR_VOXEL)==YR_B_SET && r.dx==125,"allied view");
    e.data.scene={};e.data.scene.type_name="BLAST";e.data.scene.frame=1;e.data.scene.brightness=1;
    Verify(send(YR_B_LIGHT_STYLE,0)==YR_B_SET && !r.value,"combat minimum detail");
    e.data.scene.flags=2;
    Verify(send(YR_B_LIGHT_STYLE,0)==YR_B_SET && r.value==2 && r.vx==.75,"colored bypass and black visual probability");
    e.data.scene.flags=0;e.data.scene.frame=2;e.data.scene.brightness=0;
    Verify(send(YR_B_LIGHT_STYLE,0)==YR_B_SET && !r.value && r.vx==0,"FPS gate takes no sample");
    e.data.scene.brightness=1;
    Verify(send(YR_B_LIGHT_STYLE,0)==YR_B_SET && r.value==2 && r.vx==.75,"detail threshold inclusive");
    e.data.scene.brightness=2;
    Verify(send(YR_B_LIGHT_STYLE,0)==YR_B_PASS,"invalid FPS fact retains host gate");
    e.data.scene.brightness=1;
    e.data.scene.type_name="Missing";
    Verify(send(YR_B_LIGHT_STYLE,0)==YR_B_PASS,"unknown light uses native");
}
