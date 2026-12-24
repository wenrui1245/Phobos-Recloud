// SPDX-License-Identifier: GPL-3.0-or-later
// Uses the phase-8 TREE producer and A/B art catalog. Keep fixtures local to this type.
{
    YR_BEventV1 seed{sizeof(seed)};
    seed.kind=YR_B_GROUND;seed.stage=YR_B_SOW;seed.type_index=1;
    seed.data.scene.resource=2;
    YR_BReplyV1 result{sizeof(result)};
    const bool planned=sow && sow(module.user,&seed,&result)==YR_B_STOP && result.sow;
    const int oreId=planned ? result.sow->resource : -1; // No pointer survives another call.
    Verify(oreId==1,"P02 F143 resolved producer ore");
    struct Layers {
        const char* ids;
        const char* frames;
        const char* base;
    };
    const auto set=[&](const char* ids,const char* frames,const char* base="8,5") {
        Layers data{ids,frames,base};
        YR_SidebarConfigV2 c{"",&data,[](void* ptr,uint32_t source,const char* section,
                const char* key,char* text,uint32_t size)->int32_t {
            if (std::strcmp(section,"P02Miner")) return 0;
            const auto& row=*static_cast<const Layers*>(ptr);
            const char* value=nullptr;
            if (source==YR_INI_RULES) {
                if (!std::strcmp(key,"OreGathering.Anims")) value="A,B";
                if (!std::strcmp(key,"OreGathering.Tiberiums")) value="1,0";
                if (!std::strcmp(key,"OreGathering.FramesPerDir")) value=row.base;
            } else if (source==YR_INI_MAP) {
                if (!std::strcmp(key,"OreGathering.Tiberiums")) value=row.ids;
                if (!std::strcmp(key,"OreGathering.FramesPerDir")) value=row.frames;
            }
            return value ? std::snprintf(text,size,"%s",value) : 0;
        }};
        module.configure(module.user,&c,YR_TECHNO_UNIT,33,"P02Miner");
    };
    auto scene=art;
    scene.stage=YR_B_AIR_DRAW;scene.type_index=33;scene.tick=39;
    scene.data.scene={};scene.data.scene.facing=4;scene.data.scene.frame=73;
    scene.data.scene.flags=YR_B_AIR_WALK_CLOCK;scene.data.scene.observer=4;
    scene.data.scene.palette=120;
    auto draw=[&](int resource,int kind) {
        scene.data.scene.resource=resource;scene.kind=kind;
        return air[2](module.user,&scene,&result)==YR_B_SET ? result.value : -1;
    };
    set(nullptr,nullptr);
    const int selected=draw(oreId,3);
    Verify(selected==0 && draw(oreId,4)==35,"P02 F100 producer selects A and eight-frame clock");
    YR_BEventV1 visible{sizeof(visible)};
    visible.stage=YR_B_ORE_THRESHOLD;visible.kind=YR_B_ANIMATION;
    visible.type_index=selected;visible.data.scene.resource=25;
    Verify(oreThreshold && oreThreshold(module.user,&visible,&result)==YR_B_SET && result.value==-25,
        "P02 F049 same A ordinal gives signed threshold");
    set("1,4",nullptr);
    Verify(draw(oreId,3)==0 && draw(0,3)==1,"P02 F100 reject out-of-range map ore as one list");
    set(nullptr,"12,0");
    Verify(draw(oreId,4)==35 && draw(0,4)==23,"P02 F100 zero map frame keeps both base slots");
    set(nullptr,"12,268435456");
    Verify(draw(oreId,4)==35 && draw(0,4)==23,"P02 F100 overflowing map frame keeps both base slots");
    set("0,1","12,6");
    Verify(draw(oreId,3)==1 && draw(oreId,4)==25,"P02 F100 valid map lists replace base");
    set(nullptr,nullptr,"8,0");
    Verify(draw(oreId,4)==35 && draw(0,3)==-1,"P02 F100 valid sibling survives bad standalone slot");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,33,"Wrong");
    Verify(draw(oreId,3)==-1,"P02 F100 no stale slot after reset");
}
