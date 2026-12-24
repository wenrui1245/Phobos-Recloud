# Phobos 编号和服务核对表

[返回逐项清单](PORTING-CHECKLIST.md) · [说明与配置](README.md) · [双向联动](TELESCOPE.md)

## 扩展发布表

从 Release DLL 的公开入口实际收集到 43 个服务 ID，均为 ABI 1。[sidebar.cpp](src/sidebar.cpp) 直接发布 42 个，另由 [cinema.h](src/cinema.h) 发布字幕路由。表长以本次 x64 注册所报的字节数为准，消费者只检查所需前缀。这里列的是可发布的接口，实际启用取决于配置、对局模式和协作者。P00 通过 [标准入口与版本协商](sdk/extension.h)、[宿主装载](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/extension_host.cpp)及[独立测试](tests/standalone.cpp)验证。P04 另见[类型策略](src/techno_policy.cpp)、[存读与校验](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/techno_policy.cpp)及[策略测试](tests/techno_policy.inc)。

| 服务及发布位置 | 字节 | 清单示例 | 相关宿主代码 |
|---|---:|---|---|
| [`yr.text_action`](src/cinema.h#L20) | 24 | [X131](PORTING-CHECKLIST.md#p03) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/src/taction.cpp#L959) |
| [`Phobos.AirportExit`](src/sidebar.cpp) | 32 | [X027](PORTING-CHECKLIST.md#p06)、[X034](PORTING-CHECKLIST.md#p06) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/airport_exit.cpp) |
| [`Phobos.SelectedDisplay`](src/sidebar.cpp) | 56 | [X103](PORTING-CHECKLIST.md#p03)、[X130](PORTING-CHECKLIST.md#p03) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/selected_display.cpp) |
| [`yr.display.factory_bars`](src/sidebar.cpp) | 24 | [X128](PORTING-CHECKLIST.md#p06)、[X171](PORTING-CHECKLIST.md#p06) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/factory_overlay.cpp) |
| [`Phobos.SWSidebar`](src/sidebar.cpp) | 32 | [U032](PORTING-CHECKLIST.md#p03)、[U053](PORTING-CHECKLIST.md#p03) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/sw_sidebar.cpp) |
| [`Phobos.Tooltips`](src/sidebar.cpp) | 48 | [U011](PORTING-CHECKLIST.md#p03)、[U048](PORTING-CHECKLIST.md#p03)、[U057](PORTING-CHECKLIST.md#p03) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/tooltip_ui.cpp) |
| [`Phobos.CameoOrder`](src/sidebar.cpp) | 40 | [U045](PORTING-CHECKLIST.md#p03)、[X105](PORTING-CHECKLIST.md#p03) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/cameo_order.cpp) |
| [`Phobos.MapVariables`](src/sidebar.cpp) | 32 | [A045](PORTING-CHECKLIST.md#p05)、[A053](PORTING-CHECKLIST.md#p05)、[A071](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/map_rules.cpp) |
| [`Phobos.TeamLoad`](src/sidebar.cpp) | 16 | [A024](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/team_load.cpp) |
| [`Phobos.TeamChrono`](src/sidebar.cpp) | 16 | [A025](PORTING-CHECKLIST.md#p05)、[A085](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/team_chrono.cpp) |
| [`Phobos.TeamRepair`](src/sidebar.cpp) | 16 | [A026](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/team_repair.cpp) |
| [`Phobos.AIConditions`](src/sidebar.cpp) | 32 | [X147](PORTING-CHECKLIST.md#p05)、[A006](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/ai_conditions.cpp) |
| [`Phobos.TeamRaid`](src/sidebar.cpp) | 24 | [A049](PORTING-CHECKLIST.md#p05)、[X155](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/team_raid.cpp) |
| [`Phobos.TeamCombat`](src/sidebar.cpp) | 24 | [A018](PORTING-CHECKLIST.md#p05)、[A019](PORTING-CHECKLIST.md#p05)、[A028](PORTING-CHECKLIST.md#p05)、[A032](PORTING-CHECKLIST.md#p05)、[A036](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/team_combat.cpp) |
| [`Phobos.TeamFlow`](src/sidebar.cpp) | 16 | [A033](PORTING-CHECKLIST.md#p05)、[A038](PORTING-CHECKLIST.md#p05)、[A043](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/team_flow.cpp) |
| [`Phobos.TeamOrders`](src/sidebar.cpp) | 16 | [A021](PORTING-CHECKLIST.md#p05)、[A022](PORTING-CHECKLIST.md#p05)、[A023](PORTING-CHECKLIST.md#p05)、[A087](PORTING-CHECKLIST.md#p05)（仅复用服务可用性检查） | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/team_orders.cpp) |
| [`Phobos.BuildLimits`](src/sidebar.cpp) | 16 | [N076](PORTING-CHECKLIST.md#p06) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/build_limits.cpp) |
| [`Phobos.Banner`](src/sidebar.cpp) | 40 | [A070](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/banners.cpp) |
| [`Phobos.DropCrate`](src/sidebar.cpp) | 32 | [N088](PORTING-CHECKLIST.md#p05)、[A063](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/drop_crate.cpp) |
| [`Phobos.Mission`](src/sidebar.cpp) | 32 | [A052](PORTING-CHECKLIST.md#p05)、[A062](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/mission_actions.cpp) |
| [`Phobos.HouseActions`](src/sidebar.cpp) | 24 | [A064](PORTING-CHECKLIST.md#p05)、[A068](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/house_actions.cpp) |
| [`Phobos.MapStrike`](src/sidebar.cpp) | 16 | [A057](PORTING-CHECKLIST.md#p05)、[A058](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/map_strike.cpp) |
| [`Phobos.MapEvents`](src/sidebar.cpp) | 16 | [A075](PORTING-CHECKLIST.md#p05)、[A076](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/map_events.cpp) |
| [`Phobos.MapActions`](src/sidebar.cpp) | 24 | [A059](PORTING-CHECKLIST.md#p05)、[A060](PORTING-CHECKLIST.md#p05)、[A061](PORTING-CHECKLIST.md#p05)、[A069](PORTING-CHECKLIST.md#p05) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/map_actions.cpp) |
| [`Phobos.TechnoPolicy`](src/sidebar.cpp) | 272 | [N102](PORTING-CHECKLIST.md#p04)、[N021](PORTING-CHECKLIST.md#p08)、[F062](PORTING-CHECKLIST.md#p08)、[N090](PORTING-CHECKLIST.md#p08)、[N074](PORTING-CHECKLIST.md#p08) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/techno_policy.cpp) |
| [`yr.production.queue`](src/sidebar.cpp) | 16 | [U044](PORTING-CHECKLIST.md#p06) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/rules_session.cpp) |
| [`Phobos.ExtendedBuildingPlacing`](src/sidebar.cpp) | 40 | [X044](PORTING-CHECKLIST.md#p06)、[N016](PORTING-CHECKLIST.md#p06)、[N024](PORTING-CHECKLIST.md#p06) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/placing.cpp) |
| [`Phobos.Adjacency`](src/sidebar.cpp) | 16 | [N014](PORTING-CHECKLIST.md#p06)、[F139](PORTING-CHECKLIST.md#p06) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/rules_session.cpp) |
| [`yr.construction.providers`](src/sidebar.cpp) | 40 | [X041](PORTING-CHECKLIST.md#p06)、[N014](PORTING-CHECKLIST.md#p06) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/rules_session.cpp) |
| [`yr.construction.extra_providers`](src/sidebar.cpp) | 48 | [F139](PORTING-CHECKLIST.md#p06) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/rules_session.cpp) |
| [`Phobos.HUD`](src/sidebar.cpp) | 40 | [X129](PORTING-CHECKLIST.md#p03)、[X131](PORTING-CHECKLIST.md#p03) | [宿主](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/game/extensions/yard_ui.cpp) |
| [`phobos.attach_effect`](src/sidebar.cpp) | 80 | [实现](src/attach_effect.cpp) | SDK 6.0.22 |
| [`phobos.interceptor`](src/sidebar.cpp) | 32 | [实现](src/attach_effect.cpp) | SDK 6.0.22 |
| [`yr.ai.planning`](src/sidebar.cpp) | 40 | [实现](src/phase3_rules.cpp) | SDK 6.0.22 |
| [`yr.art.rules`](src/sidebar.cpp) | 56 | [实现](src/phase3_rules.cpp) | SDK 6.0.22 |
| [`yr.directional.armor`](src/sidebar.cpp) | 48 | [实现](src/directional_armor.cpp) | SDK 6.0.22 |
| [`yr.input.group_order`](src/sidebar.cpp) | 16 | [实现](src/sidebar.cpp) | SDK 6.0.22 |
| [`yr.power.enhancer`](src/sidebar.cpp) | 40 | [实现](src/power_enhancer.cpp) | SDK 6.0.22 |
| [`yr.projectile.rules`](src/sidebar.cpp) | 24 | [实现](src/phase3_rules.cpp) | SDK 6.0.22 |
| [`yr.shield.policy`](src/sidebar.cpp) | 64 | [实现](src/shield_policy.cpp) | SDK 6.0.22 |
| [`yr.super.rules`](src/sidebar.cpp) | 40 | [实现](src/phase3_rules.cpp) | SDK 6.0.22 |
| [`yr.unit.override`](src/sidebar.cpp) | 24 | [实现](src/unit_plans.cpp) | SDK 6.0.22 |
| [`yr.world.rules`](src/sidebar.cpp) | 32 | [实现](src/phase3_rules.cpp) | SDK 6.0.22 |

按默认 Release 选项调用 [生命周期测试](tests/service_lifetime.cpp) 读取发布表。yr.unit.override 只参与离线的多格、驾驶、飞行、甲板、附件与别名决定。yr.unit.policy 属于其他提供方。

## 脚本、动作和事件

从原工程三个枚举的显式整数项逐个取号，按类别和编号配对。188 个编号里，有 185 个能定位到 x64 分派路径。该数字包含有边界限制的实现，只统计入口。未逐号进行整局行为验收。

- **脚本 24** 在 [TMission_PLAY_SPEECH](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/src/team.cpp) 中按 EVA 索引请求播放，用条目自身的类型和优先级。索引无效或没有音频时仍推进。**事件 600** 已接护盾归零通知，**事件 606** 仍缺附加效果通知。动作 600 已处理死亡掉箱，动作 606 已处理仇恨。
- 万花镜保留 20000、20001，未计入 Phobos 枚举。旧突袭 10105、10106 应显式迁移到 20002、20003。当前 10105 只作路径点维修。
- 目标掩码、等级、条件子型和变量运算数不另算脚本号。下表的“有限制”与主表的部分接入对应。变量操作沿用 32 位值语义，需验证缺值、除零、位移越界、读档和回放。


### 小队脚本（125）

[原枚举](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h) · [宿主分派](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/src/team.cpp)

| 编号 | 原枚举 | 含义 | 清单 | x64 入口 |
|---:|---|---|---|---|
| [24](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L11) | `PlaySpeech` | 脚本 24 播报语音 | [A087](PORTING-CHECKLIST.md#p05) | 主流程已接入 |
| [10000](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L15) | `RepeatAttackCloser` | 近·类别反复 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10001](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L16) | `SingleAttackCloser` | 近·类别单次 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10002](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L17) | `RepeatAttackTypeCloser` | 近·清单反复 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10003](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L18) | `SingleAttackTypeCloser` | 近·清单单次 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10004](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L19) | `RandomAttackTypeCloser` | 近·随机类型反复 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10005](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L20) | `RepeatAttackFarther` | 远·类别反复 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10006](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L21) | `SingleAttackFarther` | 远·类别单次 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10007](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L22) | `RepeatAttackTypeFarther` | 远·清单反复 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10008](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L23) | `SingleAttackTypeFarther` | 远·清单单次 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10009](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L24) | `RandomAttackTypeFarther` | 远·随机类型反复 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10010](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L25) | `RepeatAttackCloserThreat` | 近·威胁·类别反复 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10011](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L26) | `SingleAttackCloserThreat` | 近·威胁·类别单次 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10012](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L27) | `RepeatAttackTypeCloserThreat` | 近·威胁·清单反复 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10013](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L28) | `SingleAttackTypeCloserThreat` | 近·威胁·清单单次 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10014](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L29) | `RepeatAttackFartherThreat` | 远·威胁·类别反复 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10015](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L30) | `SingleAttackFartherThreat` | 远·威胁·类别单次 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10016](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L31) | `RepeatAttackTypeFartherThreat` | 远·威胁·清单反复 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10017](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L32) | `SingleAttackTypeFartherThreat` | 远·威胁·清单单次 | [A018](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10050](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L34) | `MoveToEnemyCloser` | 最近敌军·类别 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10051](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L35) | `MoveToTypeEnemyCloser` | 最近敌军·清单 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10052](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L36) | `RandomMoveToTypeEnemyCloser` | 最近敌军·随机类型 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10053](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L37) | `MoveToFriendlyCloser` | 最近友军·类别 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10054](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L38) | `MoveToTypeFriendlyCloser` | 最近友军·清单 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10055](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L39) | `RandomMoveToTypeFriendlyCloser` | 最近友军·随机类型 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10056](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L40) | `MoveToEnemyFarther` | 最远敌军·类别 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10057](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L41) | `MoveToTypeEnemyFarther` | 最远敌军·清单 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10058](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L42) | `RandomMoveToTypeEnemyFarther` | 最远敌军·随机类型 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10059](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L43) | `MoveToFriendlyFarther` | 最远友军·类别 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10060](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L44) | `MoveToTypeFriendlyFarther` | 最远友军·清单 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10061](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L45) | `RandomMoveToTypeFriendlyFarther` | 最远友军·随机类型 | [A019](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp)，有限制 |
| [10100](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L47) | `TimedAreaGuard` | 限时区域警戒 | [A021](PORTING-CHECKLIST.md#p05) | [实现](src/team_orders.cpp) |
| [10101](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L48) | `WaitUntilFullAmmo` | 等待装满弹药 | [A022](PORTING-CHECKLIST.md#p05) | [实现](src/team_orders.cpp) |
| [10102](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L49) | `GatherAroundLeader` | 临时集结 | [A023](PORTING-CHECKLIST.md#p05) | [实现](src/team_orders.cpp) |
| [10103](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L50) | `LoadIntoTransports` | 装载 | [A024](PORTING-CHECKLIST.md#p05) | [实现](src/team_load.cpp)，有限制 |
| [10104](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L51) | `ChronoshiftToEnemyBase` | 超时空至敌方基地 | [A025](PORTING-CHECKLIST.md#p05) | [实现](src/team_chrono.cpp) |
| [10105](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L52) | `RepairToWarpoint` | 路径点维修 | [A026](PORTING-CHECKLIST.md#p05) | [实现](src/team_repair.cpp) |
| [12000](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L55) | `WaitIfNoTarget` | 无目标等待 | [A028](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp) |
| [12001](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L56) | `ModifyTargetDistance` | 修改目标距离 | [A029](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp) |
| [12002](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L57) | `SetMoveMissionEndMode` | 移动结束方式 | [A030](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp) |
| [14000](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L60) | `TeamWeightReward` | 触发权重奖励 | [A032](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp) |
| [14001](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L61) | `IncreaseCurrentAITriggerWeight` | 增权 | [A033](PORTING-CHECKLIST.md#p05) | [实现](src/team_flow.cpp) |
| [14002](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L62) | `DecreaseCurrentAITriggerWeight` | 减权 | [A034](PORTING-CHECKLIST.md#p05) | [实现](src/team_flow.cpp) |
| [14003](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L63) | `UnregisterGreatSuccess` | 取消成功记录 | [A035](PORTING-CHECKLIST.md#p05) | [实现](src/team_flow.cpp) |
| [14004](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L64) | `ForceGlobalOnlyTargetHouseEnemy` | 强制敌方目标 | [A036](PORTING-CHECKLIST.md#p05) | [实现](src/team_combat.cpp) |
| [16000](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L68) | `SameLineForceJumpCountdown` | 定时跳回本行 | [A038](PORTING-CHECKLIST.md#p05) | [实现](src/team_flow.cpp) |
| [16001](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L69) | `NextLineForceJumpCountdown` | 定时跳至下行 | [A039](PORTING-CHECKLIST.md#p05) | [实现](src/team_flow.cpp) |
| [16002](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L70) | `StopForceJumpCountdown` | 停止跳转 | [A040](PORTING-CHECKLIST.md#p05) | [实现](src/team_flow.cpp) |
| [16003](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L71) | `RandomSkipNextAction` | 随机跳过 | [A041](PORTING-CHECKLIST.md#p05) | [实现](src/team_flow.cpp) |
| [16004](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L72) | `PickRandomScript` | 随机脚本 | [A042](PORTING-CHECKLIST.md#p05) | [实现](src/team_flow.cpp) |
| [16005](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L73) | `JumpBackToPreviousScript` | 返回上个脚本 | [A043](PORTING-CHECKLIST.md#p05) | [实现](src/team_flow.cpp) |
| [18000](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L76) | `LocalVariableSet` | 局部·赋值·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18001](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L77) | `LocalVariableAdd` | 局部·加·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18002](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L78) | `LocalVariableMinus` | 局部·减·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18003](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L79) | `LocalVariableMultiply` | 局部·乘·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18004](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L80) | `LocalVariableDivide` | 局部·除·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18005](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L81) | `LocalVariableMod` | 局部·取余·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18006](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L82) | `LocalVariableLeftShift` | 局部·左移·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18007](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L83) | `LocalVariableRightShift` | 局部·右移·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18008](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L84) | `LocalVariableReverse` | 局部·取反·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18009](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L85) | `LocalVariableXor` | 局部·异或·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18010](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L86) | `LocalVariableOr` | 局部·或·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18011](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L87) | `LocalVariableAnd` | 局部·与·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18012](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L88) | `GlobalVariableSet` | 全局·赋值·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18013](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L89) | `GlobalVariableAdd` | 全局·加·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18014](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L90) | `GlobalVariableMinus` | 全局·减·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18015](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L91) | `GlobalVariableMultiply` | 全局·乘·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18016](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L92) | `GlobalVariableDivide` | 全局·除·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18017](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L93) | `GlobalVariableMod` | 全局·取余·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18018](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L94) | `GlobalVariableLeftShift` | 全局·左移·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18019](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L95) | `GlobalVariableRightShift` | 全局·右移·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18020](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L96) | `GlobalVariableReverse` | 全局·取反·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18021](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L97) | `GlobalVariableXor` | 全局·异或·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18022](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L98) | `GlobalVariableOr` | 全局·或·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18023](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L99) | `GlobalVariableAnd` | 全局·与·常量 | [A045](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18024](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L100) | `LocalVariableSetByLocal` | 局部·赋值·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18025](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L101) | `LocalVariableAddByLocal` | 局部·加·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18026](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L102) | `LocalVariableMinusByLocal` | 局部·减·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18027](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L103) | `LocalVariableMultiplyByLocal` | 局部·乘·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18028](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L104) | `LocalVariableDivideByLocal` | 局部·除·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18029](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L105) | `LocalVariableModByLocal` | 局部·取余·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18030](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L106) | `LocalVariableLeftShiftByLocal` | 局部·左移·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18031](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L107) | `LocalVariableRightShiftByLocal` | 局部·右移·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18032](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L108) | `LocalVariableReverseByLocal` | 局部·取反·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18033](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L109) | `LocalVariableXorByLocal` | 局部·异或·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18034](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L110) | `LocalVariableOrByLocal` | 局部·或·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18035](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L111) | `LocalVariableAndByLocal` | 局部·与·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18036](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L112) | `GlobalVariableSetByLocal` | 全局·赋值·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18037](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L113) | `GlobalVariableAddByLocal` | 全局·加·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18038](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L114) | `GlobalVariableMinusByLocal` | 全局·减·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18039](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L115) | `GlobalVariableMultiplyByLocal` | 全局·乘·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18040](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L116) | `GlobalVariableDivideByLocal` | 全局·除·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18041](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L117) | `GlobalVariableModByLocal` | 全局·取余·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18042](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L118) | `GlobalVariableLeftShiftByLocal` | 全局·左移·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18043](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L119) | `GlobalVariableRightShiftByLocal` | 全局·右移·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18044](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L120) | `GlobalVariableReverseByLocal` | 全局·取反·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18045](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L121) | `GlobalVariableXorByLocal` | 全局·异或·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18046](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L122) | `GlobalVariableOrByLocal` | 全局·或·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18047](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L123) | `GlobalVariableAndByLocal` | 全局·与·局部 | [A046](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18048](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L124) | `LocalVariableSetByGlobal` | 局部·赋值·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18049](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L125) | `LocalVariableAddByGlobal` | 局部·加·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18050](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L126) | `LocalVariableMinusByGlobal` | 局部·减·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18051](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L127) | `LocalVariableMultiplyByGlobal` | 局部·乘·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18052](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L128) | `LocalVariableDivideByGlobal` | 局部·除·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18053](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L129) | `LocalVariableModByGlobal` | 局部·取余·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18054](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L130) | `LocalVariableLeftShiftByGlobal` | 局部·左移·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18055](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L131) | `LocalVariableRightShiftByGlobal` | 局部·右移·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18056](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L132) | `LocalVariableReverseByGlobal` | 局部·取反·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18057](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L133) | `LocalVariableXorByGlobal` | 局部·异或·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18058](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L134) | `LocalVariableOrByGlobal` | 局部·或·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18059](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L135) | `LocalVariableAndByGlobal` | 局部·与·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18060](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L136) | `GlobalVariableSetByGlobal` | 全局·赋值·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18061](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L137) | `GlobalVariableAddByGlobal` | 全局·加·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18062](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L138) | `GlobalVariableMinusByGlobal` | 全局·减·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18063](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L139) | `GlobalVariableMultiplyByGlobal` | 全局·乘·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18064](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L140) | `GlobalVariableDivideByGlobal` | 全局·除·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18065](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L141) | `GlobalVariableModByGlobal` | 全局·取余·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18066](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L142) | `GlobalVariableLeftShiftByGlobal` | 全局·左移·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18067](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L143) | `GlobalVariableRightShiftByGlobal` | 全局·右移·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18068](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L144) | `GlobalVariableReverseByGlobal` | 全局·取反·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18069](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L145) | `GlobalVariableXorByGlobal` | 全局·异或·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18070](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L146) | `GlobalVariableOrByGlobal` | 全局·或·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [18071](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L147) | `GlobalVariableAndByGlobal` | 全局·与·全局 | [A047](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [20002](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L152) | `RaidApproach` | 工程师突袭接近 | [A049](PORTING-CHECKLIST.md#p05) | [实现](src/team_raid.cpp) |
| [20003](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/Script/Body.h#L153) | `RaidCapture` | 工程师突袭占领 | [A049](PORTING-CHECKLIST.md#p05) | [实现](src/team_raid.cpp) |

### 地图动作（21）

[原枚举](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h) · [宿主分派](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/src/taction.cpp)

| 编号 | 原枚举 | 含义 | 清单 | x64 入口 |
|---:|---|---|---|---|
| [500](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L12) | `SaveGame` | 存档 | [A052](PORTING-CHECKLIST.md#p05) | [实现](src/mission.cpp) |
| [501](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L13) | `EditVariable` | 修改变量 | [A053](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [502](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L14) | `GenerateRandomNumber` | 随机数 | [A054](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [503](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L15) | `PrintVariableValue` | 显示变量 | [A055](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [504](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L16) | `BinaryOperation` | 二元运算 | [A056](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [505](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L17) | `RunSuperWeaponAtLocation` | 指定坐标发射超武 | [A057](PORTING-CHECKLIST.md#p05) | [实现](src/strike.cpp) |
| [506](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L18) | `RunSuperWeaponAtWaypoint` | 路径点发射超武 | [A058](PORTING-CHECKLIST.md#p05) | [实现](src/strike.cpp) |
| [510](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L19) | `ToggleMCVRedeploy` | 基地车再部署开关 | [A059](PORTING-CHECKLIST.md#p05) | [实现](src/map_actions.cpp) |
| [511](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L20) | `UndeployToWaypoint` | 收起建筑至路径点 | [A060](PORTING-CHECKLIST.md#p05) | [实现](src/map_actions.cpp) |
| [512](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L21) | `SetFollowsIndexForVehicle` | 设置跟随 | [A061](PORTING-CHECKLIST.md#p05) | [实现](src/map_actions.cpp) |
| [513](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L22) | `SetMissionTimer` | 任务计时器 | [A062](PORTING-CHECKLIST.md#p05) | [实现](src/mission.cpp) |
| [600](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L24) | `SetDropCrate` | 配置掉箱 | [A063](PORTING-CHECKLIST.md#p05) | [实现](src/drop_crate.cpp) |
| [606](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L26) | `EditAngerNode` | 修改仇恨 | [A064](PORTING-CHECKLIST.md#p05) | [实现](src/house_actions.cpp) |
| [607](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L27) | `ClearAngerNode` | 清除仇恨 | [A065](PORTING-CHECKLIST.md#p05) | [实现](src/house_actions.cpp) |
| [608](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L28) | `SetForceEnemy` | 强制敌方 | [A066](PORTING-CHECKLIST.md#p05) | [实现](src/house_actions.cpp) |
| [609](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L29) | `SetFreeRadar` | 雷达模式 | [A067](PORTING-CHECKLIST.md#p05) | [实现](src/house_actions.cpp) |
| [610](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L30) | `SetTeamDelay` | 设置小队延迟 | [A068](PORTING-CHECKLIST.md#p05) | [实现](src/house_actions.cpp) |
| [611](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L31) | `SetNextScanario` | 下一关 | [A069](PORTING-CHECKLIST.md#p05) | [实现](src/map_actions.cpp) |
| [800](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L33) | `CreateBannerLocal` | 创建局部横幅 | [A070](PORTING-CHECKLIST.md#p05) | [实现](src/banner.cpp) |
| [801](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L34) | `CreateBannerGlobal` | 创建全局横幅 | [A070](PORTING-CHECKLIST.md#p05) | [实现](src/banner.cpp) |
| [802](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TAction/Body.h#L35) | `DeleteBanner` | 删除横幅 | [A070](PORTING-CHECKLIST.md#p05) | [实现](src/banner.cpp) |

### 地图事件（42）

[原枚举](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h) · [宿主分派](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/src/tevent.cpp)

| 编号 | 原枚举 | 含义 | 清单 | x64 入口 |
|---:|---|---|---|---|
| [500](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L12) | `LocalVariableGreaterThan` | 局部·大于·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [501](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L13) | `LocalVariableLessThan` | 局部·小于·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [502](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L14) | `LocalVariableEqualsTo` | 局部·等于·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [503](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L15) | `LocalVariableGreaterThanOrEqualsTo` | 局部·不小于·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [504](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L16) | `LocalVariableLessThanOrEqualsTo` | 局部·不大于·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [505](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L17) | `LocalVariableAndIsTrue` | 局部·按位与非零·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [506](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L18) | `GlobalVariableGreaterThan` | 全局·大于·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [507](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L19) | `GlobalVariableLessThan` | 全局·小于·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [508](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L20) | `GlobalVariableEqualsTo` | 全局·等于·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [509](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L21) | `GlobalVariableGreaterThanOrEqualsTo` | 全局·不小于·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [510](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L22) | `GlobalVariableLessThanOrEqualsTo` | 全局·不大于·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [511](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L23) | `GlobalVariableAndIsTrue` | 全局·按位与非零·常量 | [A071](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [512](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L24) | `LocalVariableGreaterThanLocalVariable` | 局部·大于·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [513](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L25) | `LocalVariableLessThanLocalVariable` | 局部·小于·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [514](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L26) | `LocalVariableEqualsToLocalVariable` | 局部·等于·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [515](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L27) | `LocalVariableGreaterThanOrEqualsToLocalVariable` | 局部·不小于·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [516](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L28) | `LocalVariableLessThanOrEqualsToLocalVariable` | 局部·不大于·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [517](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L29) | `LocalVariableAndIsTrueLocalVariable` | 局部·按位与非零·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [518](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L30) | `GlobalVariableGreaterThanLocalVariable` | 全局·大于·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [519](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L31) | `GlobalVariableLessThanLocalVariable` | 全局·小于·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [520](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L32) | `GlobalVariableEqualsToLocalVariable` | 全局·等于·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [521](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L33) | `GlobalVariableGreaterThanOrEqualsToLocalVariable` | 全局·不小于·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [522](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L34) | `GlobalVariableLessThanOrEqualsToLocalVariable` | 全局·不大于·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [523](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L35) | `GlobalVariableAndIsTrueLocalVariable` | 全局·按位与非零·局部 | [A072](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [524](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L36) | `LocalVariableGreaterThanGlobalVariable` | 局部·大于·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [525](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L37) | `LocalVariableLessThanGlobalVariable` | 局部·小于·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [526](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L38) | `LocalVariableEqualsToGlobalVariable` | 局部·等于·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [527](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L39) | `LocalVariableGreaterThanOrEqualsToGlobalVariable` | 局部·不小于·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [528](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L40) | `LocalVariableLessThanOrEqualsToGlobalVariable` | 局部·不大于·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [529](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L41) | `LocalVariableAndIsTrueGlobalVariable` | 局部·按位与非零·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [530](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L42) | `GlobalVariableGreaterThanGlobalVariable` | 全局·大于·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [531](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L43) | `GlobalVariableLessThanGlobalVariable` | 全局·小于·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [532](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L44) | `GlobalVariableEqualsToGlobalVariable` | 全局·等于·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [533](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L45) | `GlobalVariableGreaterThanOrEqualsToGlobalVariable` | 全局·不小于·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [534](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L46) | `GlobalVariableLessThanOrEqualsToGlobalVariable` | 全局·不大于·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [535](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L47) | `GlobalVariableAndIsTrueGlobalVariable` | 全局·按位与非零·全局 | [A073](PORTING-CHECKLIST.md#p05) | [实现](src/map_variables.cpp) |
| [600](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L49) | `ShieldBroken` | 破盾 | [A074](PORTING-CHECKLIST.md#p05) | 已接入，待实机验证 |
| [601](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L50) | `HouseOwnsTechnoType` | 持有类型 | [A075](PORTING-CHECKLIST.md#p05) | [实现](src/map_events.cpp) |
| [602](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L51) | `HouseDoesntOwnTechnoType` | 未持有类型 | [A075](PORTING-CHECKLIST.md#p05) | [实现](src/map_events.cpp) |
| [604](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L52) | `CellHasTechnoType` | 指定类型进入单元格 | [A076](PORTING-CHECKLIST.md#p05) | [实现](src/map_events.cpp) |
| [605](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L53) | `CellHasAnyTechnoTypeFromList` | 清单内类型进入单元格 | [A076](PORTING-CHECKLIST.md#p05) | [实现](src/map_events.cpp) |
| [606](https://github.com/wenrui1245/Phobos-Recloud/blob/314a8b262a0e7f03c8360ef8b0b81674bb36fae6/src/Ext/TEvent/Body.h#L54) | `AttachedIsUnderAttachedEffect` | 附加效果存在 | [A077](PORTING-CHECKLIST.md#p05) | 待接入 |
