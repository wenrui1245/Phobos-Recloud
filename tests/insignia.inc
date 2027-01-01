// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(badgeDraw,"local rank badge service");
    YR_SidebarConfigV2 options{"",nullptr,[](void*,uint32_t layer,const char* section,const char* key,
            char* buf,uint32_t cap)->int32_t {
        if (!strcmp(section,"Carrier")) {
            if (!strcmp(key,"Passengers")) return snprintf(buf,cap,"2");
            if (!strcmp(key,"Gunner")) return snprintf(buf,cap,"yes");
            if (!strcmp(key,"InsigniaType.Passengers2")) return snprintf(buf,cap,"Stars");
            if (!strcmp(key,"InsigniaFrame.Weapon2.Elite")) return snprintf(buf,cap,"27");
        }
        if (!strcmp(section,"InsigniaTypes")) {
            if (!strcmp(key,"0")) return snprintf(buf,cap,"%s",layer==YR_INI_MAP ? "Stars":"Old");
            if (!strcmp(key,"1") && layer==YR_INI_MAP) return snprintf(buf,cap,"Safe");
        }
        if (!strcmp(section,"Named") || !strcmp(section,"BadFile") || !strcmp(section,"Gone")) {
            if (!strcmp(key,"InsigniaType")) return snprintf(buf,cap,"%s",
                *section=='N' ? "stars": *section=='B' ? "Safe":"Old");
            if (!strcmp(key,"InsigniaFrame")) return snprintf(buf,cap,"24");
        }
        if (!strcmp(section,"Stars") || !strcmp(section,"Safe")) {
            const char* tag="";
            if (!strcmp(key,"InsigniaFrames")) tag="-1,6,7";
            if (!strcmp(key,"InsigniaFrame.Elite")) tag="11";
            if (!strcmp(key,"Insignia")) tag=!strcmp(section,"Stars") ? "rank":"../unsafe";
            if (!strcmp(key,"Insignia.Veteran") && !strcmp(section,"Stars")) tag="rank.shp";
            if (!strcmp(key,"InsigniaPalette")) tag=!strcmp(section,"Stars") ? "red.pal":"bad.exe";
            if (!strcmp(key,"InsigniaPalette.Elite")) tag="blue.pal";
            return snprintf(buf,cap,"%s",tag);
        }
        if (strcmp(section,"Badge")) return 0;
        const char* v="";
        if (!strcmp(key,"InsigniaFrames")) v=layer==YR_INI_MAP ? "0,5,6":"1,2,3";
        if (!strcmp(key,"InsigniaFrame.Veteran") && layer==YR_INI_RULES) v="18";
        if (!strcmp(key,"InsigniaFrame.Elite") && layer==YR_INI_MAP) v="-1";
        return snprintf(buf,cap,"%s",v);
    },nullptr};
    const auto reset=[&](){module.configure(module.user,nullptr,0,-1,nullptr);};
    reset();
    YR_BEventV1 ev{sizeof(ev)};ev.kind=sizeof(YR_BBadgeInputV1);ev.stage=YR_B_BADGE;
    ev.actor={19,2,6,YR_TECHNO_UNIT};ev.instance=6;ev.owner={0,0,19};ev.type_index=5;
    const auto draw=[&](int rank) {
        ev.data.badge.rank=rank;
        YR_BReplyV1 out{sizeof(out)};
        return badgeDraw(module.user,&ev,&out)==YR_B_SET && out.badge && !*out.badge->image &&
            !*out.badge->palette ? out.value:-1;
    };
    module.configure(module.user,&options,YR_TECHNO_UNIT,5,"Badge");
    Verify(draw(0)==0 && draw(1)==18 && draw(2)==6 && draw(3)==-1,"shorthand versus explicit frame");
    ev.actor.kind=YR_TECHNO_INFANTRY;
    Verify(draw(0)==-1,"separate type indices");
    ev.actor.kind=YR_TECHNO_UNIT;
    ev.owner.generation=10;
    Verify(draw(1)==-1,"stale badge");
    ev.owner.generation=19;
    module.configure(module.user,&options,YR_TECHNO_UNIT,5,"Plain");
    Verify(draw(2)==-1,"rebind without shorthand");
    module.configure(module.user,&options,YR_TECHNO_UNIT,5,"Badge");
    reset();
    module.configure(module.user,&options,YR_TECHNO_UNIT,5,"Named");
    const auto named=[&](int rank,int frame,const char* pal) {
        ev.data.badge.rank=rank;
        YR_BReplyV1 out{sizeof(out)};
        return badgeDraw(module.user,&ev,&out)==YR_B_SET && out.value==frame && out.badge &&
            !strcmp(out.badge->image,"rank.shp") && !strcmp(out.badge->palette,pal);
    };
    Verify(named(0,0,"red.pal") && named(1,6,"red.pal") && named(2,11,"blue.pal"),
        "registered rank overrides direct type with per-rank palette");
    ev.owner={1,2,19};
    ev.kind=offsetof(YR_BBadgeInputV1,view_flags);
    Verify(!named(1,6,"red.pal"),"legacy host cannot authorize non-local insignia");
    ev.kind=sizeof(YR_BBadgeInputV1);
    ev.data.badge.view_flags=YR_B_BADGE_VIEW_FILTERED;
    ev.data.badge.display_kind=YR_TECHNO_UNIT;
    Verify(named(1,6,"red.pal"),"a visible non-local unit uses the registered shape with extension");
    ev.data.badge.view_flags|=YR_B_BADGE_MASKED;
    ev.data.badge.display_kind=YR_TECHNO_INFANTRY;
    Verify(!named(1,6,"red.pal"),"masked actor never inherits a same-index vehicle badge");
    module.configure(module.user,&options,YR_TECHNO_INFANTRY,5,"Named");
    Verify(named(1,6,"red.pal"),"read only the visible disguise style");
    ev.owner={0,0,19};
    ev.data.badge.view_flags=0;
    ev.data.badge.display_kind=YR_TECHNO_UNIT;
    static int usedCalls{};
    usedCalls=0;
    ev.data.badge.occupied=[]()->int32_t{++usedCalls;return 5;};
    Verify(named(2,11,"blue.pal") && !usedCalls,"ordinary rank never reads cargo");
    module.configure(module.user,&options,YR_TECHNO_UNIT,5,"Carrier");
    ev.data.badge.weapon=1;
    Verify(named(2,27,"blue.pal") && usedCalls==1,"size capped to capacity, weapon wins explicit frame");
    ev.data.badge.weapon=0;
    Verify(named(1,6,"red.pal") && usedCalls==2,"one-based weapon absent, passenger wins");
    ev.data.badge.view_flags=YR_B_BADGE_VIEW_FILTERED|YR_B_BADGE_MASKED;
    Verify(!named(1,6,"red.pal") && usedCalls==2,"hidden cargo cannot select the visible badge");
    ev.data.badge.view_flags=0;
    ev.kind=offsetof(YR_BBadgeInputV1,view_flags);
    Verify(named(1,6,"red.pal") && usedCalls==3,"legacy V1 occupancy prefix remains usable");
    ev.kind=offsetof(YR_BBadgeInputV1,occupied);
    Verify(draw(1)==-1 && usedCalls==3,"short badge never calls occupied");
    ev.kind=sizeof(YR_BBadgeInputV1);
    module.configure(module.user,&options,YR_TECHNO_UNIT,5,"Gone");
    Verify(draw(2)==24,"replaced registry entry no longer overrides direct type");
    module.configure(module.user,&options,YR_TECHNO_UNIT,5,"BadFile");
    Verify(draw(1)==6,"invalid filenames never cross the interface");
    ev.data.badge.view_flags=YR_B_BADGE_VIEW_FILTERED;
    const auto stock=[&](int rank,unsigned mode,int frame) {
        ev.data.badge.rank=rank;
        YR_BReplyV1 out{sizeof(out)};
        return badgeDraw(module.user,&ev,&out)==YR_B_SET && out.badge && !out.badge->image[0] &&
            out.count==mode && out.value==frame;
    };
    Verify(stock(1,YR_B_BADGE_USE_PIPS,6) && stock(0,YR_B_BADGE_HIDE,0),
        "a named badge without a shape uses stock pips and suppresses direct rookie art");
    reset();
    Verify(draw(1)==-1 && !word(module.user),"clear cached badge");
}
