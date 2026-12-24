// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_SidebarConfigV2 layered{"",nullptr,[](void*,uint32_t layer,const char* id,const char* key,
                                               char* dst,uint32_t n)->int32_t {
        const char* value=nullptr;
        if (layer==YR_INI_RULES) {
            if (!strcmp(key,"ShieldType")) value=" Energy ";
            if (!strcmp(key,"Strength")) value="+101";
            if (!strcmp(key,"Respawn")) value="3.99";
            if (!strcmp(key,"SelfHealing")) value="50%";
            if (!strcmp(key,"SelfHealing.Rate")) value="0.015";
            if (!strcmp(key,"AbsorbOverDamage")) value="on";
            if (!strcmp(key,"PassPercent")) value="25%";
        } else if (layer==YR_INI_MAP) {
            if (!strcmp(key,"Strength")) value="101x";
            if (!strcmp(key,"SelfHealing.RestartInCombat")) value="?";
            if (!strcmp(key,"InitialStrength")) value=" +38 ";
            if (!strcmp(key,"PassPercent")) return -1;
            if (!strcmp(key,"SelfHealing.Rate")) value="nan";
            if (!strcmp(key,"ShieldType") && !strcmp(id,"TooLong")) return int32_t(n)-1;
        }
        return value && !strcpy_s(dst,n,value) ? int32_t(strlen(value)) : 0;
    },nullptr};
    YR_ShieldRuleV1 profile{};
    Verify(s->bind(&layered,"Tank",&profile) && profile.maximum==101 && profile.initial==38 &&
        profile.respawn==3 && profile.heal==51 && profile.interval==13 && profile.restart &&
        profile.discard && profile.pass==250,"shield ratio round, point truncation and malformed overrides");
    Verify(s->bind(&layered,"TooLong",&profile) && !strcmp(profile.name,"Energy"),
        "truncated override retains validated base");
    Verify(s->bind(&config,"Tank",&profile) && profile.maximum==120 && profile.heal==8 &&
        !profile.pass && !profile.discard,"shield profile rebind does not retain overrides");

    struct Recovery { const char* amount; const char* overrideValue; } input{"-50%","nan"};
    YR_SidebarConfigV2 signedConfig{"",&input,[](void* context,uint32_t source,const char*,const char* key,
                                                 char* out,uint32_t cap)->int32_t {
        const auto& data=*static_cast<const Recovery*>(context);
        const char* value="";
        if (source==YR_INI_RULES) {
            if (!strcmp(key,"ShieldType")) value="Energy";
            if (!strcmp(key,"Strength")) value="101";
            if (!strcmp(key,"SelfHealing")) value=data.amount;
            if (!strcmp(key,"SelfHealing.Rate")) value="0.01";
            if (!strcmp(key,"Respawn")) value="-25%";
            if (!strcmp(key,"Respawn.Rate")) value="1e308";
            if (!strcmp(key,"SelfHealing.RestartInCombat")) value="no";
        } else if (source==YR_INI_MAP && !strcmp(key,"SelfHealing")) value=data.overrideValue;
        return std::snprintf(out,cap,"%s",value);
    },nullptr};
    Verify(s->bind(&signedConfig,"Tank",&profile) && profile.maximum==101 && profile.initial==101 &&
        profile.heal==0 && !profile.respawn && profile.interval==9 && profile.delay==INT32_MAX && !profile.restart,
        "N005 legacy prefix retains full shield without unsupported decay");
    static_assert(sizeof(PH_ShieldSignedV1)==80);
    const auto* signedTable=static_cast<const PH_ShieldSignedV1*>(
        tables.rules.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldSignedV1)));
    Verify(signedTable && s->struct_size>=sizeof(*signedTable) && signedTable->bind_signed,
        "N005 negotiated signed shield tail");
    auto truncated=tables.rules;
    truncated.P01.bytes=sizeof(PH_ShieldArtV1);
    Verify(truncated.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldArtV1))==s &&
        !truncated.FindService(YR_SHIELD_POLICY_SERVICE,1,sizeof(PH_ShieldSignedV1)),
        "N005 72-byte host can still use original shield prefix");
    auto amount=[&](const char* map) {
        input.overrideValue=map;
        Verify(signedTable->bind_signed(&signedConfig,"Tank",&profile)==1 &&
            profile.initial==101 && profile.interval==9 && !profile.respawn && !profile.restart,
            "N005 single signed bind supplies a complete profile");
        return profile.heal;
    };
    Verify(amount("nan")==-51 && amount("-100%")==-101 && amount("-1.01")==-1 && amount("-3.99")==-3 &&
        amount("-1e308")==-101 && amount("1e308")==101 && amount("0")==0 && amount("50%")==51,
        "N005 signed ratio, fixed points, saturation and validated override");
    input.amount="-1";
    Verify(amount("")==-101 && !profile.respawn && !profile.restart &&
        s->bind(&config,"Tank",&profile) && profile.heal==8 && profile.respawn==60 && profile.restart,
        "N005 negative full step, no negative respawn, then clean positive rebind");
    Verify(!signedTable->bind_signed(nullptr,"Tank",&profile) &&
        !signedTable->bind_signed(&signedConfig,"", &profile) &&
        !signedTable->bind_signed(&signedConfig,"Tank",nullptr) &&
        !signedTable->bind_signed(&config,"Missing",&profile) &&
        !s->begin(nullptr,nullptr) && !signedTable->bind_signed(&signedConfig,"Tank",&profile) &&
        s->begin(&config,values) && signedTable->bind_signed(&config,"Tank",&profile) &&
        profile.heal==8 && profile.respawn==60,"N005 signed callback reset, bad inputs and new scenario");
}
