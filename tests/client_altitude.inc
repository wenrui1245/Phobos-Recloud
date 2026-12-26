// SPDX-License-Identifier: GPL-3.0-or-later
{
    using Light=PhobosClient::Altitude;
    using Kind=Light::Kind;
    Light light;
    const auto digest=word(module.user);
    int32_t result=-99;
    Verify(light.calculate(Kind::Aircraft,156,104,0,15,1000,result) && result==1022,
        "aircraft fractional levels truncate after multiplication");
    Verify(light.calculate(Kind::Jumpjet,624,104,4,15,1000,result) && result==1060,
        "default jumpjet takes bridge bonus only");
    struct Input {const char* rules;const char* map;const char* jet;} layer{"50%","bad","0.75"};
    YR_SidebarConfigV2 scene{"",&layer,[](void* data,uint32_t src,const char* section,const char* key,
        char* dest,uint32_t cap)->int32_t {
        const auto& v=*static_cast<Input*>(data);
        const char* text=nullptr;
        if (strcmp(section,"AudioVisual")) return 0;
        if (!strcmp(key,"AircraftLevelLightMultiplier"))
            text=src==YR_INI_RULES?v.rules:src==YR_INI_MAP?v.map:nullptr;
        if (!strcmp(key,"JumpjetLevelLightMultiplier") && src==YR_INI_RULES) text=v.jet;
        return text ? std::snprintf(dest,cap,"%s",text) : 0;
    },nullptr};
    light.bind(scene);
    Verify(light.calculate(Kind::Aircraft,156,104,0,-15,1000,result) && result==989,
        "negative level light, malformed map retains rules");
    Verify(light.calculate(Kind::Jumpjet,624,104,4,15,1000,result) && result==1082,
        "bridge 4 levels subtracted before jumpjet weighting");
    Verify(light.calculate(Kind::Jumpjet,312,104,4,15,1000,result) && result==1049,
        "height below deck preserves signed fraction");
    layer.map="0";light.bind(scene);
    Verify(light.calculate(Kind::Aircraft,156,104,0,15,1000,result) && result==1000,"explicit map zero");
    layer={"1e300","nan","-inf"};light.bind(scene);
    Verify(!light.calculate(Kind::Aircraft,156,104,0,15,1000,result) &&
        !light.calculate(Kind::Unknown,156,104,0,15,1000,result) &&
        light.calculate(Kind::Jumpjet,0,104,0,15,1000,result) && result==1000 &&
        !light.calculate(Kind::Jumpjet,-1,104,0,15,1000,result) &&
        !light.calculate(Kind::Jumpjet,100,0,0,15,1000,result) &&
        !light.calculate(Kind::Jumpjet,100,104,3,15,1000,result) &&
        !light.calculate(Kind::Jumpjet,100,104,4,INT_MAX,1000,result) &&
        !light.calculate(Kind::Aircraft,100,104,4,15,1000,result) && result==1000,
        "unknown, missing, invalid bridge and extreme inputs retain native value");
    layer={};light.bind(scene);
    Verify(light.aircraft==1. && light.jumpjet==0. && word(module.user)==digest,
        "empty scene clears modifiers, pure display leaves synchronized state alone");
    YR_BEventV1 native{sizeof(native),YR_B_AIR_DRAW};
    native.kind=2;native.type_index=1;native.instance=71;
    native.actor={19,77,71,YR_TECHNO_AIRCRAFT};native.data.scene.brightness=156;
    native.original=1100;native.data.scene.resource=15;
    YR_BReplyV1 out{sizeof(out)};
    Verify(air[2](module.user,&native,&out)==YR_B_PASS && word(module.user)==digest,
        "legacy AIR_DRAW 2 lacks level and bridge facts: do not rescale a rounded delta");
}
