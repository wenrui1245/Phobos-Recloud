// SPDX-License-Identifier: GPL-3.0-or-later
namespace Badge {
void Globals(BadgePosition& b,const Rules& c) {
    b.selected=c.flag("DrawInsignia.OnlyOnSelected",0)!=0;
    b.bracket=c.flag("DrawInsignia.UsePixelSelectionBracketDelta",0)!=0;
    const auto position=[&](const char* key,BadgePosition::Offset& p) {
        YRpp::Ini::Read<96>(c.ini,c.section,key,YR_INI_RULES,YR_INI_MAP,[&](auto text) {
            auto i=text.find(',');
            int x{},y{};
            if (i==text.npos || !Text::ParseInt(text.substr(0,i),x) || !Text::ParseInt(text.substr(i+1),y) ||
                x< -4096 || x>4096 || y< -4096 || y>4096) return false;
            p={x,y};return true;
        });
    };
    position("DrawInsignia.AdjustPos.Infantry",b.foot);
    position("DrawInsignia.AdjustPos.Units",b.vehicle);
    position("DrawInsignia.AdjustPos.Buildings",b.building);
    char anchor[32]{};
    if (c.text("DrawInsignia.AdjustPos.BuildingsAnchor",anchor)==Result::Applied) {
        int i=0;
        for (auto name:{"top","lefttop","leftbottom","bottom","rightbottom","righttop"}) {
            ++i;
            if (!_stricmp(name,anchor)) {b.anchor=i;break;}
        }
    }
    b.bound=true;
}
int32_t __cdecl Event(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        !e->actor.generation || !e->actor.registration || e->type_index<0 || unsigned(e->actor.kind)>YR_TECHNO_BUILDING)
        return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    auto& b=s.badgeOptions;
    if (!b.bound) return YR_B_PASS;
    if (e->stage==YR_B_BADGE_POSITION && s.badgePosition) {
        const auto& p=e->data.scene;
        if (b.selected && !(p.flags&3)) {out->value=0;return YR_B_SET;}
        const bool building=e->actor.kind==YR_TECHNO_BUILDING,foot=e->actor.kind==YR_TECHNO_INFANTRY;
        const auto& xy=foot ? b.foot : building ? b.building : b.vehicle;
        const int anchor=building ? b.anchor : 0;
        const int dx=xy.x-(anchor ? 0 : foot ? 5 : 10);
        const int64_t dy=int64_t(xy.y)-(anchor ? 0 : foot ? 2 : 6)+(b.bracket ? p.resource : 0);
        if ((!anchor && !dx && !dy) || dx< -4096 || dx>4096 || dy< -4096 || dy>4096) return YR_B_PASS;
        out->value=1;out->count=anchor;out->dx=dx;out->dy=int(dy);return YR_B_SET;
    }
    return YR_B_PASS;
}
}
