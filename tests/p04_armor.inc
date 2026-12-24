// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct ArmorInput { int mode=0;int reads=0; } source;
    YR_SidebarConfigV2 armorConfig{"",&source,[](void* user,uint32_t layer,const char* section,
        const char* key,char* dst,uint32_t bytes)->int32_t {
        auto& in=*static_cast<ArmorInput*>(user);
        ++in.reads;
        const char* v="";
        if (!strcmp(section,"Energy")) {
            if (layer==YR_INI_RULES) {
                if (!strcmp(key,"InheritArmorFromTechno")) v="yes";
                if (!strcmp(key,"InheritArmor.Allowed")) v="TANK,Jeep";
                if (!strcmp(key,"InheritArmor.Disallowed") && in.mode==1) v="tank";
                if (!strcmp(key,"Armor")) v="plate";
                if (!strcmp(key,"InheritArmor.From")) v="SourceA";
                if (!strcmp(key,"Strength")) v="120";
            } else if (layer==YR_INI_MAP) {
                if (!strcmp(key,"InheritArmor.Disallowed")) {
                    if (in.mode<2) return int32_t(bytes)-1;
                    v="jeep";
                }
                if (!strcmp(key,"InheritArmor.Allowed") && in.mode==3) v="<none>";
                if (!strcmp(key,"InheritArmor.From")) {
                    if (in.mode==1) return int32_t(bytes)-1;
                    v=" SourceB ";
                }
            }
        } else if (layer==YR_INI_RULES && !strcmp(key,"ShieldType")) v="Energy";
        return std::snprintf(dst,bytes,"%s",v);
    },nullptr};
    const auto defense=reinterpret_cast<const PhobosShieldRulesV1*>(s)->bind_defense;
    PH_BindDefenseV1 d{};
    Verify(s->begin(&armorConfig,values) && inherit("Energy","DRONE",1)==0 &&
        inherit("Energy","Jeep",1)==1,"X100 truncated deny must not discard valid allow");
    Verify(defense && defense(&armorConfig,"Energy",&d,sizeof(d))==1 && (d.present&32) &&
        !strcmp(d.inherit_from,"SourceB") && d.inherit_armor_from_techno && !strcmp(d.armor,"plate"),
        "X100 explicit source survives independent carrier filter");
    source.mode=1;
    Verify(s->begin(&armorConfig,values) && inherit("Energy","Tank",1)==0 &&
        inherit("Energy","Jeep",1)==1 && inherit("Energy","Drone",1)==0 &&
        defense(&armorConfig,"Energy",&d,sizeof(d))==1 && !strcmp(d.inherit_from,"SourceA"),
        "X100 invalid map values preserve rules source and deny");
    source.mode=2;
    Verify(s->begin(&armorConfig,values) && s->bind(&armorConfig,"Tank",&r) &&
        s->bind(&armorConfig,"Jeep",&r),"X100 bind two carrier types in the same session");
    const int before=source.reads;
    Verify(inherit("energy","TANK",1)==1 && inherit("Energy","jeep",1)==0 &&
        inherit("Energy","tank",1)==1 && inherit("Energy","tank",0)==0 && source.reads==before,
        "X100 change carrier and switch back without re-reading rules");
    source.mode=3;
    Verify(s->begin(&armorConfig,values) && inherit("Energy","Jeep",1)==1 &&
        inherit("Energy","Drone",1)==1,"X100 explicit empty allow bypasses deny");
    Verify(!s->begin(nullptr,nullptr) && inherit("Energy","Tank",1)<0 &&
        s->begin(&config,values) && inherit("Energy","Jeep",1)==0,"X100 reset and original session rebind");
}
