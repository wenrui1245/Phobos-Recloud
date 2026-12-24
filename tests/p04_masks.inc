// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_SidebarConfigV2 masks{"",nullptr,[](void*,uint32_t layer,const char* section,const char* key,char* buf,uint32_t cap)->int32_t {
        const char* v=nullptr;
        if (!strcmp(key,"DefaultDisguise")) {
            if (layer==YR_INI_RULES) v=!strcmp(section,"FootMask") ? "e2" : "T";
            if (layer==YR_INI_MAP) {
                if (!strcmp(section,"ClearMask")) v="<none>";
                else if (!strcmp(section,"WrongKindMask")) v="e2";
                else v="MissingMask";
            }
        } else if (!strcmp(key,"DefaultMirageDisguises")) {
            if (layer==YR_INI_RULES) v=!strcmp(section,"KeepMask") ? "Tree,Rock,Tree" : ",";
            if (layer==YR_INI_MAP) v=!strcmp(section,"KeepMask") ? "None" : " Tree,<none>,Rock,none,Tree ";
        }
        if (!v) return 0;
        const size_t n=strlen(v);
        if (n>=cap) return -1;
        memcpy(buf,v,n+1);return int32_t(n);
    }};
    fixed=-1;
    module.configure(module.user,&masks,YR_TECHNO_INFANTRY,14,"FootMask");
    Verify(fixed==1,"N030 unknown map name keeps valid infantry identity");
    terrainCount=-2;vehicleMask=-2;
    module.configure(module.user,&masks,YR_TECHNO_UNIT,24,"KeepMask");
    Verify(!vehicleMask && !terrainCount,"N127 unknown map name keeps vehicle while None suppresses terrain draw");
    terrainCount=-2;vehicleMask=-2;
    module.configure(module.user,&masks,YR_TECHNO_UNIT,24,"ClearMask");
    Verify(vehicleMask==-1 && terrainCount==3,"X010 clear fixed disguise while preserving duplicate nonblank weights");
    terrainCount=-2;vehicleMask=-2;
    module.configure(module.user,&masks,YR_TECHNO_UNIT,24,"WrongKindMask");
    Verify(vehicleMask==-1 && terrainCount==3,"N127 valid foreign type cannot become a vehicle disguise");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,14,"Wrong");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,24,"NoTrees");
}