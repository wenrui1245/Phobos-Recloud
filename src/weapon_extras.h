// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include <unordered_map>
#include <string>
namespace PhobosSimulation {
struct WeaponExtras {
    struct Weapon {int visibility;bool ignore;};
    uint64_t center{},marker{},ambient{},death{};
    std::unordered_map<int,Weapon> weapons;
    std::unordered_map<int,std::string> ambientWarheads;
    std::unordered_map<uint64_t,unsigned> exceptions;
    int visibility=YR_B_MARK_SELF;
    unsigned suppress{};
    bool centered{},ignore{},ready{},globalDeathDamage{};
    void reset(){ready=false;weapons.clear();ambientWarheads.clear();exceptions.clear();}
};
}
