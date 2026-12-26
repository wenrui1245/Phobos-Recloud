# Phobos x64 附加效果移植核对

对照 [官方 develop 45f9dc17](https://github.com/Phobos-developers/Phobos/tree/45f9dc1718f9c507d0f5fc23b813b3c47a53e387/src) 和本地 Mix c88edc51。本次核对以 `phobos-x64` 和配套引擎 `modern/x64` 的 Release 构建为准。

| 范围 | 已接入 | 部分 | 缺失 |
|---|---:|---:|---:|
| 官方核心与直接相关标签 | 119 / 119 | 0 | 0 |
| Mix 额外定义 | 29 / 29 | 0 | 0 |

每个标签按一项计，编号偏移按模板计，同名多入口合算，旧拼写不重复计数。「已接入」要求能从 INI 解析到对应运行逻辑。自动检查覆盖了重要组合，未逐一验证所有地图、素材、联机和跨进程存读档场景。这个表只衡量下列标签的接入情况，不能据此推算整个 Phobos 的移植进度。

取项范围包括 `AttachEffectTypeClass.cpp`、`TintTypeClass.cpp` 以及武器、国家和全局规则定义。注册段、脚本事件和其他系统的间接联动单独核对。弹头自身的 16 项 `Crit.*` 也单列，未计入上述 148 项。配置示例见 [弹头暴击与附加效果](README.md#弹头暴击与附加效果)。

## 运行边界与核对入口

- `DiscardOn` 支持 entry、move、stationary、drain、firing、selling、invokerdie、ammo、health、receiveddamage、inrange、outofrange、undeploying、harvesting、mission、landtype、sequence、ownerchange。`none` 清空条件。范围两端都包含等号。AI 任务表未指定时沿用普通任务表。
- `RevengeWeapon` 走死亡结算，`ReflectDamage` 在受击方处理，`Vampire` 在攻击方处理。反伤、吸血、条件护甲按每层分别计时。旧拼写 `AffectTargets`、`RevengeWeapon.AffectsHouses`、`ReflectDamage.AffectsHouses` 并入对应现行标签。
- `LaserTrail.Type` 填美术文件 `[LaserTrailTypes]` 中注册的名称。AE 尾迹可选 `DrawType=Laser`、`EBolt`、`RadBeam`、`Anim`。`SHPScale.*` 作用于 SHP 载具的普通绘制路径。体素仍使用 `VoxelScale.*`，单独的 ZShape 路径不作 SHP 缩放。
- DLL 入口包括 [附加规则](src/attach_effect.cpp)、[弹头暴击](src/critical_hit.inc)、[尾迹](src/laser_trail.h) 和 [缩放](src/scale_rules.inc)。配套宿主的 `modern/game/extensions/attach_*.inc` 负责实例、事件、伤害和显示。只有状态图标的项目不计为已接入。
- 本地检查包括独立 DLL 的 `yr_phobos_attach_rules`、`yr_phobos_crit`、`yr_phobos_ae_trails`、`yr_phobos_lifetime`，以及宿主的 `ae_combat_check.ps1` 和 `unified_ae_check.ps1`。后者覆盖两种插件加载顺序、缺失或截短服务和卸载。

## 官方

119 项，已接入 119 项，部分 0 项，缺失 0 项。

| 范围 | 标签 | 状态 | 备注 |
|---|---|---|---|
| 效果定义 | `Duration` | 已接入 |  |
| 效果定义 | `Duration.ApplyFirepowerMult` | 已接入 | 有限持续时间按来源火力修正，刷新时重新计算 |
| 效果定义 | `Duration.ApplyArmorMultOnTarget` | 已接入 | 按目标护甲修正有限持续时间 |
| 效果定义 | `Cumulative` | 已接入 |  |
| 效果定义 | `Cumulative.MaxCount` | 已接入 |  |
| 效果定义 | `Powered` | 已接入 |  |
| 效果定义 | `DiscardOn` | 已接入 | 18 种触发条件，见上方清单 |
| 效果定义 | `DiscardOn.Ammo.MinimumAmount` | 已接入 |  |
| 效果定义 | `DiscardOn.Ammo.MaximumAmount` | 已接入 |  |
| 效果定义 | `DiscardOn.Health.BelowPercent` | 已接入 |  |
| 效果定义 | `DiscardOn.Health.AbovePercent` | 已接入 |  |
| 效果定义 | `DiscardOn.Firing.Count` | 已接入 |  |
| 效果定义 | `DiscardOn.ReceivedDamage.Count` | 已接入 |  |
| 效果定义 | `DiscardOn.ReceivedDamage.AffectsHouse` | 已接入 |  |
| 效果定义 | `DiscardOn.Missions` | 已接入 | 匹配当前任务 |
| 效果定义 | `DiscardOn.AIMissions` | 已接入 | 覆盖 AI 当前任务列表 |
| 效果定义 | `DiscardOn.LandTypes` | 已接入 | 核对受作用者当前地块 |
| 效果定义 | `DiscardOn.Sequences` | 已接入 | 步兵离开匹配动作时移除 |
| 效果定义 | `DiscardOn.Sequences.Immediate` | 已接入 | 改为进入匹配动作时移除 |
| 效果定义 | `DiscardOn.RangeOverride` | 已接入 | 以格为单位替换武器射程判定 |
| 效果定义 | `DiscardOn.MoveBasedOnDestination` | 已接入 | 按移动意图或实际运动判定 |
| 效果定义 | `DiscardOn.ConsiderHarvestingAsStationary` | 已接入 | 区分采矿与静止 |
| 效果定义 | `DiscardOn.OwnerChange.HumanToComputer` | 已接入 | 人类转交 AI |
| 效果定义 | `DiscardOn.OwnerChange.ComputerToHuman` | 已接入 | AI 转交人类 |
| 效果定义 | `DiscardOn.OwnerChange.IgnoreRevertOnExit` | 已接入 | 识别离舱时恢复所属 |
| 效果定义 | `AllowTransfer` | 已接入 | 常规附加、转移和类型转换路径均消费 |
| 效果定义 | `AllowTransfer.Convert` | 已接入 | 转换路径覆盖 AllowTransfer 链 |
| 效果定义 | `PenetratesIronCurtain` | 已接入 |  |
| 效果定义 | `PenetratesForceShield` | 已接入 |  |
| 效果定义 | `AffectTypes` | 已接入 | 常规附加、转移和类型转换路径均消费 |
| 效果定义 | `IgnoreTypes` | 已接入 | 常规附加、转移和类型转换路径均消费 |
| 效果定义 | `AffectsTarget` | 已接入 | 附加目标筛选，兼容旧拼写 |
| 效果定义 | `Animation` | 已接入 |  |
| 效果定义 | `CumulativeAnimations` | 已接入 | 按生效层数选动画并维护挂载 |
| 效果定义 | `CumulativeAnimations.RestartOnChange` | 已接入 | 切换动画时重播或保留进度 |
| 效果定义 | `CumulativeAnimations.CountIncrement` | 已接入 | 按层数步长分档 |
| 效果定义 | `Animation.ResetOnReapply` | 已接入 |  |
| 效果定义 | `Animation.OfflineAction` | 已接入 | 停电时移除、暂停、时间冻结或保留 |
| 效果定义 | `Animation.TemporalAction` | 已接入 |  |
| 效果定义 | `Animation.UseInvokerAsOwner` | 已接入 | 采用来源所属 |
| 效果定义 | `Animation.HideIfAttachedWith` | 已接入 | 与指定生效类型共存时隐藏 |
| 效果定义 | `ExpireWeapon` | 已接入 | 到期/丢弃/移除/死亡四层触发，受作用者坐标引爆 |
| 效果定义 | `ExpireWeapon.TriggerOn` | 已接入 | 复用宿主层位掩码 |
| 效果定义 | `ExpireWeapon.CumulativeOnlyOnce` | 已接入 | 同类型最后一层触发，死亡时同类型只发一次 |
| 效果定义 | `ExpireWeapon.UseInvokerAsOwner` | 已接入 | invoker 消失后回退记录的来源国家 |
| 效果定义 | `FirepowerMultiplier` | 已接入 |  |
| 效果定义 | `ArmorMultiplier` | 已接入 |  |
| 效果定义 | `ArmorMultiplier.AllowWarheads` | 已接入 | 受击弹头允许列表 |
| 效果定义 | `ArmorMultiplier.DisallowWarheads` | 已接入 | 受击弹头排除列表 |
| 效果定义 | `ArmorMultiplier.Chance` | 已接入 | 伤害估算不消耗对局随机数 |
| 效果定义 | `ArmorMultiplier.Delay` | 已接入 | 每层独立冷却 |
| 效果定义 | `ArmorMultiplier.AffectsHouse` | 已接入 | 筛选伤害来源所属 |
| 效果定义 | `ArmorMultiplier.HitAnim` | 已接入 | 护甲命中时播放 |
| 效果定义 | `SpeedMultiplier` | 已接入 |  |
| 效果定义 | `ROFMultiplier` | 已接入 |  |
| 效果定义 | `ROFMultiplier.ApplyOnCurrentTimer` | 已接入 |  |
| 效果定义 | `Cloakable` | 已接入 |  |
| 效果定义 | `ForceDecloak` | 已接入 | 阻止隐形并触发显形检查 |
| 效果定义 | `WeaponRange.Multiplier` | 已接入 | 对实际武器射程逐层相乘 |
| 效果定义 | `WeaponRange.ExtraRange` | 已接入 | 倍率后累加格数 |
| 效果定义 | `WeaponRange.AllowWeapons` | 已接入 | 限定适用武器 |
| 效果定义 | `WeaponRange.DisallowWeapons` | 已接入 | 排除指定武器 |
| 效果定义 | `Crit.Multiplier` | 已接入 | 对原弹头的暴击率逐层相乘 |
| 效果定义 | `Crit.ExtraChance` | 已接入 | 所有倍率之后相加，基础概率可为零 |
| 效果定义 | `Crit.AllowWarheads` | 已接入 | 匹配原弹头 |
| 效果定义 | `Crit.DisallowWarheads` | 已接入 | 优先排除原弹头 |
| 效果定义 | `RevengeWeapon` | 已接入 | 受作用者阵亡时对攻击者触发 |
| 效果定义 | `RevengeWeapon.AffectsHouse` | 已接入 | 按归属方与攻击者关系筛选 |
| 效果定义 | `RevengeWeapon.UseInvokerAsOwner` | 已接入 | 按来源归属发射 |
| 效果定义 | `ReflectDamage` | 已接入 | 向伤害来源反伤，限制递归 |
| 效果定义 | `ReflectDamage.Warhead` | 已接入 | 默认使用 C4 弹头 |
| 效果定义 | `ReflectDamage.Warhead.Detonate` | 已接入 | 切换直接伤害与引爆 |
| 效果定义 | `ReflectDamage.Multiplier` | 已接入 | 按伤害量折算 |
| 效果定义 | `ReflectDamage.AffectsHouse` | 已接入 | 筛选伤害来源所属 |
| 效果定义 | `ReflectDamage.Chance` | 已接入 | 各层分别判定 |
| 效果定义 | `ReflectDamage.Delay` | 已接入 | 实际触发时起算，目标已死的后续层不扣冷却 |
| 效果定义 | `ReflectDamage.Override` | 已接入 | 固定数值覆盖倍率 |
| 效果定义 | `ReflectDamage.UseInvokerAsOwner` | 已接入 | 按来源归属结算 |
| 效果定义 | `DisableWeapons` | 已接入 |  |
| 效果定义 | `Unkillable` | 已接入 | 致死伤害结算时保留 1 点生命 |
| 效果定义 | `LaserTrail.Type` | 已接入 | 按注册名选取尾迹样式 |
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
| 效果定义 | `Animation.DrawOffset%d` | 已接入 | 从 0 连续读取二维偏移 |
| 效果定义 | `Animation.DrawOffset%d.RequiredTypes` | 已接入 | 任一指定效果生效即可，有挂载动画时同时检查动画 |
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

29 项，已接入 29 项，部分 0 项，缺失 0 项。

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
| 效果定义 | `SHPScale.Multiplier` | 已接入 | 与基础尺寸合成后应用 SHP.Scale.Max |
| 效果定义 | `SHPScale.Transition` | 已接入 | 缩放过渡按模拟帧推进 |
| 效果定义 | `Taunt.Delay` | 已接入 |  |
| 效果定义 | `Taunt.RequiredAttachEffects` | 已接入 |  |
| 效果定义 | `Taunt.Warhead` | 已接入 |  |
| 效果定义 | `Vampire` | 已接入 | 攻击者持有的效果，在造成伤害时治疗 |
| 效果定义 | `Vampire.AffectsHouse` | 已接入 | 按治疗方与受击方关系筛选 |
| 效果定义 | `Vampire.AffectsTarget` | 已接入 | 筛选目标类别 |
| 效果定义 | `Vampire.Chance` | 已接入 | 各层分别判定 |
| 效果定义 | `Vampire.Delay` | 已接入 | 每层独立冷却 |
| 效果定义 | `Vampire.Multiplier` | 已接入 | 按伤害量折算 |
| 效果定义 | `Vampire.Override` | 已接入 | 固定数值覆盖倍率 |
| 效果定义 | `Vampire.UseInvokerAsOwner` | 已接入 | 切换治疗对象为效果来源 |
| 效果定义 | `Vampire.Warhead` | 已接入 | 选择治疗弹头 |
| 效果定义 | `Vampire.Warhead.Detonate` | 已接入 | 切换直接治疗与引爆 |
| 效果定义 | `VoxelScale.Multiplier` | 已接入 |  |
| 效果定义 | `VoxelScale.Transition` | 已接入 |  |
