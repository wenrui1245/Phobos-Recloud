// SPDX-License-Identifier: GPL-3.0-or-later
{
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,50,"Visual");
    module.configure(module.user,&cfg,YR_TECHNO_AIRCRAFT,51,"JetVisual");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,52,"Loaded");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,53,"BadLoad");
    YR_BEventV1 e{sizeof(e)};e.actor={19,421,109,YR_TECHNO_UNIT};e.type_index=50;
    YR_BReplyV1 v{};
    auto chooseArt=[&](uint32_t stage,int idx=-1) {
        e.stage=stage;v={sizeof(v)};
        auto cb=idx>=0 ? air[idx] : visual[stage];
        Verify(cb!=nullptr,"model event");
        return cb(module.user,&e,&v);
    };
    e.kind=5;
    Verify(chooseArt(YR_B_PIVOT,17)==YR_B_SET && v.dx==1250 && v.vx==4 &&
        v.vy==-7 && v.vz==13,"SHP barrel pivot");
    e.kind=1;Verify(chooseArt(YR_B_PIVOT,17)==YR_B_SET && v.vy==-7,"three axis pivot");
    e.data.picture.frame=9;
    Verify(chooseArt(YR_B_VOXEL,18)==YR_B_SET && v.value==9 && v.vx==1250,"voxel maximum");
    Verify(chooseArt(YR_B_SHP)==YR_B_SET && v.vx==625 && v.value==9,"independent SHP scale");
    auto& view=e.data.picture_view;view.size=sizeof(view);
    view.flags=YR_B_ALTITUDE|YR_B_JET_ART;view.altitude=300;view.cruise=300;
    Verify(chooseArt(YR_B_SHADOW,19)==YR_B_SET && v.vx==625,"flight height scales shadow only");
    view.flags|=YR_B_AIRCRAFT_ART;
    Verify(chooseArt(YR_B_SHADOW,19)==YR_B_SET && v.vx==1250,"F138 native camera supplies the half scale");
    view.altitude=0;
    Verify(chooseArt(YR_B_SHADOW,19)==YR_B_SET && v.vx==2500,"F138 full configured size on landing");
    view.flags=YR_B_ALTITUDE;view.altitude=208;
    Verify(chooseArt(YR_B_SHADOW,19)==YR_B_SET && v.vx==1250,"non-jet clearance");
    view.base.image=2;view.base.palette=1;view.base.maximum=10;
    Verify(chooseArt(YR_B_PART_SHADOW,20)==YR_B_SET && v.dx==1 && v.dy==-1,"turret shadow pose");
    // Use a separate reader so the shared simulation fixture stays unchanged.
    const YR_SidebarConfigV2 pairArt{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* out,uint32_t cap)->int32_t {
        if (layer!=YR_INI_ART || strcmp(section,"Pair") || strcmp(key,"TurretOffset")) return 0;
        return std::snprintf(out,cap,"24,-8");
    },nullptr};
    module.configure(module.user,&pairArt,YR_TECHNO_UNIT,54,"Pair");
    e.type_index=54;
    Verify(chooseArt(YR_B_PIVOT,17)==YR_B_SET && v.value==1 && v.dx==1000 &&
        v.vx==24 && v.vy==-8 && v.vz==0,"D045 ART pair keeps Y and defaults Z");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,54,"ScaledOnly");
    e.type_index=54;
    Verify(chooseArt(YR_B_PART_SHADOW,20)==YR_B_PASS,"scaled body cannot enable turret shadow");
    e.type_index=50;
    e.kind=3;e.instance=5;
    Verify(chooseArt(YR_B_SHADOW_LAYERS)==YR_B_SET && v.count==2 &&
        v.layers[0].frame==-1 && v.layers[1].layer==2 && v.layers[1].frame==4,"shadow layer coalescing");
    e.instance=4;Verify(chooseArt(YR_B_SHADOW_LAYERS)==YR_B_PASS,"actual HVA frame limit");
    const YR_SidebarConfigV2 oneShadow{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* out,uint32_t cap)->int32_t {
        if (layer!=YR_INI_ART || strcmp(key,"ShadowIndex.Frame")) return 0;
        return std::snprintf(out,cap,"%s",!strcmp(section,"Single") ? "2" : "-1");
    },nullptr};
    e.type_index=55;e.data.picture.frame=1;
    module.configure(module.user,&oneShadow,YR_TECHNO_UNIT,55,"Single");
    Verify(chooseArt(YR_B_SHADOW_LAYERS)==YR_B_SET && v.count==1 && v.layers &&
        v.layers[0].layer==1 && v.layers[0].frame==2,"F137 configured frame on actual native layer");
    e.instance=2;
    Verify(chooseArt(YR_B_SHADOW_LAYERS)==YR_B_PASS,"F137 short HVA fallback");
    e.instance=4;e.data.picture.frame=3;
    Verify(chooseArt(YR_B_SHADOW_LAYERS)==YR_B_PASS,"F137 invalid native layer");
    e.data.picture.frame=0;
    module.configure(module.user,&oneShadow,YR_TECHNO_UNIT,55,"Current");
    Verify(chooseArt(YR_B_SHADOW_LAYERS)==YR_B_SET && v.count==1 && v.layers &&
        v.layers[0].layer==0 && v.layers[0].frame==-1,"F137 current pose sentinel");
    e.type_index=50;
    e.kind=YR_TECHNO_UNIT;e.instance=e.actor.id;
    auto& a=e.data.unit_art;a={sizeof(a),20,100};
    Verify(chooseArt(YR_B_UNIT_ART)==YR_B_SET && v.value==1,"vehicle red falls back to yellow");
    e.instance++;
    Verify(chooseArt(YR_B_UNIT_ART)==YR_B_PASS,"N124 wrong instance declines replacement");e.instance--;
    e.owner.generation=18;
    Verify(chooseArt(YR_B_UNIT_ART)==YR_B_PASS,"N124 mixed generation declines replacement");
    e.owner.generation=19;
    --a.struct_size;Verify(chooseArt(YR_B_UNIT_ART)==YR_B_PASS,"N124 short facts");++a.struct_size;
    a.water=1;Verify(chooseArt(YR_B_UNIT_ART)==YR_B_PASS,"water has separate art");
    a.bridge=1;Verify(chooseArt(YR_B_UNIT_ART)==YR_B_SET,"bridge is land");
    e.type_index=51;e.kind=e.actor.kind=YR_TECHNO_AIRCRAFT;
    Verify(chooseArt(YR_B_UNIT_ART)==YR_B_SET && v.value==1,"aircraft red art");
    e.actor.generation=0;Verify(chooseArt(YR_B_UNIT_ART)==YR_B_PASS,"N007 expired actor");e.actor.generation=19;
    a.health=90;Verify(chooseArt(YR_B_UNIT_ART)==YR_B_PASS,"healthy aircraft");
    e.type_index=52;e.kind=e.actor.kind=YR_TECHNO_UNIT;
    a.stored=1.49;Verify(chooseArt(YR_B_UNIT_ART)==YR_B_PASS,"fractional threshold");
    a.stored=1.5;Verify(chooseArt(YR_B_UNIT_ART)==YR_B_SET,"inclusive fractional threshold");
    e.type_index=53;a.stored=3;
    Verify(chooseArt(YR_B_UNIT_ART)==YR_B_PASS,"reject unsorted thresholds");
    e.type_index=52;module.configure(module.user,&cfg,YR_TECHNO_UNIT,52,"BadLoad");
    Verify(chooseArt(YR_B_UNIT_ART)==YR_B_PASS,"failed replacement drops previous image");
}
