// SPDX-License-Identifier: GPL-3.0-or-later
{
    static bool overrideType=true;
    YR_SidebarConfigV2 damageConfig{"",nullptr,[](void*,uint32_t layer,const char* section,
        const char* key,char* buf,uint32_t cap)->int32_t {
        const char* v="";
        if (layer==YR_INI_RULES && !strcmp(section,"CombatDamage")) {
            if (!strcmp(key,"AnimDamage.DealtByInvoker")) v="no";
            if (!strcmp(key,"AnimDamage.ApplyFirepowerMult")) v="yes";
        }
        if (layer==YR_INI_MAP && !strcmp(section,"CombatDamage") && !strcmp(key,"AnimDamage.DealtByInvoker")) v="yes";
        if (layer==YR_INI_ART) {
            if (!strcmp(key,"Damage.ApplyOncePerLoop")) v="yes";
            if (!strcmp(section,"A") && overrideType && !strcmp(key,"Damage.DealtByInvoker")) v="no";
            if (!strcmp(section,"B") && !strcmp(key,"Damage.ApplyFirepowerMult")) v="no";
            if (!strcmp(section,"Bad") && !strcmp(key,"Damage.DealtByInvoker")) v="invalid";
        }
        return std::snprintf(buf,cap,"%s",v);
    },nullptr};
    const PhobosSimulation::AnimDamage::Defaults defaults{{damageConfig,"CombatDamage"}};
    Verify(defaults.read({damageConfig,"A"})==1 && defaults.read({damageConfig,"B"})==5 &&
        defaults.read({damageConfig,"Bad"})==7 && defaults.read({damageConfig,"Bad"},false)==4,
        "F040 map and art precedence, once independent, power only with invoker");
    YR_BEventV1 e{sizeof(e)};
    e.stage=YR_B_ANIM_HIT;e.instance=81;e.type_index=0;e.owner={1,60,19};
    e.target={19,11,12,YR_TECHNO_UNIT};
    YR_BReplyV1 reply{};
    const auto hit=[&](int expected) {
        reply={sizeof(reply)};reply.value=-1;
        Verify(damageHit && damageHit(module.user,&e,&reply)==(expected<0 ? YR_B_PASS : YR_B_SET) &&
            reply.value==expected && !reply.owner.generation,"F040 credit or untouched fallback");
    };
    module.configure(module.user,nullptr,0,-1,nullptr);
    hit(-1);
    module.configure(module.user,&damageConfig,YR_TECHNO_UNIT,0,"T");
    hit(8);
    {
        e.stage=YR_B_ANIM_POLICY;
        Verify(damagePolicy && damagePolicy(module.user,&e,&reply)==YR_B_SET &&
            reply.value==1,"F040 policy before tick");
        e.type_index=1;
        Verify(damagePolicy(module.user,&e,&reply)==YR_B_SET && reply.value==5,"F040 per-type policy");
        e.stage=YR_B_ANIM_HIT;
    }
    e.type_index=1;hit(7);
    e.target.generation=18;hit(15);
    e.target={};hit(15);
    e.owner={};hit(7);
    e.type_index=0;hit(-1);
    e.type_index=2;hit(-1);
    e.type_index=0;--e.struct_size;hit(-1);++e.struct_size;
    module.configure(module.user,nullptr,0,-1,nullptr);
    overrideType=false;
    module.configure(module.user,&damageConfig,YR_TECHNO_UNIT,0,"T");
    hit(7);
    e.stage=YR_B_ANIM_POLICY;
    e.data.anim_policy.flags=YR_B_ANIM_TERRAIN|YR_B_ANIM_REVERSE;
    e.data.anim_policy.delay=INT_MIN;
    Verify(damagePolicy(module.user,&e,&reply)==YR_B_SET && reply.value==7 &&
        !reply.owner.generation,"F040 full policy without fabricated facts");
    --reply.struct_size;
    Verify(damagePolicy(module.user,&e,&reply)==YR_B_PASS,"F040 truncated reply");
    overrideType=true;
}
