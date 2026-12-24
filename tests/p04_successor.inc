// SPDX-License-Identifier: GPL-3.0-or-later
{
    struct Chain {const char* duration; const char* mask; int masks;};
    Chain chain{"-7","discard,expire",0};
    YR_SidebarConfigV2 options{"",&chain,[](void* user,uint32_t source,const char* section,
                                             const char* key,char* out,uint32_t cap)->int32_t {
        auto& c=*static_cast<Chain*>(user);
        const char* value="";
        if (source==YR_INI_RULES && !strcmp(section,"AttachEffectTypes")) value="Retry";
        if (source==YR_INI_RULES && !strcmp(section,"Retry")) {
            if (!strcmp(key,"Cumulative")) value="yes";
            if (!strcmp(key,"ActiveAnim.Cumulative") || !strcmp(key,"ExpireAnim")) value="LAND";
            if (!strcmp(key,"ExpireAnim.TriggerOn")) value="death";
            if (!strcmp(key,"NextAttachEffect")) value="retry";
            if (!strcmp(key,"NextAttachEffect.TriggerOn")) {value=c.mask;++c.masks;}
            if (!strcmp(key,"NextAttachEffect.DurationOverride")) value=c.duration;
        }
        if (source==YR_INI_ART && !strcmp(section,"LAND") && !strcmp(key,"DetachOnCloak")) value="off";
        return std::snprintf(out,cap,"%s",value);
    },nullptr};
    const auto saved=change;
    const auto priorLayer=layer;
    attach->begin(&options,aeHas,aeKeys);
    strcpy_s(layer.name,"Retry");
    change.data.change.last=0;change.data.change.cloaked=1;layer.count=2;
    Verify(transition(YR_B_ACTIVATE_LAYER)==YR_B_SET && reply.dx==13 && !reply.next_layer,
        "X084 explicit stack animation remains available on cloak");
    change.data.change.last=1;
    Verify(transition(YR_B_EXPIRE_LAYER)==YR_B_PASS,"X085 inconsistent last count");
    layer.count=0;
    Verify(transition(YR_B_DISCARD_LAYER)==YR_B_SET && !reply.dx && reply.dy==-1 &&
        !strcmp(reply.next_layer,"Retry") && chain.masks==1,
        "X085 one deferred self-successor, indefinite negative override and one mask read");
    ++change.instance;
    Verify(transition(YR_B_EXPIRE_LAYER)==YR_B_PASS,"X085 stale recipient ID");
    --change.instance;change.actor={};
    Verify(transition(YR_B_EXPIRE_LAYER)==YR_B_PASS && transition(YR_B_DEATH_LAYER)==YR_B_SET &&
        reply.dx==13 && !reply.next_layer,"X084 dead recipient keeps only the unbound animation");
    change=saved;
    chain.duration="2147483648";chain.mask="";
    attach->begin(&options,aeHas,aeKeys);
    Verify(transition(YR_B_DISCARD_LAYER)==YR_B_PASS && transition(YR_B_EXPIRE_LAYER)==YR_B_SET &&
        !reply.dy && reply.next_layer,"X085 missing mask and invalid duration use rule defaults");
    chain.mask="none";
    attach->begin(&options,aeHas,aeKeys);
    Verify(transition(YR_B_EXPIRE_LAYER)==YR_B_PASS,"X085 explicit none disables default expiry");
    attach->reset();layer=priorLayer;change=saved;
}
