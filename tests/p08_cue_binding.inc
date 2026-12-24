// SPDX-License-Identifier: GPL-3.0-or-later
{
    // Compare all calls including empty and rejected keys, not only the
    // saved state or event mask. The host hashes the entire read stream.
    static std::vector<std::string> calls;
    static bool missing;
    static int enabledReads,typeReads,musicReads;
    static auto originalRead=cfg.read;
    auto binding=cfg;
    binding.read=[](void* p,uint32_t layer,const char* section,const char* key,char* buf,uint32_t cap)->int32_t {
        const bool enable=!strcmp(key,"BattleAdvantage.Enabled");
        if (enable) ++enabledReads;
        if (!strcmp(key,"BattleAdvantage.LostValue")) ++typeReads;
        if (!strcmp(key,"Music.Trumpet")) ++musicReads;
        const int n=missing && enable ? 0:originalRead(p,layer,section,key,buf,cap);
        std::string row=std::to_string(layer)+"|"+section+"|"+key+"|"+std::to_string(n)+"|";
        if (n>0 && uint32_t(n)<cap) row.append(buf,n);
        calls.emplace_back(std::move(row));
        return n;
    };
    auto run=[&](int denied) {
        registrations=0;
        p08DenyLocal=denied;
        Verify(!hooks->connect(state,&registry) && bool(cueHooks[0])==(denied!=YR_B_LOCAL_LOSS) &&
            bool(cueHooks[1])==(denied!=YR_B_LOCAL_LOSS && denied!=YR_B_LOCAL_CUE),
            "N185 exercise actual local subscription outcome");
        Verify(impactHooks[0] && extrasHooks[0] && extrasHooks[2] &&
            bool(impactHooks[1])==(denied!=YR_B_FLASH) && bool(extrasHooks[1])==(denied!=YR_B_BOMB_MARKER),
            "F186 F193 local flash and bomb marker never gate synchronized impact, center or ambient");
        calls.clear();enabledReads=typeReads=musicReads=0;
        module.configure(module.user,nullptr,0,-1,nullptr);
        module.configure(module.user,&binding,YR_TECHNO_UNIT,19,"T");
        module.configure(module.user,&binding,YR_TECHNO_UNIT,20,"SOME");
        Verify(enabledReads==2 && (missing ? !typeReads && !musicReads:typeReads==4 && musicReads>0),
            "N185 read global gate once and bind enabled types and countries");
        module.clear(module.user);
        hooks->disconnect(state);
        Verify(!cueHooks[0] && !cueHooks[1],"N185 peer disconnect clears local slots");
    };
    for (bool absent:{false,true}) {
        missing=absent;
        run(0);
        const auto reference=calls;
        run(YR_B_LOCAL_LOSS);
        Verify(calls==reference,"N185 exact same INI reads without local loss");
        run(YR_B_LOCAL_CUE);
        Verify(calls==reference,"N185 exact same INI reads without local cue");
        run(YR_B_FLASH);
        Verify(calls==reference,"F186 exact same INI reads without local flash");
        run(YR_B_BOMB_MARKER);
        Verify(calls==reference,"F193 exact same INI reads without local marker");
    }
    p08DenyLocal=0;
#include "p08_field_peers.inc"
}
