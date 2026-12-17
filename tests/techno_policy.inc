// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckTechnoPolicy(const PhobosTechnoPolicyV1& api)
{
    Verify(api.struct_size == sizeof(api) && api.semantics == 1 && api.configure_type, "techno policy ABI");
    struct Config { const char* overrideMove; bool wrongSource; } data{"no",false};
    const YR_SidebarConfigV2 cfg{"",&data,
        [](void* ctx, uint32_t source, const char* section, const char* key, char* dst, uint32_t n) -> int32_t {
            auto& config = *static_cast<Config*>(ctx);
            if (source != YR_INI_RULES && source != YR_INI_MAP) config.wrongSource = true;
            const char* option = "";
            if (!strcmp(section,"P4")) {
                if (source == YR_INI_RULES && (!strcmp(key,"NoManualMove") || !strcmp(key,"NoManualEject")))
                    option = "yes";
                if (source == YR_INI_MAP) {
                    if (!strcmp(key,"NoManualMove")) option = config.overrideMove;
                    if (!strcmp(key,"Deploy.NoPassenger")) option = "t";
                    if (!strcmp(key,"Deploy.SkipPassengerUnload")) option = "1";
                    if (!strcmp(key,"NoAutoFire.AI")) option = "Yes";
                }
            }
            return std::snprintf(dst,n,"%s",option);
        },nullptr};
    Verify(api.configure_type(&cfg,YR_TECHNO_UNIT,"P4") == (PH_NO_MANUAL_EJECT | PH_NO_AUTO_FIRE_AI |
        PH_DEPLOY_NO_PASSENGER | PH_DEPLOY_SKIP_PASSENGER_UNLOAD), "rule/map merge and explicit no");
    data.overrideMove = "bad";
    Verify(api.configure_type(&cfg,YR_TECHNO_BUILDING,"P4") == (PH_NO_MANUAL_MOVE | PH_NO_AUTO_FIRE_AI),
        "invalid overlay retains lower layer and vehicle flags stay local");
    Verify(!api.configure_type(&cfg,YR_TECHNO_UNIT,"OTHER") && !api.configure_type(&cfg,4,"P4") &&
        !api.configure_type(nullptr,0,nullptr) && !data.wrongSource, "default off and simulation-only config sources");
}
