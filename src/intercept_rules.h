// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <unordered_map>
#include <cstdint>
#include <string>
namespace PhobosSimulation {
struct InterceptRules {
    struct Source {
        int erase=-1;
        bool keep{},replace{},cumulative{};
        std::string weapon;
    };
    struct Incoming { bool erase{},armored{};std::string weapon; };
    uint64_t contact{};
    std::unordered_map<uint64_t,Source> units;
    std::unordered_map<int,Incoming> incoming;
    void reset(){units.clear();incoming.clear();}
};
}
