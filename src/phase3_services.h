// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_plans.h"
#include "phase3_rules_api.h"
extern "C" {
const YR_ProjectileRulesV1* PhobosProjectileRulesAPI(void);
const YR_SuperRulesV1* PhobosSuperRulesAPI(void);
const YR_WorldRulesV1* PhobosWorldRulesAPI(void);
const YR_TeamPlansV1* PhobosAIRoutesAPI(void);
const YR_AIPlanningV1* PhobosAIPlanningAPI(void);
const YR_ArtRulesV1* PhobosArtRulesAPI(void);
}
