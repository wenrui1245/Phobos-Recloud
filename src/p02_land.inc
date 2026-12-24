// SPDX-License-Identifier: GPL-3.0-or-later
// SDK 6.0.33 supplies the native resolver. For a missing callback, keep
// the 6.0.32 published name mapping. A rejection is never overridden.
// Unknown values leave the complete group with the two-layer host parser.
int DeploymentLandIndex(const char* name) noexcept
{
    switch (static_cast<unsigned char>(*name) | 32u) {
    case 'c': if (!_stricmp(name,"clear")) return 0; break;
    case 'r':
        if (!_stricmp(name,"road")) return 1;
        if (!_stricmp(name,"rock")) return 3;
        if (!_stricmp(name,"rough")) return 7;
        if (!_stricmp(name,"railroad")) return 9;
        break;
    case 'w':
        if (!_stricmp(name,"water")) return 2;
        if (!_stricmp(name,"wall")) return 4;
        if (!_stricmp(name,"weeds")) return 11;
        break;
    case 't':
        if (!_stricmp(name,"tiberium")) return 5;
        if (!_stricmp(name,"tunnel")) return 10;
        break;
    case 'b': if (!_stricmp(name,"beach")) return 6; break;
    case 'i': if (!_stricmp(name,"ice")) return 8; break;
    }
    return -1;
}
bool BindDeploymentLand(const YR_BindSourceV1& src,const char* id,PH_TypePlanV1& out) noexcept
{
    constexpr auto key="IsSimpleDeployer.DisallowedLandTypes";
    const int supplied=src.number(src.context,YR_RULE_VALUE,id,key,YR_PRESENT,0);
    if (!supplied) return true; // Preserve native locomotor/bridge defaults.
    if (supplied!=1 || !src.text) return false;
    char list[512]{};
    if (src.text(src.context,YR_RULE_VALUE,id,key,list,sizeof(list))!=1 ||
        !*list || list[sizeof(list)-1] || std::strlen(list)>=sizeof(list)-1) return false;
    uint32_t mask=0;
    if (_stricmp(list,"none") && _stricmp(list,"<none>")) {
        // Only this type's effective list, once at bind time. The host
        // treats commas, spaces and tabs as interchangeable separators.
        char* next=nullptr;
        constexpr auto sep=", \t";
        auto* token=strtok_s(list,sep,&next);
        if (!token) return false;
        do {
            const int index=src.resolve ? src.resolve(YR_LAND_ID,token) : DeploymentLandIndex(token);
            if (unsigned(index)>=12) return false;
            mask|=1u<<index;
        } while ((token=strtok_s(nullptr,sep,&next))!=nullptr);
    }
    out.custom_land=1;
    out.blocked_land=mask;
    return true;
}
