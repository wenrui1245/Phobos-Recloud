# 万花镜双向联动与后续移植

联动属于移植范围。以原 Phobos-Mix 和同级 Telescope（万花镜平台，main，889d05a）双方源码为基准。两个旧仓库继续负责 x86，保留原导出和回退。新 Phobos 独立仓库为 Phobos-x64。万花镜原生模块位于同级 Telescope-x64。多 DLL 注册、发现、断开与回退已接入，以下按能力分别跟踪。

**共用 AE 与联动验收**

两端按 [统一 AE](README.md) 的配置显式共享层。同一层在万花镜的行为视图不再增加挑战种数。实机混用旧表与共享效果时，两种加载顺序的峰值均为 4。侧栏生产坦克与固定翼飞机各一，均在实际交付后增加相应记录。吊运悬停显示一辆载车，隐藏运输工具的载荷不出现在提示中。这是 R4 的离线结果。R5 的同步范围见下文。

共享的 `[AETypes]` 支持启动器的联机、录制与 .yrrp 回放。各端模拟扩展和规则必须一致，扩展加载顺序可不同。只有已支持同步的触发入口生效。两张私有旧表不进入统一 AE 的同步登记。

**成就记录和动画生成**

宿主向万花镜提供已解析的类型说明、固定翼资格和实际生效效果数。万花镜在 yr.achievement.record ABI 1 可选尾部消费这些信息。未录像离线的 CreateUnit 可以使用已知施放者阵营和默认随机朝向。仅成功落地的单位通知成就系统，没有万花镜时仍由宿主执行原生成流程。没有新增对方 DLL 导入依赖。

**吊运提示与开火顺序**

`Phobos.Tooltips` v1 保留旧前缀，新增可选的 `PhobosCargoTipsV1`。宿主同时核对注册长度、表长和函数指针。玩家配置 `[Phobos] ToolTip.Cargo=yes` 默认开启。运输工具和乘员类型分别读取 `HideCargoToolTip.Transport`、`HideCargoToolTip.Passenger`，地图优先。缺服务、旧表或卸载时只保留原名称。客舱和外吊由宿主按当前实际载员合计，显示不改变模拟。

万花镜车体准备完成后才启动 `DelayedFire.Duration`。Phobos 的 `MultiWeapon` 选槽也能驱动万花镜的 `ExtraFire.WeaponN`。单设 `WeaponCount` 不会改变普通主副武器所用的配置名。

**万花镜阈值效果、经验和追踪激光**

`phobos.attach_effect` v1 的规则描述追加可选 `YR_AttachDeathRuleV1`。在注册的附加效果节中读取 `AutoDeath.Behavior` 的 Kill、Vanish、Sell，缺省或未知值不触发。Vanish 支持 `AutoDeath.VanishAnimation` 动画名列表。名称数组由服务管理，宿主同步读取。按稀疏触发目标复核，不增加每帧全对象遍历。旧宿主可继续按原前缀读取普通效果。实机触发了 Vanish 和 Kill，建筑 Sell 未在本批实测。

万花镜发布的 `yr.experience.display` 沿用宿主选中栏的只读查询。未设置晋升门槛时保留默认换算。激光 `LaserPositionUpdate.StopOnFirerConvert` 优先用武器设置，再用 AudioVisual。仅配置 Phobos 时，跟随不延长原生激光寿命。与万花镜持续跟随同开时只登记一条光束。仅覆盖未录像离线局。

**13.6 协议隐藏交付的撤销**

[yr.super.rules v1](sdk/phase3_rules_api.h) 末尾追加可选的 `limbo_kill`。超武节的 `LimboKill.IDs` 按位置匹配 `LimboKill.Counts`。重复组只用第一次，零跳过，负值和缺省表示不限。每个列表最多 512 项，单键原始文本须短于 1023 字节。地图显式空 IDs 关闭该规则。默认影响本方，`LimboKill.AffectsHouse` 优先于旧名 `LimboKill.Affected`。Neutral 可以单列，非盟友中立方也可被 Enemies 命中。宿主在成功发射时按每方每组交付顺序扣除。缺少可选前缀时仍可使用原投送回调。只开放离线，不要求另一个 DLL。此项仅覆盖协议隐藏交付的撤销，N059 其余投送选项另计。

