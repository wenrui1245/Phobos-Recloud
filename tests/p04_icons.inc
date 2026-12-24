// SPDX-License-Identifier: GPL-3.0-or-later
{
    const auto savedLayers=ops.effect_layer;
    const auto savedActor=draw.actor;
    const auto savedSlots=art.weapon_slots;
    art.weapon_slots=0;
    static int calls,mode;
    calls=mode=0;
    ops.effect_layer=[](const YR_TechnoRefV1*,int i,YR_BLayerV1* row)->int32_t {
        ++calls;
        row->count=2;
        if (i<0) {
            if (mode==1) row->struct_size=sizeof(*row)-1;
            return 1;
        }
        if (i==1 && mode==2) return 0;
        static_assert(sizeof(YR_BLayerArmorV1)==208);
        Verify(row->struct_size==sizeof(YR_BLayerArmorV1),"X107 real writable buffer size");
        auto& timing=*reinterpret_cast<YR_BLayerArmorV1*>(row);
        auto& layer=timing.base;
        if (mode<9) row->struct_size=sizeof(layer);
        else if (!i) {
            timing.known=mode==12 ? 0 : mode==13 ? 2 : 1;
            timing.remaining=mode==10 ? 1 : mode==11 ? 5 : mode==14 ? -1 : 0;
            if (mode==15) row->struct_size=sizeof(timing)-1;
        }
        strcpy_s(row->name,i ? "Fade":"Aura");
        layer.state=YR_B_LIVE_LAYER;
        layer.projected_start=0;
        layer.projected_end=100;
        layer.armor=i ? .5 : 2.;
        layer.rof=layer.speed=1.;
        layer.firepower=i ? 1. : 2.;
        if (i==1) {
            if (mode==3) row->struct_size=sizeof(*row);
            if (mode==4) row->count=1;
            if (mode==5) layer.state=YR_B_OFFLINE_LAYER;
            if (mode==6) layer.state=YR_B_RESTART_LAYER;
            if (mode==7) layer.state=YR_B_WAIT_LAYER;
            if (mode==8) layer.state=YR_B_ENDED_LAYER;
        }
        return 1;
    };
    auto paintIcons=[&](int scenario) {
        calls=stamps=0;mode=scenario;
        Verify(air[25](module.user,&draw,nullptr)==YR_B_PASS && !word(module.user),"X107 read-only draw");
        return stamps;
    };
    draw.actor.generation=0;
    Verify(!paintIcons(0) && !calls,"X107 missing session never queries layers");
    draw.actor=savedActor;draw.actor.id=0;
    Verify(!paintIcons(0) && !calls,"X107 missing actor never queries layers");
    draw.actor=savedActor;
    Verify(!paintIcons(1) && calls==1 && !paintIcons(2) && !paintIcons(3) && !paintIcons(4),
        "X107 short count, retired actor, short detail or changed count discards partial frame");
    Verify(paintIcons(0)==2 && calls==3 && !strcmp(names[0],"aefirp.shp") && !strcmp(names[1],"aearmm.shp"),
        "X107 old projection hides only delayed armor, independent of elapsed layer time");
    Verify(paintIcons(5)==1 && paintIcons(6)==1 && paintIcons(7)==1 && paintIcons(8)==1 &&
        !strcmp(names[0],"aefirp.shp") && paintIcons(0)==2 && !strcmp(names[1],"aearmm.shp"),
        "X107 offline, recreating, waiting, ended and live again without stale icons");
    Verify(paintIcons(9)==3 && calls==3 && !strcmp(names[1],"aearmp.shp") &&
        !strcmp(names[2],"aearmm.shp") && paintIcons(11)==2 && paintIcons(10)==2 && paintIcons(9)==3,
        "X107 ready, hit reset, last delayed frame and exact expiry without advancing the timer");
    Verify(paintIcons(12)==2 && paintIcons(13)==2 && paintIcons(14)==2 && paintIcons(15)==2 &&
        !strcmp(names[0],"aefirp.shp") && !strcmp(names[1],"aearmm.shp") && paintIcons(0)==2,
        "X107 unknown, invalid flag, negative or short clock and fallback after full reply");
    ops.effect_layer=savedLayers;art.weapon_slots=savedSlots;stamps=0;
}
