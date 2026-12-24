// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the live registered callbacks. Each configure replaces one type.
{
    YR_SidebarConfigV2 transport{"",nullptr,[](void*,uint32_t layer,const char* section,
            const char* key,char* buf,uint32_t cap)->int32_t {
        const char* v="";
        const auto is=[&](const char* k){return !strcmp(key,k);};
        if (!strcmp(section,"General")) {
            if (layer==YR_INI_RULES) {
                if (is("Passengers.SyncOwner") || is("NoQueueUpToEnter")) v="yes";
                if (is("Passengers.SyncOwner.RevertOnExit")) v="no";
                if (is("Survivors.ReplaceTagTo")) v="VehicleThief, Crew";
                if (is("NoQueueUpToEnter.BoardDistance")) v="511";
                if (is("SubterraneanSpeed")) v="12.5";
                if (is("SubterraneanHeight")) v="-300";
                if (is("TunnelSimpleDistTooFar")) v="13";
                if (is("TunnelPathingDistTooFar")) v="14";
            } else if (layer==YR_INI_MAP) {
                if (is("SubterraneanSpeed")) v="7.5";
                if (is("TunnelSimpleDistTooFar")) v="0";
                if (is("TunnelPathingDistTooFar")) v="-1";
            }
        } else if (!strcmp(section,"CombatDamage") && layer==YR_INI_RULES) {
            if (is("DriverKilled.KeptPassengers") || is("DriverKilled.KillPassengers")) v="yes";
            if (is("OpenToppedRangeBonus")) v="4";
            if (is("OpenToppedDamageMultiplier")) v="125%";
        } else if (!strcmp(section,"RIDER")) {
            if (layer==YR_INI_RULES) {
                if (is("Passengers.SyncOwner.RevertOnExit")) v="yes";
                if (is("Survivors.ReplaceTagTo")) v="passengers";
                if (is("DriverKilled.KeptPassengers")) v="no";
                if (is("OpenTransport.FireWhileMoving")) v="no";
                if (is("OpenTopped.ShareTransportTarget")) v="no";
                if (is("OpenTopped.WarpDistance")) v="11";
                if (is("NoQueueUpToEnter.BoardDistance")) v="320";
                if (is("SubterraneanSpeed")) v="42";
                if (is("DigInSpeed")) v="32768";
                if (is("DigStartROT")) v="65";
                if (is("DigOutSpeed")) v="17";
                if (is("DigEndROT")) v="3";
            } else if (layer==YR_INI_MAP) {
                if (is("Survivors.ReplaceTagTo")) v="all,bad";
                if (is("SubterraneanSpeed")) v="-1";
                if (is("SubterraneanHeight")) v="0";
                if (is("DigInSpeed")) v="-5";
            }
        } else if (!strcmp(section,"NOSYNC") && layer==YR_INI_MAP) {
            if (is("Passengers.SyncOwner") || is("NoQueueUpToEnter")) v="no";
            if (is("DriverKilled.KillPassengers") || is("DriverKilled.KeptPassengers")) v="no";
            if (is("Survivors.ReplaceTagTo")) v="none";
            if (is("SubterraneanSpeed")) v="120.75";
            if (is("SubterraneanHeight")) v="-32768";
            if (is("DigStartROT") || is("DigOutSpeed")) v="0";
        } else if (!strcmp(section,"STOPPED") && layer==YR_INI_RULES) {
            if (is("SubterraneanSpeed")) v="0";
            if (is("Survivors.ReplaceTagTo")) v="all";
        }
        return std::snprintf(buf,cap,"%s",v);
    },nullptr};
    auto bindCarrier=[&](const char* section) {
        board=-1;
        survivors=~0u;
        cabin={};
        module.configure(module.user,&transport,YR_TECHNO_UNIT,19,section);
    };
    YR_ParameterV1 request{sizeof(request)};
    request.actor.kind=YR_TECHNO_UNIT;
    request.type=19;
    auto readParameter=[&](unsigned key) {
        request.parameter=key;
        int32_t n=123456;
        return query(module.user,&request,&n) ? n : -99999;
    };
    bindCarrier("GLOBAL");
    Verify(cabin.flags==(YR_CABIN_SYNC_OWNER|YR_CABIN_KEEP_OWNER) &&
        cabin.carrier_cells==4 && cabin.carrier_factor==1.25 && board==511,
        "N073 N081 N094 owner policy preserves native combat defaults");
    Verify(survivors==(YR_DRIVER_KEEP_PASSENGERS|YR_DRIVER_KILL_PASSENGERS|YR_SURVIVOR_DEFAULT),
        "N084 keep and kill both reach host for recipient-specific priority");
    Verify(readParameter(YR_PARAM_TUNNEL_DISTANCE)==0 && readParameter(YR_PARAM_TUNNEL_PATH)==14,
        "X047 zero direct distance and invalid map path fallback");
    Verify(readParameter(YR_PARAM_TUNNEL_BASE)==19,"F134 global map speed uses Speed units");
    bindCarrier("RIDER");
    Verify(cabin.flags==(YR_CABIN_SYNC_OWNER|YR_CABIN_STOP_RIDER|YR_CABIN_NO_SHARE) &&
        readParameter(YR_PARAM_OPEN_WARP_CELLS)==11 && board==320,
        "N073 N081 N094 per-type owner restoration and independent movement flags");
    Verify(survivors==(YR_DRIVER_KILL_PASSENGERS|YR_SURVIVOR_TAG_PASSENGERS),
        "F113 invalid list cannot leak partial bits or replace the rules layer");
    Verify(readParameter(YR_PARAM_TUNNEL_BASE)==19 && readParameter(YR_PARAM_TUNNEL_Z)==-300,
        "F134 negative type restores global, reject non-negative height");
    Verify(readParameter(YR_PARAM_DIG_DOWN_BASE)==32768 && readParameter(YR_PARAM_DIG_UP_BASE)==17 &&
        readParameter(YR_PARAM_DIG_START_TICKS)==0 && readParameter(YR_PARAM_DIG_END_TICKS)==21,
        "X048 vertical base and integer turn duration");
    bindCarrier("NOSYNC");
    Verify(cabin.flags==YR_CABIN_NO_SYNC_OWNER && !survivors && board==-1,
        "N073 N084 F113 N094 explicit type disable and no stale flags");
    Verify(readParameter(YR_PARAM_TUNNEL_BASE)==255 && readParameter(YR_PARAM_TUNNEL_Z)==-32768 &&
        readParameter(YR_PARAM_DIG_START_TICKS)==-99999 && readParameter(YR_PARAM_DIG_UP_BASE)==-99999,
        "F134 X048 clamp, clear and decline native fields");
    bindCarrier("STOPPED");
    Verify(readParameter(YR_PARAM_TUNNEL_BASE)==0 && (survivors&YR_SURVIVOR_TAG_PASSENGERS),
        "F134 zero speed is an override, F113 all includes passengers");
    --request.struct_size;
    Verify(readParameter(YR_PARAM_TUNNEL_BASE)==-99999,"short tunnel input declined");
    ++request.struct_size;
    module.configure(module.user,nullptr,0,-1,nullptr);
    Verify(readParameter(YR_PARAM_TUNNEL_BASE)==-99999,"tunnel parameters reset across scenarios");
}
