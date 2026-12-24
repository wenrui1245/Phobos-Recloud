// SPDX-License-Identifier: GPL-3.0-or-later
{
    // Same provider across scenario changes. Missing services or invalid
    // per-map overrides must not leak the previous scene into this one.
    struct Layer {const char* rules;const char* map;} layer{"0,1,0","4,-2"};
    YR_SidebarConfigV2 scene{"",&layer,[](void* data,uint32_t src,const char* section,const char* key,
        char* dest,uint32_t cap)->int32_t {
        const auto& v=*static_cast<const Layer*>(data);
        const char* text=nullptr;
        if (!strcmp(section,"AudioVisual") && !strcmp(key,"VoxelLightSource"))
            text=src==YR_INI_RULES ? v.rules : src==YR_INI_MAP ? v.map : nullptr;
        if (src==YR_INI_ART && !strcmp(section,"TREE") && !strcmp(key,"Palette")) text="../bad";
        return text ? std::snprintf(dest,cap,"%s",text) : 0;
    },nullptr};
    const auto resetScene=[&] {
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&scene,YR_TECHNO_UNIT,19,"T");
    };
    YR_BEventV1 q{sizeof(q)};YR_BReplyV1 a{};
    const auto ask=[&](uint32_t stage,int kind) {
        q.stage=stage;q.kind=kind;a={sizeof(a)};
        return visual[stage](module.user,&q,&a);
    };
    resetScene();
    // Simulation queries. No producer, crumble or destruction state survives.
    q.type_index=1;q.data.scene.frame=20;
    Verify(ask(YR_B_TERRAIN_CYCLE,YR_B_GROUND)==YR_B_PASS &&
        ask(YR_B_CRUMBLE,YR_B_GROUND)==YR_B_PASS && ask(YR_B_BREAK_ANIM,YR_B_GROUND)==YR_B_PASS,
        "terrain simulation rules cleared on rebind");
    const auto digest=word(module.user);
    // Display queries cannot change the synchronized state.
    Verify(ask(YR_B_MINIMAP,YR_B_GROUND)==YR_B_PASS && ask(YR_B_BREAK_SOUND,YR_B_GROUND)==YR_B_PASS &&
        ask(YR_B_CRUMBLE_SOUND,YR_B_GROUND)==YR_B_PASS,"native minimap and sounds after reset");
    q.data.picture={};q.data.picture.frame=1;q.data.picture.palette=3;
    Verify(ask(YR_B_SPRITE,YR_B_GROUND)==YR_B_PASS,"unsafe palette cannot revive previous theatre");
    q.type_index=0;q.original=10;
    Verify(ask(YR_B_OVERLAY,0)==YR_B_PASS && ask(YR_B_ART_LOCAL,2)==YR_B_PASS,"clear overlay depth and art");
    q.data.scene={};q.data.scene.type_name="Blast";q.data.scene.frame=2;q.data.scene.brightness=1;
    Verify(ask(YR_B_LIGHT_STYLE,0)==YR_B_PASS,"warhead fallback after reset");
    Verify(ask(YR_B_ART_LOCAL,5)==YR_B_SET && a.value==1000000,"short vector keeps rules");
    Verify(word(module.user)==digest,"local terrain and light leave simulation digest unchanged");
    layer.map="0,0,0";resetScene();
    Verify(ask(YR_B_ART_LOCAL,5)==YR_B_SET && a.value==1000000,"zero direction keeps rules");
    layer.map="-2, 0, 1";resetScene();
    Verify(ask(YR_B_ART_LOCAL,4)==YR_B_SET && a.value==-1000000 &&
        ask(YR_B_ART_LOCAL,6)==YR_B_SET && a.value==500000,"valid map supersedes rules");
    layer={nullptr,"1,0,0,1"};resetScene();
    Verify(ask(YR_B_ART_LOCAL,3)==YR_B_PASS,"four components restore host lighting");
    q.owner={0,1,19};q.original=0;
    Verify(ask(YR_B_BEACON_KEY,0)==YR_B_PASS,"disabled campaign beacon");
    q.position={1,2,0};
    Verify(ask(YR_B_BEACON_SLOT,0)==YR_B_PASS,"disabled auto remove");
}
