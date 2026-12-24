// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,nullptr,0,-1,nullptr);
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,50,"Visual");
    YR_BEventV1 draw{sizeof(draw)};
    draw.actor={19,421,109,YR_TECHNO_UNIT};draw.owner={0,4,19};draw.type_index=50;
    draw.instance=109;draw.kind=YR_TECHNO_UNIT;
    YR_BReplyV1 reply{};
    const auto ask=[&](uint32_t stage) {
        draw.stage=stage;reply={sizeof(reply)};
        return visual[stage](module.user,&draw,&reply);
    };
    draw.data.unit_art={sizeof(YR_BUnitArtV1),20,100};
    Verify(ask(YR_B_UNIT_ART)==YR_B_SET,"N124 art before reset");
    draw.data.scene={};draw.data.scene.type_name="T";
    Verify(ask(YR_B_TURRET_IMAGE)==YR_B_SET,"N128 image before reset");
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(ask(YR_B_TURRET_IMAGE)==YR_B_PASS && !reply.shape_file,"N128 no image during failed reload");
    draw.data.unit_art={sizeof(YR_BUnitArtV1),20,100};
    Verify(ask(YR_B_UNIT_ART)==YR_B_PASS,"N124 no stale art after reset");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,50,"Other");
    Verify(ask(YR_B_UNIT_ART)==YR_B_PASS,"N124 recycled type does not inherit resources");
    draw.data.scene={};draw.data.scene.type_name="ALT";
    Verify(ask(YR_B_TURRET_IMAGE)==YR_B_SET && !strcmp(reply.shape_file,"ALTtur.shp"),"N128 after rebind");
}
