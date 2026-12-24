// SPDX-License-Identifier: GPL-3.0-or-later
{
    YR_SidebarConfigV2 motion{"",nullptr,[](void*,uint32_t layer,const char* section,
            const char* key,char* buf,uint32_t cap)->int32_t {
        const char* v="";
        const auto is=[&](const char* k){return !strcmp(key,k);};
        if (layer==YR_INI_RULES) {
            if (!strcmp(section,"General")) {
                if (is("Sinkable")) v="no";
                if (is("SinkSpeed")) v="9";
            } else if (!strcmp(section,"AudioVisual")) {
                if (is("JumpjetTilt")) v="yes";
                if (is("JumpjetTilt.SidewaysRotationFactor")) v="125%";
                if (is("JumpjetTilt.ForwardAccelFactor")) v="0.25";
            } else if (!strcmp(section,"DECK")) {
                if (is("Sinkable.SquidGrab")) v="no";
                if (is("AircraftCarrier")) v="yes";
                if (is("FallingDownDamage")) v="-25%";
                if (is("JumpjetTilt.ForwardSpeedFactor")) v="0";
                if (is("Ambulance")) v="yes";
                if (is("Ambulance.AffectTypes")) v="E1,MissingType";
            } else if (!strcmp(section,"GUN")) {
                if (is("Gunner")) v="yes";
                if (is("WeaponCount")) v="2";
                if (is("WeaponGroupAs1")) v="Artillery";
                if (is("FallingDownDamage")) v="0";
            } else if (!strcmp(section,"UNDO")) {
                if (is("Convert.Undeploy")) v="E1";
            }
        } else if (layer==YR_INI_MAP && !strcmp(section,"DECK")) {
            if (is("SinkSpeed")) v="0";
            if (is("JumpjetTilt.SidewaysSpeedFactor")) v="2.5";
        }
        return std::snprintf(buf,cap,"%s",v);
    },nullptr};
    const int oldBindings=bindings;
    module.configure(module.user,&motion,YR_TECHNO_UNIT,22,"DECK");
    Verify(bindings==oldBindings,"X032 no partial boarding heal for unknown whitelist member");
    Verify(sinkOn==1 && squidOn==0 && sink==9,"F163 carrier priority, invalid map speed and squid damage");
    Verify(motionTilt.struct_size==sizeof(motionTilt) && motionTilt.acceleration==.25f &&
        motionTilt.rotation==1.25f && !motionTilt.speed && motionTilt.turn_speed==2.5f,
        "N129 four independent aircraft tilt factors");
    YR_BEventV1 sample{sizeof(sample),YR_B_FALL_DAMAGE};
    sample.actor.kind=YR_TECHNO_UNIT;
    sample.type_index=22;
    sample.original=81;
    sample.data.fall={"DECK",300,1,0};
    YR_BReplyV1 result{sizeof(result),-1};
    Verify(fall(module.user,&sample,&result)==YR_B_SET && result.value==20,
        "F106 water inherits negative current health fraction");
    module.configure(module.user,&motion,YR_TECHNO_UNIT,22,"GUN");
    Verify(!sinkOn && fall(module.user,&sample,&result)==YR_B_SET && !result.value,
        "F106 zero damage and F163 global sinking disable after type change");
    --sample.struct_size;
    Verify(fall(module.user,&sample,&result)==YR_B_PASS,"F106 reject truncated landing");
    ++sample.struct_size;
    sample.stage=YR_B_UI_OPTION;
    sample.kind=YR_B_UI_TYPE_MATCH;
    sample.data.type_match={"GUN","GUN",0,1};
    Verify(ui(module.user,&sample,&result)==YR_B_SET && !result.value,"F153 named group beats shared default");
    sample.data.type_match.candidate_mode=127;
    Verify(ui(module.user,&sample,&result)==YR_B_PASS,"F153 invalid mode leaves native selection");
    sample.kind=YR_B_UI_PLAN_PATHS;
    Verify(ui(module.user,&sample,&result)==YR_B_PASS,"D151 no player override after reset");
    module.configure(module.user,&motion,YR_TECHNO_INFANTRY,1,"UNDO");
    YR_ParameterV1 request{sizeof(request)};
    request.actor.kind=YR_TECHNO_INFANTRY;
    request.type=1;
    request.parameter=YR_PARAM_UNDEPLOY_TYPE;
    int32_t idx=-1;
    Verify(query(module.user,&request,&idx) && !idx,"D409 explicit undeploy to infantry index zero");
    request.parameter=YR_PARAM_DEPLOY_ALLOWED;
    Verify(!query(module.user,&request,&idx),"D409 undeploy does not grant deployment");
    module.configure(module.user,nullptr,0,-1,nullptr);
    sample.kind=YR_B_UI_TYPE_MATCH;
    sample.data.type_match={"GUN","GUN",0,1};
    Verify(ui(module.user,&sample,&result)==YR_B_PASS,"F153 scenario reset removes prior groups");
}
