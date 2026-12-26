# Phobos x64 附加效果移植核对

对照 [官方 develop 45f9dc17](https://github.com/Phobos-developers/Phobos/tree/45f9dc1718f9c507d0f5fc23b813b3c47a53e387/src) 和本地 Mix c88edc51。x64 以含本轮修复的工作区源码为准，未做游戏回归。

官方核心和直接相关标签共 119 项，已接入 67 项，部分 6 项，缺失 46 项。已接入表示存在解析和对应的运行逻辑，未验证也计入。部分表示只能走某些入口或只影响显示。缺失表示未定位到对应的 AE 实现。每个标签算一项，编号偏移按模板计，同名多入口合算，兼容别名不重复计数。数量不代表工作量。

从 New/Type/AttachEffectTypeClass.cpp、New/Type/Affiliated/TintTypeClass.cpp、Ext/WeaponType/Body.cpp、Ext/HouseType/Body.cpp 和 Ext/Rules/Body.cpp 取项。未把注册段名、脚本事件、其他系统的反伤抑制等间接联动计入。x64 主要核查 src/attach_effect.cpp、src/status_icons.h 及宿主 modern/game/extensions 下的 attach_runtime.inc、effect_commands.inc 和 observation_runtime.inc。

## 容易误判的部分

- DiscardOn 支持 entry、move、stationary、drain、firing、selling、invokerdie、ammo、health、receiveddamage。未见 inrange、outofrange、undeploying、harvesting、mission、landtype、sequence、ownerchange。none 不算触发条件。
- 单位自身的 RevengeWeapon、弹头自身的 Crit 和旧式 Ares AttachEffect.ForceDecloak 与动态 AE 的同名功能分开统计。ExpireAnim 不代替 ExpireWeapon。
- 旧拼写 AffectTargets、RevengeWeapon.AffectsHouses、ReflectDamage.AffectsHouses 分别并入当前写法。
- 建议先补普通附加入口的目标筛选、数量和来源条件，再补到期武器与反伤，最后对齐累计动画、射程、额外移除条件。

## 官方

119 项，已接入 67 项，部分 6 项，缺失 46 项。

| 范围 | 标签 | 状态 | 备注 |
|---|---|---|---|
| 效果定义 | `Duration` | 已接入 |  |
| 效果定义 | `Duration.ApplyFirepowerMult` | 缺失 |  |
| 效果定义 | `Duration.ApplyArmorMultOnTarget` | 缺失 |  |
| 效果定义 | `Cumulative` | 已接入 |  |
| 效果定义 | `Cumulative.MaxCount` | 已接入 |  |
| 效果定义 | `Powered` | 已接入 |  |
| 效果定义 | `DiscardOn` | 部分 | 支持 10 种触发条件，见下方清单 |
| 效果定义 | `DiscardOn.Ammo.MinimumAmount` | 已接入 |  |
| 效果定义 | `DiscardOn.Ammo.MaximumAmount` | 已接入 |  |
| 效果定义 | `DiscardOn.Health.BelowPercent` | 已接入 |  |
| 效果定义 | `DiscardOn.Health.AbovePercent` | 已接入 |  |
| 效果定义 | `DiscardOn.Firing.Count` | 已接入 |  |
| 效果定义 | `DiscardOn.ReceivedDamage.Count` | 已接入 |  |
| 效果定义 | `DiscardOn.ReceivedDamage.AffectsHouse` | 已接入 |  |
| 效果定义 | `DiscardOn.Missions` | 缺失 |  |
| 效果定义 | `DiscardOn.AIMissions` | 缺失 |  |
| 效果定义 | `DiscardOn.LandTypes` | 缺失 |  |
| 效果定义 | `DiscardOn.Sequences` | 缺失 |  |
| 效果定义 | `DiscardOn.Sequences.Immediate` | 缺失 |  |
| 效果定义 | `DiscardOn.RangeOverride` | 缺失 |  |
| 效果定义 | `DiscardOn.MoveBasedOnDestination` | 缺失 |  |
| 效果定义 | `DiscardOn.ConsiderHarvestingAsStationary` | 缺失 |  |
| 效果定义 | `DiscardOn.OwnerChange.HumanToComputer` | 缺失 |  |
| 效果定义 | `DiscardOn.OwnerChange.ComputerToHuman` | 缺失 |  |
| 效果定义 | `DiscardOn.OwnerChange.IgnoreRevertOnExit` | 缺失 |  |
| 效果定义 | `AllowTransfer` | 已接入 | 常规附加、转移和类型转换路径均消费 |
| 效果定义 | `AllowTransfer.Convert` | 已接入 | 转换路径覆盖 AllowTransfer 链 |
| 效果定义 | `PenetratesIronCurtain` | 已接入 |  |
| 效果定义 | `PenetratesForceShield` | 已接入 |  |
| 效果定义 | `AffectTypes` | 已接入 | 常规附加、转移和类型转换路径均消费 |
| 效果定义 | `IgnoreTypes` | 已接入 | 常规附加、转移和类型转换路径均消费 |
| 效果定义 | `AffectsTarget` | 缺失 |  |
| 效果定义 | `Animation` | 已接入 |  |
| 效果定义 | `CumulativeAnimations` | 缺失 |  |
| 效果定义 | `CumulativeAnimations.RestartOnChange` | 缺失 |  |
| 效果定义 | `CumulativeAnimations.CountIncrement` | 缺失 |  |
| 效果定义 | `Animation.ResetOnReapply` | 已接入 |  |
| 效果定义 | `Animation.OfflineAction` | 缺失 |  |
| 效果定义 | `Animation.TemporalAction` | 已接入 |  |
| 效果定义 | `Animation.UseInvokerAsOwner` | 缺失 |  |
| 效果定义 | `Animation.HideIfAttachedWith` | 缺失 |  |
| 效果定义 | `ExpireWeapon` | 已接入 | 到期/丢弃/移除/死亡四层触发，受作用者坐标引爆 |
| 效果定义 | `ExpireWeapon.TriggerOn` | 已接入 | 复用宿主层位掩码 |
| 效果定义 | `ExpireWeapon.CumulativeOnlyOnce` | 已接入 | 仅同类型最后一条 lease 触发 |
| 效果定义 | `ExpireWeapon.UseInvokerAsOwner` | 已接入 | invoker 消失后回退记录的来源国家 |
| 效果定义 | `FirepowerMultiplier` | 已接入 |  |
| 效果定义 | `ArmorMultiplier` | 已接入 |  |
| 效果定义 | `ArmorMultiplier.AllowWarheads` | 缺失 |  |
| 效果定义 | `ArmorMultiplier.DisallowWarheads` | 缺失 |  |
| 效果定义 | `ArmorMultiplier.Chance` | 缺失 |  |
| 效果定义 | `ArmorMultiplier.Delay` | 部分 | 读成图标提示标志，受击护甲仍直接计算倍率 |
| 效果定义 | `ArmorMultiplier.AffectsHouse` | 缺失 |  |
| 效果定义 | `ArmorMultiplier.HitAnim` | 缺失 |  |
| 效果定义 | `SpeedMultiplier` | 已接入 |  |
| 效果定义 | `ROFMultiplier` | 已接入 |  |
| 效果定义 | `ROFMultiplier.ApplyOnCurrentTimer` | 已接入 |  |
| 效果定义 | `Cloakable` | 已接入 |  |
| 效果定义 | `ForceDecloak` | 缺失 |  |
| 效果定义 | `WeaponRange.Multiplier` | 部分 | status_icons.h 用于状态图标，未见 AE 修正实际射程 |
| 效果定义 | `WeaponRange.ExtraRange` | 部分 | status_icons.h 用于状态图标，未见 AE 修正实际射程 |
| 效果定义 | `WeaponRange.AllowWeapons` | 部分 | status_icons.h 用于状态图标，未见 AE 修正实际射程 |
| 效果定义 | `WeaponRange.DisallowWeapons` | 部分 | status_icons.h 用于状态图标，未见 AE 修正实际射程 |
| 效果定义 | `Crit.Multiplier` | 缺失 |  |
| 效果定义 | `Crit.ExtraChance` | 缺失 |  |
| 效果定义 | `Crit.AllowWarheads` | 缺失 |  |
| 效果定义 | `Crit.DisallowWarheads` | 缺失 |  |
| 效果定义 | `RevengeWeapon` | 缺失 |  |
| 效果定义 | `RevengeWeapon.AffectsHouse` | 缺失 |  |
| 效果定义 | `RevengeWeapon.UseInvokerAsOwner` | 缺失 |  |
| 效果定义 | `ReflectDamage` | 缺失 |  |
| 效果定义 | `ReflectDamage.Warhead` | 缺失 |  |
| 效果定义 | `ReflectDamage.Warhead.Detonate` | 缺失 |  |
| 效果定义 | `ReflectDamage.Multiplier` | 缺失 |  |
| 效果定义 | `ReflectDamage.AffectsHouse` | 缺失 |  |
| 效果定义 | `ReflectDamage.Chance` | 缺失 |  |
| 效果定义 | `ReflectDamage.Delay` | 缺失 |  |
| 效果定义 | `ReflectDamage.Override` | 缺失 |  |
| 效果定义 | `ReflectDamage.UseInvokerAsOwner` | 缺失 |  |
| 效果定义 | `DisableWeapons` | 已接入 |  |
| 效果定义 | `Unkillable` | 缺失 |  |
| 效果定义 | `LaserTrail.Type` | 缺失 |  |
| 效果定义 | `Groups` | 已接入 |  |
| 附加与移除 | `AttachEffect.AttachTypes` | 已接入 |  |
| 附加与移除 | `AttachEffect.CumulativeSourceMaxCount` | 已接入 |  |
| 附加与移除 | `AttachEffect.CumulativeRefreshAll` | 已接入 |  |
| 附加与移除 | `AttachEffect.CumulativeRefreshAll.OnAttach` | 已接入 |  |
| 附加与移除 | `AttachEffect.CumulativeRefreshSameSourceOnly` | 已接入 |  |
| 附加与移除 | `AttachEffect.ReplaceLongerDuration` | 已接入 |  |
| 附加与移除 | `AttachEffect.RemoveTypes` | 已接入 |  |
| 附加与移除 | `AttachEffect.RemoveGroups` | 已接入 |  |
| 附加与移除 | `AttachEffect.CumulativeRemoveMinCounts` | 已接入 |  |
| 附加与移除 | `AttachEffect.CumulativeRemoveMaxCounts` | 已接入 |  |
| 附加与移除 | `AttachEffect.DurationOverrides` | 已接入 |  |
| 附加与移除 | `AttachEffect.Delays` | 已接入 |  |
| 附加与移除 | `AttachEffect.InitialDelays` | 已接入 |  |
| 附加与移除 | `AttachEffect.RecreationDelays` | 已接入 |  |
| 效果定义 | `Tint.Color` | 已接入 |  |
| 效果定义 | `Tint.Intensity` | 已接入 |  |
| 效果定义 | `Tint.VisibleToHouses` | 已接入 |  |
| 效果定义 | `Tint.Cumulative` | 已接入 |  |
| 效果定义 | `Animation.DrawOffset%d` | 缺失 |  |
| 效果定义 | `Animation.DrawOffset%d.RequiredTypes` | 缺失 |  |
| 武器条件 | `AttachEffect.RequiredTypes` | 已接入 |  |
| 武器条件 | `AttachEffect.DisallowedTypes` | 已接入 |  |
| 武器条件 | `AttachEffect.RequiredGroups` | 已接入 |  |
| 武器条件 | `AttachEffect.DisallowedGroups` | 已接入 |  |
| 武器条件 | `AttachEffect.RequiredMinCounts` | 已接入 |  |
| 武器条件 | `AttachEffect.RequiredMaxCounts` | 已接入 |  |
| 武器条件 | `AttachEffect.Required.Any` | 已接入 |  |
| 武器条件 | `AttachEffect.Required.Houses` | 已接入 |  |
| 武器条件 | `AttachEffect.DisallowedMinCounts` | 已接入 |  |
| 武器条件 | `AttachEffect.DisallowedMaxCounts` | 已接入 |  |
| 武器条件 | `AttachEffect.Disallowed.Any` | 已接入 |  |
| 武器条件 | `AttachEffect.Disallowed.Houses` | 已接入 |  |
| 武器条件 | `AttachEffect.CheckOnFirer` | 已接入 |  |
| 武器条件 | `AttachEffect.IgnoreFromSameSource` | 已接入 |  |
| 武器条件 | `AttachEffect.SameSourceOnly` | 已接入 |  |
| 国家 | `AttachEffect.AttachOnOwnerChange` | 已接入 | 国家段门控，General 段兜底，Captured/Set_Owner 双入口附加 |
| General | `AttachEffects.AttachOnOwnerChange` | 已接入 | 作为国家段门控的缺省值消费 |

## Mix 额外定义

29 项，已接入 17 项，部分 0 项，缺失 12 项。

| 范围 | 标签 | 状态 | 备注 |
|---|---|---|---|
| 效果定义 | `ActiveAnim` | 已接入 |  |
| 效果定义 | `ActiveAnim.Cumulative` | 已接入 |  |
| 效果定义 | `AutoDeath.Behavior` | 已接入 |  |
| 效果定义 | `AutoDeath.VanishAnimation` | 已接入 |  |
| 效果定义 | `ExperienceMultiplier` | 已接入 |  |
| 效果定义 | `ExpireAnim` | 已接入 |  |
| 效果定义 | `ExpireAnim.CumulativeOnlyOnce` | 已接入 |  |
| 效果定义 | `ExpireAnim.TriggerOn` | 已接入 |  |
| 效果定义 | `NextAttachEffect` | 已接入 |  |
| 效果定义 | `NextAttachEffect.CumulativeOnlyOnce` | 已接入 |  |
| 效果定义 | `NextAttachEffect.DurationOverride` | 已接入 |  |
| 效果定义 | `NextAttachEffect.TriggerOn` | 已接入 |  |
| 效果定义 | `SHPScale.Multiplier` | 缺失 |  |
| 效果定义 | `SHPScale.Transition` | 缺失 |  |
| 效果定义 | `Taunt.Delay` | 已接入 |  |
| 效果定义 | `Taunt.RequiredAttachEffects` | 已接入 |  |
| 效果定义 | `Taunt.Warhead` | 已接入 |  |
| 效果定义 | `Vampire` | 缺失 |  |
| 效果定义 | `Vampire.AffectsHouse` | 缺失 |  |
| 效果定义 | `Vampire.AffectsTarget` | 缺失 |  |
| 效果定义 | `Vampire.Chance` | 缺失 |  |
| 效果定义 | `Vampire.Delay` | 缺失 |  |
| 效果定义 | `Vampire.Multiplier` | 缺失 |  |
| 效果定义 | `Vampire.Override` | 缺失 |  |
| 效果定义 | `Vampire.UseInvokerAsOwner` | 缺失 |  |
| 效果定义 | `Vampire.Warhead` | 缺失 |  |
| 效果定义 | `Vampire.Warhead.Detonate` | 缺失 |  |
| 效果定义 | `VoxelScale.Multiplier` | 已接入 |  |
| 效果定义 | `VoxelScale.Transition` | 已接入 |  |
