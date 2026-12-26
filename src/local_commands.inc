// SPDX-License-Identifier: GPL-3.0-or-later
void BindLocalType(State& s,const Rules& c,uint64_t key,bool readArt) {
    InputState::Type t;
    t.counted=c.flag("Harvester.Counted",-1);
    const int ignore=c.flag("IgnoredByMouse",0);
    t.mouse[0]=c.flag("IgnoredByMouse.ToSelf",ignore);
    t.mouse[1]=c.flag("IgnoredByMouse.ToAlly",ignore);
    t.mouse[2]=c.flag("IgnoredByMouse.ToEnemy",ignore);
    if (readArt) {
        char image[128]{};
        PhobosVisual::Art art{{c.ini,c.text("Image",image)==Result::Applied ? image : c.section}};
        // ART is a shared input. Bind before any local subscription check.
        s.client.cards.bindGrey(art.r,key);
        const int def=art.number("DefaultVisualCharacter",0,5);
        t.alpha[0]=art.number("DefaultVisualCharacterToSelf",0,5,def);
        t.alpha[1]=art.number("DefaultVisualCharacterToAlly",0,5,def);
        t.alpha[2]=art.number("DefaultVisualCharacterToEnemy",0,5,def);
    } else if (!s.client.cards.grey.empty()) {
        s.client.cards.grey.erase(key);
    }
    if (!s.input.keys && !s.input.pointer && !s.input.visual) return;
    if (t.counted>=0 || t.mouse[0] || t.mouse[1] || t.mouse[2] || t.alpha[0] || t.alpha[1] || t.alpha[2])
        s.input.types.insert_or_assign(key,t);
    else s.input.types.erase(key);
}
int32_t __cdecl LocalCharacter(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->type_index<0) return YR_B_PASS;
    auto& s=*static_cast<State*>(user);
    const bool mouse=e->stage==YR_B_POINTER;
    if (mouse && (e->kind==0 || e->kind==YR_B_GROUND)) {
        const auto& rows=e->kind ? s.ground.types : s.ground.overlays;
        const auto it=rows.find(e->type_index);
        if (it==rows.end() || !it->second.ignore) return YR_B_PASS;
        out->value=0;return YR_B_SET;
    }
    if ((mouse ? e->kind!=6 : e->stage!=YR_B_DEFAULT_VISUAL) || !e->actor.registration ||
        unsigned(e->actor.kind)>YR_TECHNO_BUILDING) return YR_B_PASS;
    const int rel=mouse ? e->data.audience.relation : e->kind;
    if (rel<int(mouse) || rel>2+int(mouse)) return YR_B_PASS;
    const auto it=s.input.types.find(uint64_t(e->type_index)*4+e->actor.kind);
    if (it==s.input.types.end()) return YR_B_PASS;
    if (mouse) {
        if (!it->second.mouse[rel-1]) return YR_B_PASS;
        out->value=0;
    } else {
        if (!it->second.alpha[rel]) return YR_B_PASS;
        out->value=it->second.alpha[rel];
    }
    return YR_B_SET;
}
int32_t __cdecl LocalClick(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || e->stage!=YR_B_CLICK ||
        !out || out->struct_size<sizeof(*out) || !static_cast<State*>(user)->input.click)
        return YR_B_PASS;
    return local.noMove.click(*e,*out);
}
int32_t __cdecl LocalSelection(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept try {
    if (!user || !e || !out || e->struct_size<sizeof(*e) || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_KEY || !e->owner.generation) return YR_B_PASS;
    const auto& k=e->data.input;
    if (!k.key || (k.key&k.modifiers) || k.count>4096 || (k.count && !k.selection)) return YR_B_PASS;
    const auto key=k.key|k.modifiers;
    if (local.inspectorKey && key==local.inspectorKey) {
        local.inspector=!local.inspector;out->value=YR_B_REPLACE;out->count=0;out->selection=nullptr;return YR_B_SET;
    }
    const bool idle=key==local.idle,captured=key==local.captured,one=key==local.one,five=key==local.five;
    const int selections=int(idle)+int(captured)+int(one)+int(five);
    auto& input=static_cast<State*>(user)->input;
    const bool digital=key==local.display.digital;
    const bool damage=key==local.display.damage;
    const bool messages=key==local.subtitles.key;
    if (digital || damage || messages) {
        if (int(digital)+int(damage)+int(messages)!=1 || selections || (input.click && key==local.noMove.key) ||
            local.display.matches(key,input.displayReady)) return YR_B_PASS;
        // Empty REPLACE consumes this local shortcut without touching
        // selection. Never keep input references or write simulation state.
        auto& state=*static_cast<State*>(user);
        if (!state.input.keys || (!messages && !state.marker)) return YR_B_PASS;
        if (messages) {
            if (!state.ui || !state.trailPaint || e->owner.generation!=state.receipts.generation ||
                !state.subtitles.toggle(local.subtitles,state.receipts.generation)) return YR_B_PASS;
        } else if (damage) {
            if (!state.damageReceipt || !state.strikeReady || state.damageLabels.visible.empty() ||
                !state.ops || !state.ops->asset || !state.receipts.watching ||
                state.receipts.generation!=e->owner.generation) return YR_B_PASS;
            state.damageLabels.windows.clear();
            local.damage=!local.damage;
            PhobosClient::notifyDamage(*e,local.damage);
        } else {
            if (!state.markerDetails || state.digits.rows.empty()) return YR_B_PASS;
            local.digital=!local.digital;
        }
        out->value=YR_B_REPLACE;
        out->count=0;
        out->selection=nullptr;
        return YR_B_SET;
    }
    if (input.click && key==local.noMove.key) {
        if (selections || local.display.matches(key,input.displayReady)) return YR_B_PASS;
        local.noMove.guard=!local.noMove.guard;
        *out={sizeof(*out)};
        out->value=YR_B_REPLACE;
        return YR_B_SET;
    }
    if (!selections) return local.display.press(*e,key,input.displayReady,*out);
    if (selections!=1 || local.display.matches(key,input.displayReady)) return YR_B_PASS;
    const auto valid=[&](const YR_TechnoRefV1& ref) {
        return ref.registration && ref.generation==e->owner.generation && unsigned(ref.kind)<=YR_TECHNO_BUILDING;
    };
    auto& chosen=input.chosen;
    chosen.clear();
    YR_BReplyV1 reply{sizeof(reply)};
    if (one || five) {
        if (!k.count) return YR_B_PASS;
        const unsigned n=std::min(k.count,one ? 1u : 5u);
        // Only the first one/five selected entries, in Mix deselection order.
        for (unsigned i=n;i>0;--i) {
            const auto& ref=k.selection[i-1].object;
            if (!valid(ref)) return YR_B_PASS;
            chosen.push_back(ref);
        }
        reply.value=YR_B_REMOVE_SELECTION;
    } else {
        if (e->type_index<int(sizeof(k)) || !k.next_owned || !k.traits || (idle && !k.harvesting))
            return YR_B_PASS;
        if (idle && k.count && !valid(k.selection->object)) return YR_B_PASS;
        const uint64_t first=idle && k.count ? k.selection->object.registration : 0;
        bool after=!first;
        uint64_t cursor=0;
        YR_TechnoRefV1 wrap{};
        // One key-down only. The cursor is the only source of native layer
        // order and instantaneous idle/screen state. Keep one wrap candidate
        // instead of a second pass or maintaining an every-frame index.
        for (;;) {
            YR_BSelectionV1 item{};
            const auto last=cursor;
            const int more=k.next_owned(&cursor,&item);
            if (!more) break;
            if (more!=1 || last==cursor) return YR_B_PASS;
            const auto& ref=item.object;
            if (!valid(ref) || item.type_index<0) continue;
            const bool pivot=first && ref.registration==first;
            // A wrap candidate is already known. Only seek the selection pivot.
            if (idle && !after && wrap.registration) {
                if (pivot) after=true;
                continue;
            }
            const int facts=k.traits(&ref);
            if (facts>=0 && captured && (facts&(YR_B_CONTROLLED|YR_B_PERMANENT|YR_B_ON_SCREEN))==
                (YR_B_CONTROLLED|YR_B_ON_SCREEN)) {
                if (chosen.size()>=4096) return YR_B_PASS;
                chosen.push_back(ref);
            }
            if (facts>=0 && idle) {
                const auto it=input.types.find(uint64_t(item.type_index)*4+ref.kind);
                const int counted=it==input.types.end() ? -1 : it->second.counted;
                if ((counted<0 ? facts&YR_B_DEFAULT_HARVESTER : counted) && k.harvesting(&ref)==0) {
                    if (after) {chosen.push_back(ref);break;}
                    wrap=ref;
                }
            }
            if (pivot) after=true;
        }
        if (idle && chosen.empty() && wrap.registration) chosen.push_back(wrap);
        reply.value=chosen.empty() ? YR_B_SELECTION_MISS : idle ? YR_B_FOCUS_SELECTION : YR_B_SELECT_GROUP;
        if (chosen.empty() && k.localized && k.message) {
            auto msg=k.localized(idle ? "MSG:NothingSelectedOreMiner":"MSG:NothingSelectedCaptured");
            if (!msg) msg=k.localized("MSG:NothingSelected");
            if (msg) {
                unsigned n=0;
                while (n<127 && msg[n]) ++n;
                if (n) k.message(msg,n,90);
            }
        }
    }
    reply.count=uint32_t(chosen.size());
    reply.selection=chosen.empty() ? nullptr : chosen.data();
    *out=reply;return YR_B_SET;
} catch (...) {return YR_B_PASS;}
