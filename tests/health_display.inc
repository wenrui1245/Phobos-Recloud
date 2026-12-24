// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/health_display.h"
static void CheckHealthDisplay() {
    using namespace PhobosHealth;
    YR_SidebarConfigV2 cfg{"",nullptr,[](void*,uint32_t layer,const char*,const char* key,char* dst,uint32_t n)->int32_t {
        const bool permanent=!strcmp(key,"HealthBar.Permanent");
        if (layer==YR_INI_MAP && !permanent) return 0;
        return std::snprintf(dst,n,"%s",layer==YR_INI_MAP ? "no" : "yes");
    },nullptr};
    const auto policy=read({cfg,"T"});
    Verify(policy.hide && policy.hidePips && !policy.permanent && policy.permanentPips,
           "independent bar switches and map override");
    Fill p{5,25};
    Verify(!fill(1,0,10,p) && !fill(-1,20,10,p) && !fill(1,2,0,p) &&
        p.count==5 && p.translucency==25,"invalid fill does not touch output");
    Verify(fill(24,1000,10,p) && !p.count && !p.translucency &&
        fill(25,1000,10,p) && p.count==1 && p.translucency==75 &&
        fill(50,1000,10,p) && p.count==1 && p.translucency==50 &&
        fill(75,1000,10,p) && p.count==1 && p.translucency==25 &&
        fill(100,1000,10,p) && p.count==1 && !p.translucency,"last health pip opacity");
    Verify(fill(244,1000,1,p) && !p.count && fill(245,1000,1,p) && p.count==1 && p.translucency==75 &&
        fill(495,1000,1,p) && p.translucency==50 && fill(745,1000,1,p) && p.translucency==25 &&
        fill(995,1000,1,p) && !p.translucency,"half-percent opacity boundaries");
    Verify(fill(1,2,17,p) && p.count==9 && p.translucency==50 &&
        fill(1,2,8,p) && p.count==4 && !p.translucency &&
        fill(110,100,24,p) && p.count==24 && !p.translucency,"unit, infantry and overhealth");
}
