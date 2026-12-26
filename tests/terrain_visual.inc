// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_BEventV1 t{sizeof(t)};
    YR_BReplyV1 ans{};
    auto pick=[&](uint32_t stage) {
        t.stage=stage;ans={sizeof(ans)};
        Verify(visual[stage]!=nullptr,"terrain listener");
        return visual[stage](module.user,&t,&ans)==YR_B_SET ? ans.value : -999;
    };
    t.kind=YR_B_GROUND;t.type_index=1;
    t.data.scene.flags=2;
    Verify(pick(YR_B_TERRAIN_CYCLE)==1,"admit animated terrain");
    t.data.scene.flags=1;t.data.scene.frame=20;
    Verify(pick(YR_B_TERRAIN_CYCLE)==3,"producer interval honors explicit length");
    t.type_index=99;
    Verify(pick(YR_B_TERRAIN_CYCLE)==-999,"unknown producer retains native interval");
    t.type_index=1;
    t.data.scene.flags=3;
    Verify(pick(YR_B_TERRAIN_CYCLE)==-999,"ambiguous placement and producer facts pass");
    t.data.scene.flags=0;
    t.data.scene.frame=19;
    Verify(pick(YR_B_TERRAIN_CYCLE)==-999 && pick(YR_B_CRUMBLE)==-999,"unpaired body and shadow");
    t.data.scene.frame=20;
    // Three normal and three damaged frames precede the transition frame.
    Verify(pick(YR_B_TERRAIN_CYCLE)==3 && pick(YR_B_CRUMBLE)==7,"normal, damaged, crumble");
    t.data.scene.frame=12;
    Verify(pick(YR_B_CRUMBLE)==-999,"shadow half cannot crumble");
    t.data.scene.frame=10;
    Verify(pick(YR_B_TERRAIN_CYCLE)==-999,"insufficient SHP frames");
    Verify(pick(YR_B_BREAK_ANIM)==1 && pick(YR_B_BREAK_SOUND)==0 && pick(YR_B_CRUMBLE_SOUND)==0,
        "destroy and crumble asset index zero");
    Verify(pick(YR_B_MINIMAP)==0x0c80ff,"terrain RGB888");
    t.data.picture={};auto& p=t.data.picture;
    p.frame=2;p.health=65;p.maximum=100;p.palette=4;p.image=20;
    t.position.z=2; // Native draw facts: paired body/shadow SHP, not crumbling.
    Verify(pick(YR_B_SPRITE)==5 && ans.count==YR_B_PALETTE_FILE && ans.owner.slot==5 &&
        !strcmp(ans.palette_file,"woods~~~.pal"),"damage threshold and scheme offset");
    t.position.z=1;
    Verify(pick(YR_B_SPRITE)==2,"do not offset crumbling frames twice");
    t.position.z=2;p.health=0;
    Verify(pick(YR_B_SPRITE)==2,"dead terrain uses native frame");
    p.health=65;p.palette=-1;
    Verify(pick(YR_B_SPRITE)==5 && !ans.count,"missing scheme retains damaged frame and native palette");
    p.frame=5;
    Verify(pick(YR_B_SPRITE)==-999,"already damaged frame never shifted twice");
    p.frame=2;p.palette=4;p.health=66;
    Verify(pick(YR_B_SPRITE)==2,"above terrain threshold");
    p.palette=-1;
    Verify(pick(YR_B_SPRITE)==-999,"missing scheme fallback");
    t.kind=0;t.type_index=0;t.original=30;
    Verify(pick(YR_B_OVERLAY)==54,"signed overlay depth");
    Verify(pick(YR_B_SPRITE)==2 && !ans.owner.slot && !strcmp(ans.palette_file,"rock~~~.pal"),"plain overlay palette");
    t.original=4090;
    Verify(pick(YR_B_OVERLAY)==-999,"overlay depth limit");
}