**P06 建筑生产进度**

通过 [yr.display.factory_bars v1](sdk/factory_bars.h) 为宿主提供 AudioVisual 下的 FactoryProgressDisplay、Offset、Pips、VisibleToHouses 与 ProgressDisplay.Buildings.PipsShape。规则先于地图，观察者绕过归属名单。普通主工厂取所属方生产槽，建筑与防御分开。宿主调用可选的 yr.production.progress v1；空闲不借用公共队列。万花镜已提供该服务。两种加载顺序、空闲槽位和卸载已通过联调。宿主沿用建筑后绘制及当前可见性判断。未接入核心建造阶段。配置和宿主、插件测试见 Phobos-x64 的 README 与引擎移植计划。

**P08 混乱目标筛选**

Phobos-x64 在规则或地图的 `[CombatDamage]` 解析 `BerzerkTargeting`，将允许开火的所属方类别压缩为四位掩码。宿主在 `TechnoClass::Can_Fire` 的混乱分支直接检查掩码和当前所属方关系，不依赖万花镜服务。规则只在配置阶段读取，掩码进入策略头、规则摘要、联机握手和原生录像校验；旧插件或宿主缺少该能力时保持原版。配置和验证见 Phobos-x64 的 README 与引擎移植计划。

**P05 变量与编号**

- Phobos.MapVariables v1 通过 [回调表](sdk/map_variables.h) 访问引擎管理的变量。地图动作、小队脚本与地图事件分别分派。Phobos 的小队脚本 18000–18071 不会占用万花镜的同号地图动作。吊运小队脚本仍预留 20000、20001，Phobos 分支突袭使用 20002、20003。编号清单见同级引擎的 modern/PHOBOS-EXTENSION.md。
- [10103 装载接口](sdk/team_load_api.h)在等待空中载具降落前查询可选的 Kaleidoscope.CarryallBoarding v1。它接收两个借用的 YR_TechnoRefV1，依次表示运输载具和乘员。仅 PENDING 可开始调度并结束本次执行。DECLINED 跳过这对对象，NATIVE 交回原生流程，后二者不得修改成员或队列。服务缺席时直接采用原生流程。Telescope-x64 尚未提供此服务，已用接口测试覆盖三种返回值。
- 地图规则版本 10 包括变量、地图动作、通用命令、权重、流程脚本及 [Phobos.TeamCombat v1](sdk/team_combat_api.h) 的攻击、移动和目标列表，另含 [Phobos.TeamRaid v1](sdk/team_raid_api.h) 的 20002、20003 及突袭条件。中间的 8,2 使用原生卸载。新增 [Phobos.AIConditions v1](sdk/ai_conditions_api.h)，包括嵌套条件、科技等级、国家科技线路与已选线路的同步。版本 11 额外要求上述登机服务。加载 [Phobos.MapEvents v1](sdk/map_events_api.h) 的组合对应版本 12 和 13，其中 13 启用登机服务。加载 [Phobos.MapStrike v1](sdk/strike_api.h) 后对应版本为 14 和 15，其中 15 启用特殊登机服务。继续加载 [Phobos.HouseActions v1](sdk/house_actions_api.h) 后对应版本为 16 和 17，其中 17 启用特殊登机服务。再加载 [Phobos.Mission v1](sdk/mission_api.h) 后对应版本为 18 和 19，其中 19 启用特殊登机服务。再加载 [Phobos.DropCrate v1](sdk/drop_crate_api.h) 后对应版本为 20 和 21，其中 21 启用特殊登机服务。再加载 [Phobos.Banner v1](sdk/banner_api.h) 后对应版本为 22 和 23，其中 23 启用特殊登机服务。再加载 [Phobos.BuildLimits v1](sdk/build_limits_api.h) 后对应版本为 24 和 25，其中 25 启用特殊登机服务。事件 601、602、604、605 和动作 500、505、506、513、600、606–610、800–802 不占用万花镜编号。开局规则摘要、原生录像和存档核对此项。万花镜其余玩法服务仍受各自会话限制。

**P06 建筑排队**

