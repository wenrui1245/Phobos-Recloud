// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ai_node_repair.h"
#include "ini_keys.h"
#include <string>
#include <vector>

namespace PhobosAI {
struct HouseRepairs {
    std::vector<NodeRepair> slots;
    struct Names {
        std::vector<std::string> keys;
        bool failed{};
        static void __cdecl capture(void* data,const char* key) noexcept {
            auto& names=*static_cast<Names*>(data);
            if (names.failed) return;
            if (!key) {names.failed=true;return;}
            try { names.keys.emplace_back(key); }
            catch (...) { names.failed=true; }
        }
    };
    void clear() noexcept {std::vector<NodeRepair>{}.swap(slots);}
    void bind(const YR_SidebarConfigV2& cfg,const YR_IniKeysV1* source) noexcept {
        clear();
        if (!cfg.read || !source || source->struct_size<sizeof(*source) || !source->keys) return;
        // HouseClass::Read_All assigns HeapID in the order of the map's
        // stored keys. Key spelling is arbitrary. Visit once per bind and
        // read values only AFTER enumeration: no reentry or borrowed text.
        Names names;
        source->keys(cfg.context,YR_INI_MAP,"Houses",Names::capture,&names);
        if (names.failed) return;
        try {
            for (size_t index=0;index<names.keys.size();++index) {
                const auto& key=names.keys[index];
                if (key.empty()) continue;
                char section[20]{}; // HOUSE_NAME_MAX includes the terminator.
                const auto result=YRpp::Ini::Read<sizeof(section)+1>(cfg,"Houses",key.c_str(),
                    YR_INI_MAP,YR_INI_MAP,[&](std::string_view text) {
                        if (text.empty() || text.size()>=sizeof(section)) return false;
                        std::memcpy(section,text.data(),text.size());
                        return true;
                    });
                NodeRepair local{};
                if (result!=YRpp::Ini::Result::Applied ||
                    local.bind(cfg,section)!=YRpp::Ini::Result::Applied) continue;
                if (slots.empty()) slots.resize(names.keys.size());
                slots[index]=local;
            }
        } catch (...) {clear();}
    }
    NodeRepair get(int slot) const noexcept {
        return slot>=0 && size_t(slot)<slots.size() ? slots[slot]:NodeRepair{};
    }
};
}
