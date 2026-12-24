// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/map_parameters.h"
inline void CheckMapParameters(void (*check)(bool,const char*)) {
    using namespace PhobosMap;
    int32_t out = -1;
    check(ScriptTarget(46,0,"LOW",&out) && !out &&
          ScriptTarget(47,7,"High",&out) && out==0x10007 &&
          ScriptTarget(56,9,"hight",&out) && out==0x10009 &&
          ScriptTarget(58,65535,"FaR",&out) && out==0x3ffff,"script symbolic modes and legacy spelling");
    check(ScriptTarget(58,1,nullptr,&out) && out==0x20001 &&
          ScriptTarget(46,2,"near",&out) && out==0x20002 &&
          ScriptTarget(47,3,"unknown",&out) && out==0x20003,"script nearest default");
    check(!ScriptTarget(48,3,"low",&out) && !ScriptTarget(46,-1,nullptr,&out) &&
          !ScriptTarget(47,65536,"high",&out) && !ScriptTarget(56,0,"far",nullptr) &&
          out==0x20003,"script invalid or unresolved leaves destination intact");
    check(CampaignNext(false,true,true,true,true,1)==Next::Native &&
          CampaignNext(true,true,true,false,false,-1)==Next::Regular &&
          CampaignNext(true,true,false,true,true,1)==Next::Regular &&
          CampaignNext(true,false,false,true,true,1)==Next::End,"map selection fallback");
    check(CampaignNext(true,false,true,true,false,0)==Next::Alternate &&
          CampaignNext(true,true,true,false,true,-1)==Next::Alternate &&
          CampaignNext(true,true,true,false,false,1)==Next::Alternate &&
          CampaignNext(true,false,true,false,false,0)==Next::End,"alternate via either scope or positive global slot");
}