- Phobos 通过 [yr.production.queue v1](sdk/queue_policy.h) 读取 [General] BuildingProductionQueue。地图设置优先，缺少服务时维持单建筑订单。宿主在未录像的离线对局中把同一结果传给原生建筑队列和万花镜的派单服务，双方不单独解析开关。
- [Phobos.AirportExit v1](sdk/airport_exit.h) 提供机场 Jumpjet 出口偏移。支持地图覆盖和显式留空。产品 ExitCoord 优先，其次为建筑 JumpjetExitCoord 和 ExitCoord。宿主通过万花镜的 yr.production.dispatch 获取机场模式与白名单。真实 Jumpjet 保留 Unit 身份，原生模式使用机场生产进度，旧式双产线按 Production.Categories 取进度。旧式假飞机转换仍未接入。
- 万花镜的独立建筑可并行生产地面载具、地面步兵和普通 AircraftType。选中面板的编号进度按 Production.Categories 配置顺序读取，空闲槽不借用其他产线或共享工厂进度。默认进度取首个活动订单。载具和飞机作为移动生产者时只有一条独立产线。同型生产者多选时，生产提示保留 Phobos 的原文并追加各厂订单数与状态。原生主工厂仍保留普通页签。双端测试包含两种加载顺序、单独加载、卸载及地图覆盖。
- 独立建造场的建筑和防御共用一条生产线。公共订单与指定订单都遵守 Phobos 的 BuildingProductionQueue。关闭排队时只接受可立即开工的订单。成品由引擎绑定到对应建造场，放置失败保留，成功后才继续下一项。

**建造范围**

