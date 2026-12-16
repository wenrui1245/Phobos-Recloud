# 万花镜双向联动与后续移植

联动属于移植范围。以原 Phobos-Mix 和同级 Telescope（万花镜平台，main，889d05a）双方源码为基准。两个旧仓库继续负责 x86，保留原导出和回退。新 Phobos 独立仓库为 Phobos-x64。万花镜计划也以独立 x64 模块接入，保留 Telescope 作为参考。当前引擎一次只能加载一个扩展，以下联动仍待 x64 双端实现。

**P03 前置工作**。给宿主增加多模块装载和按能力查询的版本化 C 接口，插件分别注册、全部注册后才互相发现。按模块管理回调的有效期、注销和失败回滚。UI 通过只读快照、界面命令与资源句柄交互。影响模拟的交互等到 P04 加入同步命令、联机握手和存档校验后启用。禁止以地址猜测、扫描函数或强转 x86 对象的方式兼容。一个动作只有一个执行者，明确区分“未接管”“已处理”“拒绝”，避免重复结算。

| 对应批次 | Phobos 需要万花镜提供 | 万花镜需要 Phobos 提供或双方要约定 | 缺失与双端验收 |
| --- | --- | --- | --- |
| P02、P03 界面 | Sidebar_QueryYardSkin、DrawYardBand、SelectYardSkin、SelectFactoryTab、GetSelectedProtocolStatus、OpenSelectedProtocolButton、Cinematic_HideHud 和 ShowSubtitle | UIExt 控件、GetSelectedProtocolButton、类型说明和协议建筑交付 | 单侧可用时走既有按钮和皮肤。双侧测试选中栏、超武侧栏、换肤、过场、字幕和快捷键，协议只能响应一次 |
| P05 脚本 | Carryall_RequestBoarding、载荷查询 | 保留万花镜 20000 放下与 20001 吊起，以及 Phobos 20002 RaidApproach 与 20003 RaidCapture | 不重排旧图编号。缺模块时给出明确诊断。验证原版装载与扩展动作 |
| P06 生产 | QueryProducerProgress、QueryProducerFactory、Construction 系列、AirportJumpjetRoute、UsesAirportJumpjetExit、UsesMixedInfantryExit、AircraftMissionV1 | 建造身份别名、放置权限、机场产线能力与载具乘客规则 | 四页签走主工厂。建筑上方进度另查独立工厂。测试排队、取消、出口受阻、重试和出厂只结算一次 |
| P06、P07 状态 | BioReactorPassengerChanged、QueryBioReactorPowerDelta、Carryall 速度与载荷 | AE_Attach、AE_Detach、AE_CountActiveTypes、AE_TransferEffects、经验和乘客存活约定 | 区分 pAE 与 kAE 来源，覆盖乘客进出、死亡、转换、易主和读档 |
| P08、P09 模拟 | 驻军威胁和射程、PrefersAutoRetreat、水下策略、飞机任务 | QuerySuperWeaponAvailability、Flares_Engage、AI 建造选址和工厂所有权 | 验证与原有脚本同时启用时只派发一次，双方禁用顺序不改变结果 |
| P10 其他 | AchievementObserve、NavigationPerformanceAPI、RadiationPerformanceAPI | 回查可见性、信息面板、渲染和统计的隐式依赖 | 共用引擎能力去重后保留查询入口。检查单插件开销、双插件一致性和卸载后的引用 |

核对入口包括 Phobos-Mix/src/Interop、Ext/Techno/Body.Visuals.cpp、Ext/Sidebar/SelectedButton、Ext/Sidebar/SWSidebar、Ext/Script/Body.h，以及 Telescope/src/Interop、UI/Sidebar、Misc/CampaignCinematic.cpp、Modules/IndependentProduction 和 Features。此表用于安排双向联调。每批还要搜索双方的 GetProcAddress、DEFINE_EXPORT、版本探测与间接调用，记录单独运行、共同运行、版本不匹配和卸载重载的结果。只有实际双端通过的项目才标记为联动完成。

完整里程碑见同级 [引擎移植计划](../ra2-decomp/modern/PHOBOS-EXTENSION.md)。