Phobos-x64 单独加载时通过 [Phobos.Adjacency v1](sdk/adjacency_api.h) 和 [yr.construction.providers v1](sdk/range_policy.h) 按待建建筑的 Adjacent 检查离线手动放置。未配置有效限制、也没有额外范围来源时沿用宿主判定。万花镜提供 yr.construction.range v1，阵营节的 Construction.AdjacentProvider 可改用周边建筑各自的范围，Construction.UnlimitedPlacement 优先。旧版未提供 Phobos.Adjacency 时仍可走原有双插件路径。建筑名单、施工状态和严格禁建距离见 [建筑邻接](README.md#p06-建筑邻接)。[yr.construction.extra_providers v1](sdk/range_extras.h) 允许步兵、载具、飞机和建筑以自身坐标额外提供范围，始终使用待建建筑的 Adjacent。范围填色仍待移植。离线手动放置时，[Phobos.ExtendedBuildingPlacing v1](sdk/placing_api.h) 可为主工厂和万花镜独立产线的已完工建筑安排让路。宿主按成品身份重查原产线，放置成功后由对应产线结算。Construction.PlaceFirst 的未付款地基不参与等待。v1 可选尾部为载具部署和 AI 主产线成品提供重试策略。旧版短表仍可处理手动放置，万花镜无需提供此服务。

**P04 共享接口**

- 引擎在插件绑定前发布 yr.techno.reader v1，Phobos 和万花镜可以共用 [只读对象引用](sdk/techno_ref_api.h)。检查返回值是否等于 YR_TECHNO_OK，离场返回 YR_TECHNO_LIMBO。引用、登记号和快照不得持久化或参与网络同步。原地转换保留身份，重新读取当前类型。
- Phobos.TechnoPolicy v1 在宿主共用的类型加载阶段解析五个基础类型开关，可选尾部还提供全局与弹头规则。P04 阶段存档、原生录像和启动器联机核对启用规则的语义，万花镜的生产、招募等服务仍单独限制在离线对局。当前未通过此接口发放协议建筑，也未开放跨插件写操作。
- [yr.simulation.v1](sdk/simulation_api.h) 可由两边共同查询。只有引擎明确授权的同步模拟回调能消耗场景随机数或提交延迟接管，普通帧通知和 UI 不能调用。未来移植时两边须使用同一套命令队列和随机流。

**P03 已接入的接口**

- Phobos 提供 `Phobos.Tooltips`、`Phobos.CameoOrder`、`Phobos.SelectedDisplay`、`Phobos.SWSidebar`、`Phobos.HUD` 和 `yr.text_action`。万花镜可提供 `Kaleidoscope.HUD` 与 `yr.cinema`。字幕未接管时仍显示原版消息。过场隐藏面板时暂停命中与快捷键响应。
- 万花镜通过 Kaleidoscope.HUD 提供隐藏状态和目标皮肤。yr.sidebar.yard_skin v1 负责建造场映射、地图动作、动画时钟和粒子。引擎只在 HUD 绘制开始时获取一次边界，Phobos 选中栏与超武侧栏共用。缺少万花镜时沿用本方素材。原生右侧生产栏和顶栏的整套换肤属于万花镜模块，仍待接入。
- 协议按钮同时要求 protocol_status 和 open_protocol。缺一项便隐藏，不伪造冷却或本地购买。WoD 的 21 项协议共 74 项建筑效果，待 P04 后接入同步选择、账户、冷却、QuerySuperWeaponAvailability 与 DeliverProtocolBuilding，再验证交付失败重试及幂等性。
- 宿主采用版本化 C 接口，插件分别注册、全部注册后才互相发现。按模块管理回调的有效期、注销和失败回滚。UI 通过只读快照、界面命令与资源句柄交互。影响模拟的交互等到 P04 加入同步命令、联机握手和存档校验后启用。禁止以地址猜测、扫描函数或强转 x86 对象的方式兼容。一个动作只有一个执行者，明确区分“未接管”“已处理”“拒绝”，避免重复结算。

| 对应批次 | Phobos 需要万花镜提供 | 万花镜需要 Phobos 提供或双方要约定 | 缺失与双端验收 |
| --- | --- | --- | --- |
| P02、P03 界面 | Sidebar_QueryYardSkin、DrawYardBand、SelectYardSkin、SelectFactoryTab、GetSelectedProtocolStatus、OpenSelectedProtocolButton、Cinematic_HideHud 和 ShowSubtitle | UIExt 控件、GetSelectedProtocolButton、类型说明和协议建筑交付 | 单侧可用时走既有按钮和皮肤。双侧测试选中栏、超武侧栏、换肤、过场、字幕和快捷键，协议只能响应一次 |
| P05 脚本 | Carryall_RequestBoarding、载荷查询 | 保留万花镜 20000 放下与 20001 吊起，以及 Phobos 20002 RaidApproach 与 20003 RaidCapture | 不重排旧图编号。缺模块时给出明确诊断。验证原版装载与扩展动作 |
| P06 生产 | QueryProducerProgress、QueryProducerFactory、Construction 系列、AirportJumpjetRoute、UsesAirportJumpjetExit、UsesMixedInfantryExit、AircraftMissionV1 | 建造身份别名、放置权限、机场产线能力与载具乘客规则 | 四页签走主工厂。建筑上方进度另查独立工厂。测试排队、取消、出口受阻、重试和出厂只结算一次 |
| P06、P07 状态 | BioReactorPassengerChanged、QueryBioReactorPowerDelta、Carryall 速度与载荷 | AE_Attach、AE_Detach、AE_CountActiveTypes、AE_TransferEffects、经验和乘客存活约定 | 区分 pAE 与 kAE 来源，覆盖乘客进出、死亡、转换、易主和读档 |
| P08、P09 模拟 | 驻军威胁和射程、PrefersAutoRetreat、水下策略、飞机任务 | QuerySuperWeaponAvailability、Flares_Engage、AI 建造选址和工厂所有权 | 验证与原有脚本同时启用时只派发一次，双方禁用顺序不改变结果 |
| P10 其他 | AchievementObserve、NavigationPerformanceAPI、RadiationPerformanceAPI | 回查可见性、信息面板、渲染和统计的隐式依赖 | 共用引擎能力去重后保留查询入口。检查单插件开销、双插件一致性和卸载后的引用 |

核对入口包括 Phobos-Mix/src/Interop、Ext/Techno/Body.Visuals.cpp、Ext/Sidebar/SelectedButton、Ext/Sidebar/SWSidebar、Ext/Script/Body.h，以及 Telescope/src/Interop、UI/Sidebar、Misc/CampaignCinematic.cpp、Modules/IndependentProduction 和 Features。此表用于安排双向联调。每批还要搜索双方的 GetProcAddress、DEFINE_EXPORT、版本探测与间接调用，记录单独运行、共同运行、版本不匹配和卸载重载的结果。只有实际双端通过的项目才标记为联动完成。

完整里程碑见同级引擎的 modern/PHOBOS-EXTENSION.md。
