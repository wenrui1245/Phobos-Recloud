# Phobos-x64

本批配套宿主使用存档 112、布局 0x640000A0、联机与原生回放协议 0x640700CF。请使用匹配的引擎和扩展新开游戏。

配套宿主保留超武、额外弹头和暴击动画列表中第 32 项之后的有效条目。全图引爆按弹头防重。克隆血量先在指定范围内抽取，再限制到 1 与单位最大生命之间。逐发开火坐标读到普通和精英都缺失为止。多格载具的合并尺寸无效时仍读取独立长宽。建筑警戒与射速随机区间反向时取首值。摇晃力度、光照分量与电弧细分不再沿用原先的 4、400 和 12 上限。

## 旧版配置兼容

- 弹头可分别设置 PreventCrewEscape、PreventPassengerEscape、PreventOccupantEscape。ForceTrack=yes 时使用 ForceTrack.Index 和相对位置 ForceTrack.Coord。IvanBomb.Detonate=yes 使用其 SameInvokerOnly、PenetratesTransport、PenetratesGarrison、AffectsParasite 和 AffectTypes 子键筛选附着炸弹。
- 单位的 NoAmmoWeapons 按顺序填写从 0 开始的槽号。弹量低于或等于 NoAmmoAmount 时生效。沿用旧版最后一个布尔条件，NoAmmoWeapons.IgnoreNeverUse=no 时回退 NoAmmoWeapon。
- [General] RallyPointAreaGuard 控制玩家出厂任务。飞机可用 IgnoreRallyPoint 忽略集结点。阵营的 SelectedInfo.Button 需要至少 7 帧，单位同名键可覆盖，按钮复用姿态和手动装填命令。
- [AudioVisual] UseSidebarRadarOffsetFix 控制雷达横向偏移。各阵营使用 Sidebar.RadarOffsetFix 覆盖默认值。

[第六阶段交接记录](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/phase6/README.md) · 2026-12-24 的交接基线为 W130，模拟配置为 `0x0006003400000074`。组合弹道的实机速度检查仍有差异。

**Phobos-x64 是为 ra2-decomp 原生 64 位引擎独立重写的扩展，与 [Phobos 官方项目](https://github.com/Phobos-developers/Phobos) 及其开发团队没有隶属关系。** 本分支由独立维护者开发和发布。

重写过程中借鉴了 Phobos 和 Phobos-Mix 的源代码，因此本分支沿用 [GNU GPL v3 或后续版本](LICENSE.md)（GPL-3.0-or-later）开源，并保留原作者和贡献者的版权声明。

本分支按模块适配 Phobos-Mix 的新增功能。原版和 Ares 修复由引擎维护。万花镜 Telescope 通过可选接口与本扩展协作。

[逐项移植清单](PORTING-CHECKLIST.md) · [服务和脚本编号核对表](PORTING-IDS.md) · [万花镜联动](TELESCOPE.md)

[YRpp-x64 SDK 协作入口](https://github.com/wenrui1245/Yuris-Revenge-x64/blob/modern/x64/modern/YRPP-X64-ECS-PLAN.md#协作入口) · [本地 SDK](sdk) · [已接入的通用工具](#s4-通用-sdk)

当前配套引擎的存档版本为 `108`、布局 `0x6400009C`，联机与回放协议为 `0x640700C7`，Phobos 模拟配置为 `0x0006003A0000008A`。请新开对局。下文早期批次的版本号只记录当时的验证环境。配置按主题汇总在联动包的《万花镜与 Phobos 配置手册》。

### 拦截落点和方向装甲

当 `PassThroughVehicles=no` 或 `PassThroughBuilding=no` 使物理弹道被载具或建筑拦下时，`Trajectory.TargetSnapDistance` 也作用于实际阻挡物。距离按三维计算，等于半径时仍吸附。设为 0 可关闭吸附，`Trajectory.Straight.PassThrough=yes` 也会跳过这一步。载具自己的方向装甲设置优先于 `[CombatDamage]` 的默认值，方向倍率与原版 Mix 一样按单精度保存，随后乘弹头倍率并计算最终伤害。

### 运输装填和发电修正

`[General] ReloadInTransport` 默认关闭，步兵或载具上的同名键可覆盖全局值。配套引擎负责在载体内按普通或空仓计时装弹。`InTransportInfantryAmmoFix` 继续处理原有的独立步兵情况，两条路径不重复装弹。发电策略与原生引擎一致，`PowerPlantEnhancer.Factor` 造成负额定量时，先算受损后的额定分量，再加固定增量。

### 高级驾驶

`Locomotor=AdvancedDrive` 或 `{4A582751-9839-11D1-B709-00A024DDAFD1}` 启用倒车、坡面过渡与可选悬浮。控制命令名为 `ReversingStance`，命令栏名为 `Reversing`。AI 退却时保留朝向判定结果，修正 Mix 末尾强制前进的行为。

`AdvancedDrive.DynamicSpeed=yes` 按类型启用四段加速、转弯保速、制动及独立坡速，默认关闭。原有 13 项配置仍走 `YR_PLAN_DRIVE`，新参数通过独立的 `YR_PLAN_DRIVE_DYNAMICS` 传递。宿主与 DLL 都能单独编译，类型只保留解析后的值。详见[参数解析](sdk/yrpp_drive_rules.hpp)与[移植清单](PORTING-CHECKLIST.md#p07)。

## 构建和运行

在 VS 2026 开发者终端进入本仓库，使用 v145 和 CMake 4.2 或更高版本。

```powershell
cmake --preset v145-x64
cmake --build --preset v145-x64
ctest --preset v145-x64
```

DLL 输出到 `build/v145-x64/Release/Phobos-x64.dll`。独立编译使用 [SDK 快照](sdk/extension.h)，无需引擎源码。运行需要支持 V2 及可选显示接口的 gamemd_x64.exe。禁止用它替换 Win32 游戏的 Phobos.dll。

`phobos-x64` 分支的推送与面向它的拉取请求共用[一条工作流](.github/workflows/native-x64.yml)。独立测试通过后可在该次运行中下载 `Phobos-x64-Release`，内含 DLL、SHA-256 校验值与许可证。引擎和万花镜的联合验证保留在本地。

如果引擎位于同级 ra2-decomp，先构建对应的 Release 引擎，再从本仓库执行下面的路径检查。换成独立游戏数据目录后去掉 `-CheckOnly` 可以启动。

```powershell
..\ra2-decomp\tools\start-phobos-x64.ps1 -GameDir $env:YR_GAME_DIR -PluginPath '.\build\v145-x64\Release\Phobos-x64.dll' -CheckOnly
```

引擎可通过 `cmake --preset v145-x64 -DYR_PHOBOS_DIR=../Phobos-x64` 显式启用联合构建。DLL 始终使用本仓库的 SDK，联合构建时输出到引擎 Release 目录。引擎内的测试链接真实宿主，独立测试从导出入口加载 DLL。修改接口时保持 V2 前缀和调用约定，更新 SDK 快照并分别跑两组测试。

## 进度

| 批次 | 功能 | 验收 |
| --- | --- | --- |
| P00 | 原生 DLL 启停及接口协商 | Release 通过 |
| P01 | 资金显示步长、电力差值、Weeds 计数 | 自动化通过，待实机 |
| P02 | 矿车、四页签生产进度、超武计时器排序与百分比 | 自动化通过，待实机 |
| P03 | 双向服务、SelectedDisplay、超武侧栏、协议按钮、换肤及字幕 | 第三批已接入，待实机与协议系统 |
| P04 | 类型规则、对象引用和同步基础 | 五项类型规则与受控基地车部署已接入存档、联机握手与原生录像校验，待实机验证 |
| P05 | 地图与小队脚本 | 整数变量、地图动作、10000–10017、10050–10061、10100–10105、12000–12002、14000–14004、16000–16005、[20002–20003](#p05-工程师突袭)、[AI 触发条件与科技线路](#p05-ai-触发条件与科技线路)、[所属方动作 606–610](#p05-所属方动作)、[地图存档与任务计时器](#p05-地图存档与任务计时器)、[死亡掉箱](#p05-死亡掉箱)、[地图横幅](#p05-地图横幅) 已接入，待实机 |
| P06 | 经济、建造与运输 | [建造限制组](#p06-建造限制组)、[建筑邻接](#p06-建筑邻接)、[建筑放置自动让路](#p06-建筑放置自动让路)、[建筑生产进度](#p06-建筑生产进度) 已接入，待实机 |
| P08 | 战斗与特殊能力 | [弹头不可击杀](#p08-弹头不可击杀)、[攻击移动忽略武器检查](#p08-攻击移动忽略武器检查)、[接近目标时停止](#p08-接近目标时停止)、[混乱目标筛选](#p08-混乱目标筛选)、[随机地图箱仅陆地](#p08-随机地图箱仅陆地)、[基地回血不散开](#p08-基地回血不散开)、[免费 MCV 与车辆箱上限](#p08-免费-mcv-与车辆箱上限)、[连发无延迟](#p08-连发无延迟)、[计时器暂停](#p08-计时器暂停)、[建筑路径点](#p08-建筑路径点)、[单位箱重抽概率](#p08-单位箱重抽概率)、[邻近墙体伤害](#p08-邻近墙体伤害)、[工程师修复](#p08-工程师修复)、[自伤放行](#p08-自伤放行)、[飞机开火保留乘客](#p08-飞机开火保留乘客)、[基地中心忽略类型](#p08-基地中心忽略类型)、[禁用目标选择提前返回](#p08-禁用目标选择提前返回)、[飞机租借状态覆盖](#p08-飞机租借状态覆盖)、[从自身位置自动索敌](#p08-从自身位置自动索敌)、[盖特降档重置](#p08-盖特降档重置)、[工厂与矿石精炼器供电](#p08-工厂与矿石精炼器供电)、[克隆设施供电](#p08-克隆设施供电)、[发电厂伤害系数](#p08-发电厂伤害系数) 已接入，待实机 |
| P07、P09–P10 | 对象效果、AI、环境与发布 | 后续批次 |

- 同级引擎仓库的 modern/PHOBOS-EXTENSION.md 保留各批次接点、配置示例和回归记录。
- [万花镜联动清单](TELESCOPE.md) 记录两个方向的接口和兼容要求。可通过 -CompanionPaths 附加同级 Telescope-x64 构建的 Kaleidoscope-x64.dll，单独使用 Phobos 时留空。
- [插件源代码](src/sidebar.cpp)、[独立回归](tests/standalone.cpp) 和 [宿主回归](tests/check.cpp)。

## P03 配置和验证

- 规则 [General] 的 `SetTabBySelectingFactory=yes` 启用选中己方工厂切页，默认关闭。各建筑节可用 `SetTabBySelecting=0` 至 `5` 指定目标，地图覆盖规则，负数恢复自动判断。在原生四分类下，船厂和机场自动选载具页，显式指定 4 或 5 则不切换。万花镜六分类可用时分别选舰船和飞机页，建造场换肤优先。宿主在载入规则时复用建筑类型遍历，只保留显式指定的页码。选择时只按类型编号查询，不扫描对象或重读 INI。旧版宿主继续使用 Phobos.HUD v1 原前缀。

- RA2MD.INI 的 [Phobos] 支持 SelectedDisplay.Enable、SelectedDisplay.Expand、SelectedDisplay.MaxCameo 和 SuperWeaponSidebar.RequiredSignificance。单选支持生命、弹药、载员和储矿。多选支持分组、滚动和筛选。
- UIMD.INI 的 [Sidebar] 支持 SuperWeaponSidebar 及其 Pyramid、Interval、LeftOffset、CameoHeight、Max、MaxColumns 子项。各阵营的 SelectedInfo.* 和 SuperWeaponSidebar.*PCX 从规则读取。协议按钮素材由 [Sidebar] 的 SelectedDisplay.ProtocolButton 和 SelectedDisplay.ProtocolButtonPalette 提供，按钮还依赖万花镜的协议服务。
- [GlobalControls] 的 SuperWeaponSidebarKeysEnabled 和 ToggleSuperWeaponSidebarKeyEnabled 控制注册，快捷键沿用 KeyboardMD.ini 的 FireTacticalSW1 至 FireTacticalSW10 和 Toggle Super Weapon Sidebar。就绪时首列前十项显示绑定键。键名超过 58 像素或未绑定时保留状态文字。
- 载入页背景属于引擎资源接口。1920×1080、3840×2160 的 8 位 PCX 走页面路径，100 像素仅约束选中信息栏面板高度。详见引擎移植计划。

### 图标提示与排列

- UIMD.INI 的 [ToolTips] 支持 ExtendedToolTips、AnchoredToolTips、MaxWidth、CostLabel、PowerLabel、TimeLabel。标签读取 CSF，缺省使用 $、⚡、⌚。RA2MD.INI 的 [Phobos] 支持 ToolTipDescriptions、RealTimeTimers 和 RealTimeTimers.Adaptive。
- 单位及超武节的 UIDescription 指向 CSF。单位的 UIDescription.Unbuildable 在引擎判定禁止建造时附加，不针对普通队列忙碌。地图同名键优先，<none> 可取消说明。显示内容最长 4095 个 UTF-16 代码单元，实际高度受战场视口限制。
- [AudioVisual] 或阵营节可设置 ToolTip.Background.Color、ToolTip.Background.Opacity，阵营值优先。在 RA2MD.INI 的 [Phobos] 开启 ToolTipBlur=yes，再在规则的 [AudioVisual] 或阵营节设置 ToolTip.Background.BlurSize（0 到 64，默认 0）。WoD 各阵营使用 0.75。仅模糊半透明提示框下面的区域，DX11 和软件渲染允许少量色差。旧版插件和无法分配局部纹理时保留背景着色。扩展超武次数和护盾读数待补。
- 在类型节用 CameoPriority 指定优先级，高值在前。CameoPriority.Houses 命中当前国家时优先。[General] SortCameoByName=yes 在原生同级比较时先比较内部 Name，结果相同沿用 UIName。

### 建造场换肤

配合新版 Kaleidoscope-x64.dll 时，Phobos 选中栏、超武侧栏和提示框读取目标阵营的素材或样式。选中栏和超武侧栏共用从上向下的过渡和粒子。缺少配套插件时沿用本方显示。此处不含右侧原生生产栏和顶栏。

- 规则 [General] 的 Sidebar.YardSkinTransition 默认开启。Sidebar.YardSkinPrimaryOnly 默认为 no，选中己方建造场触发。改成 yes 后仅手动设为主要时触发。Sidebar.YardSkinDuration 以毫秒计，默认 1400，范围 250 到 5000。
- 在 [AI] 的 BuildConst 登记建造场，再在 [Sidebar.YardSkins] 用建筑 ID 指定从 0 开始的阵营序号。GACNST、NACNST、YACNST、MACNST 默认对应 0 到 3。各阵营节的 Sidebar.YardSkinColor 取目标阵营 RGB，例如 40,146,255。地图同名配置优先。
- 地图动作 18040 的 Param3 指定目标阵营，-1 恢复本方。例如 18040,0,0,1,0,0,0,A 切到序号 1。连续发起时完成当前切换后处理最后一个有效请求。该动作只影响本地显示。

### 选中信息

单位节可填写 SelectedInfo.UpperType、BelowType、CameoType 及对应的 UpperIndex、BelowIndex、CameoIndex，所有键都使用 SelectedInfo. 前缀。支持 Health、Ammo、Passengers、Storage、Tiberium、MindControl、Spawns、Experience、Occupants、GattlingStage、ROF、Reload、SpawnTimer、GattlingTimer、ProduceCash、SuperWeapon、IronCurtain、TemporalLife 和 FactoryProcess。计时数据取自原生计时器，无法取得总时长时显示占位。SuperWeapon 使用原生两个槽位。Art 图像节可填写 CameoPCX.SelectedInfo，图像为 60×48 的 PCX。

### 选中与部署

在 ra2md.ini 的 [Phobos] 节，`PrioritySelectionFiltering` 与 `PriorityDeployFiltering` 分别控制框选和部署优先级，默认都为 yes。选中闪烁还需启用 `ShowFlashOnSelecting`（默认 no），并在规则 [AudioVisual] 填写正数 `SelectionFlashDuration`。

以下为 rulesmd.ini 的可选设置。地图同名键优先。

- 类型节 `LowSelectionPriority=yes` 仅在同一选框内有其他可选的普通优先级对象时生效。单独框选低优先级对象仍可选中。
- [General] 的 `BuildingTypeSelectable=yes` 允许建筑同型选择，保留所属方、禁选和当前状态检查。默认 no。
- 混选部署时，类型节 `HighDeployPriority=yes` 优先于普通类型，普通类型优先于 `LowDeployPriority=yes`。全部为低优先级时可以一起部署。比较范围包括选区中不能部署的类型。两个标签默认 no，请勿同时启用。
- 类型节 `DeployForbidTypes=TYPE1,TYPE2` 禁止本类型与列出的类型混选时部署。关闭部署优先级仍执行禁配，单选不受影响。万花镜的路径点预览和点击沿用同一结果。
- [General] 的 `SetTabBySelectingFactory=yes` 打开选厂切页，建筑节 `SetTabBySelecting` 可指定页签。使用宿主当前的四页或六页布局。

这些规则在场景配置时读取。缺少服务或字段时相应功能采用原有行为。当前按离线非录像路径验证。配套引擎存档格式 59、布局 0x6400005b，须新开对局。

## P04 类型规则与存档兼容性

使用新版 gamemd_x64.exe 和 Phobos-x64.dll，在战役或遭遇战的类型节内配置。五个开关默认均为 no，地图同名键优先，显式 no 可取消规则中的 yes。这五项开关在存档中保存最终生效值，修改 INI 后读档仍沿用原值。未启用规则的存档继续保持关闭。其他功能仍需保留原有规则和地图。

**兼容性**　请配套更新宿主和 DLL。x64 存档格式 15、布局 0x6400002F，旧 x64 档不兼容。读取含此规则的存档需要支持同一语义版本的 Phobos。启动器联机所有参与者应使用协议 0x64010013，相同规则能力和相同的地图最终规则。双方都未加载插件也可通过。原生 RECORD.BIN 在播放前校验插件和规则，旧版录像不兼容。本批未增加录制按钮，也未更改启动器 ReplayFile。

| 标签 | 生效范围 |
| --- | --- |
| NoManualMove | 禁止玩家手动移动。可收起建筑不会因移动指令自动打包，工厂仍可设置集结点。 |
| NoAutoFire.AI | 阻止非人类控制的单位自动搜索目标。人类仍使用原有 NoAutoFire。 |
| NoManualEject | 载具跳过部署时的乘客卸载分支。脚本 8 也走这个分支，同样受影响。 |
| Deploy.SkipPassengerUnload | 载具部署时跳过乘客卸载，保留其他部署动作。WoD 的 SHAD_Hover、HIND_Hover、AV14_Hover 使用此项。 |
| Deploy.NoPassenger | 载具空载时允许执行其他部署动作。已开始卸载时仍完成关门流程。 |

示例沿用 WoD 单位名，已有同名节时把键写入原节。

```ini
[QLTKE]
NoManualMove=yes

[SHAD_Hover]
Deploy.SkipPassengerUnload=true
```

### N001 附加效果

共享的 `[AETypes]` 支持启动器的联机、录制与 .yrrp 回放。各端模拟扩展和规则必须一致，扩展加载顺序可不同。只有已支持同步的触发入口生效。两张私有旧表不进入统一 AE 的同步登记。

同一效果 ID 只注册一次。下例的 Fast 仅使用 Phobos 倍率，FrostArmor 还使用万花镜的冻结模块。两者可以写在一个列表中。每个 FrostArmor 层只计一次，刷新、按来源移除和到期都作用于整层。单独加载 Phobos 时仍有两个倍率。

```ini
[AETypes]
1001=Fast
1002=FrostArmor

[Fast]
Duration=90
SpeedMultiplier=150%

[FrostArmor]
Duration=60
Freeze.Enable=yes
ArmorMultiplier=150%

[AP]
AE.AttachTypes=Fast,FrostArmor
```

支持用 `AE.` 缩写已实现的 `AttachEffect.` 绑定，包括 `Passenger.AE.AttachTypes`、`AE.RemoveTypes`、`AE.RequiredTypes` 和 `AE.DisallowedTypes`。同层短键优先，地图显式值优先于规则，清空地图键值可以取消对应列表。`[AETypes]` 的自带效果默认不自动重挂，需要循环时设置 `AE.Delays`。`Delay.Init` 在持续期开始前等待，绑定中正的 `AE.InitialDelays` 可覆盖它。两张旧表同名不会自动合并，迁移时只把希望共享的 ID 加入 `[AETypes]`。

未录像离线对局通过 `phobos.attach_effect` 读取 `[AttachEffectTypes]`。宿主保存每个对象实际持有的效果、来源和计时器。Phobos 可单独使用，万花镜的 `LowHP.*` 可经同一个宿主接口挂接、摘除效果。缺少兼容服务时关闭这条联动。

配合 R6 宿主时，结算死亡的单位立即停止提供共享 AE 倍率和生效类型数。坠落动画不会延长效果。活乘客装入运输机时保留效果，离舱时无需重复授予。需要基地供电的效果在停电期间暂停加成，持续期继续计算，恢复供电后只恢复尚未到期的层。

支持单位自带、乘客赋予、弹头增删、武器条件和叠加控制。生效期间可改变火力、条件护甲、实际武器射程与暴击概率，也可触发反伤、吸血、死亡报复及到期武器。挂载动画、着色、尾迹和缩放随实例更新。详见 [AE 标签核对表](AE-PORT-AUDIT.md)。

加载规则时分别枚举规则和地图中的注册键一次，建立效果及分组索引。成员批量转移时只核对变动载具的乘客，防止漏掉同一批中的来源更换。属性读取使用对象本身的合计值，静态效果在挂摘、到期或读档后重算。供电或动态丢弃条件依赖当前帧状态，只核对有这些条件的对象自身的效果，不扫描地图。未持有效果且没有低血规则的对象无需分配效果表。

### 弹头暴击与附加效果

弹头可以独立暴击。下面的 `MyWarhead` 有 20% 概率额外造成 13 点基础伤害。攻击者持有 `MyFocus` 时变为 `20% × 1.5 + 10% = 40%`。额外伤害仍经过所用弹头的伤害结算。示例中的单位、弹头换成已有 ID，将各键并入 `rulesmd.ini` 中的对应段，注册表使用空闲编号。

```ini
[MyWarhead]
Crit.Chance=20%
Crit.ExtraDamage=13
Crit.AffectsHouse=enemies
Crit.ApplyChancePerTarget=no
ApplyPerTargetEffectsOnDetonate=yes

[AttachEffectTypes]
1003=MyFocus

[MyFocus]
Duration=150
Crit.Multiplier=1.5
Crit.ExtraChance=10%
Crit.AllowWarheads=MyWarhead

[MyUnit]
AttachEffect.AttachTypes=MyFocus
```

- `Crit.Chance` 默认 0。保留额外伤害、二次弹头或动画定义时，AE 仍可把零概率提高。`Crit.AllowWarheads`、`Crit.DisallowWarheads` 都匹配原弹头，排除列表优先。对拥有 `CritChance` 升级能力的射手先应用 `VeteranCritChance`，然后乘各层非负倍率，最后加各层 `Crit.ExtraChance`。
- `ApplyPerTargetEffectsOnDetonate=yes` 在爆炸阶段处理。`Crit.ApplyChancePerTarget=no` 让同一次爆炸共用一次概率抽样，设为 `yes` 则每个目标独立抽样。`ApplyPerTargetEffectsOnDetonate=no` 改走直接受击入口，同一击不重复触发。`Crit.SuppressWhenIntercepted=yes` 可在弹体被拦截时抑制爆炸暴击。
- `Crit.AffectsHouse` 和 `Crit.AffectsTarget` 过滤阵营、地形和目标类别。沿用 Mix 的非独立飞机分类，`units` 包含飞机。生命比例须大于 `Crit.AffectsAbovePercent`、小于等于 `Crit.AffectsBelowPercent`，默认范围为 `(0%, 100%]`。单位 `ImmuneToCrit=yes`、生效的 `CritImmune` 升级能力或免疫暴击的活动护盾可阻止暴击。
- `Crit.ExtraDamage.ApplyFirepowerMult=yes` 将发射时的火力倍率用于额外伤害。省略 `Crit.Warhead` 时用原弹头直接结算。指定其他弹头后，`Crit.Warhead.FullDetonation=yes` 默认走完整引爆，`no` 走范围伤害。引擎拦截同一暴击链中的自引用和循环引用。
- `Crit.AnimList` 选择暴击动画，可用 `Crit.AnimList.PickRandom`、`Crit.AnimList.CreateAll` 控制随机或全部播放。`Crit.AnimOnAffectedTargets=yes` 改在受影响目标处播放。`Crit.ActiveChanceAnims` 由有效概率大于零触发，播放该动画不代表暴击成功。
- 兼容 `Crit.Affects`、`Crit.AffectsHouses`、`Crit.AffectAbovePercent`、`Crit.AffectBelowPercent`，同段以现行拼写优先。

本批配套引擎的存档格式为 95，布局为 `0x6400008E`，联机与回放协议为 `0x640700B1`。请使用同批构建开新局。旧存档无法直接载入。

## P05 地图与小队脚本共用变量

地图里的 `[VariableNames]` 定义局部变量，规则文件同名节定义全局变量。写法为 `编号=名称,初值`，未填初值时为 0。两种作用域可以使用相同编号。只占用已声明的条目，支持高编号和负数值。每个文件中已有同名节时合并键值。

例如在规则文件中声明任务限额，在地图中记录完成数。以下是已有触发器和脚本的行示例，填写时替换为地图中的真实 ID。

```ini
; 规则文件
[VariableNames]
512=Quota,3
```

```ini
; 地图文件
[VariableNames]
1234=Completed,7

[Events]
P5TEST=1,524,2,1234,512

[Actions]
P5TEST=2,504,0,1234,2,512,0,1,A,501,0,1234,1,-2,0,0,A

[P5ORDERS]
0=18001,132306
1=18049,33555666
```

事件 524 判断局部 1234 是否大于全局 512。条件成立后，动作 504 减去全局值 3，动作 501 再加 −2，完成数从 7 降至 2。若再执行示例小队脚本，两步分别加 2、加全局变量 512 的值，结果回到 7。示例没有自动绑定触发器和小队。

**事件**　格式为 `事件号,2,左侧变量编号,右侧常量或编号`。每组由起始号依次加 0 至 5，分别为大于、小于、等于、大于等于、小于等于、按位与非零。变量缺失时条件不成立。

| 左侧 | 右侧常量 | 右侧局部变量 | 右侧全局变量 |
| --- | --- | --- | --- |
| 局部变量 | 500 | 512 | 524 |
| 全局变量 | 506 | 518 | 530 |

**动作**　作用域 0 为局部，1 为全局。表中仅列单条动作，整行最前面还要写动作数。

| 单条格式 | 效果 |
| --- | --- |
| `501,0,编号,运算,常量,作用域,0,A` | 用常量修改变量 |
| `502,0,编号,下限,上限,作用域,0,A` | 使用场景随机数，含上下限，反向区间会交换 |
| `503,0,编号,作用域,0,0,0,A` | 在游戏消息中显示该整数 |
| `504,0,编号,运算,来源编号,目标作用域,来源作用域,A` | 用另一个变量修改目标 |

**小队脚本**　编号等于下表起始号加运算号。参数等于 `目标编号 + 65536 × 常量或来源编号`，两部分均按 Mix 源码取无符号 16 位值，范围 0 至 65535。合并结果超过 2147483647 时减去 4294967296 写作有符号整数。直接使用负常量时可用动作 501。

| 目标 | 常量 | 局部来源 | 全局来源 |
| --- | --- | --- | --- |
| 局部变量 | 18000 | 18024 | 18048 |
| 全局变量 | 18012 | 18036 | 18060 |

运算号 0 至 11 依次为赋值、加、减、乘、整数除法、取余、左移、算术右移、对目标按位取反、异或、按位或、按位与。加减乘保留低 32 位。变量缺失、除零、最小整数除以 −1 或对 −1 取余、移位量超出 0 至 31、随机区间上下限之差达到 2147483647 时保持原值，小队仍继续执行。原版布尔读写可访问已声明的整数，非零为真，写入时置 0 或 1。

存档保留局部、全局和战役重试时继承的全局值。读档需要相同版本的变量服务。此版本未移植将变量另存为外部 INI、横幅或任务计时器的功能。

## P05 小队命令与地图动作

脚本 `24,索引` 使用 EVA 条目本身的类型与优先级。小队规则可用时请求播放，随后立即进入下一步。负值、越界、无音频或缺少服务均不会卡住小队。

以下写法用于小队引用的脚本节。脚本按行推进，保持原有编号。示例让已编好的运输队装载、集结并短时警戒。飞机补弹可以单独作为下一轮出击前的一步。

```ini
[P5Convoy]
Name=Convoy
0=10103,0
1=10102,8
2=10100,15

[P5Reload]
Name=Wait for reload
0=10101,0
```

| 脚本 | 行为 |
| --- | --- |
| `10100,N` | 入步时下达一次区域警戒，经过 N 秒继续。每秒按 15 个模拟刻计算。0 立即继续 |
| `10101,0` | 等待需要机场的飞机和可自行补弹的地面单位满弹。一次通知全部缺弹飞机。已排队进场、正在进场或停稳的飞机保留当前流程 |
| `10102,N` | 以已就绪成员或飞机中 LeadershipRating 最高者为中心，同分取队列中靠前者。首次选出队长后使用并清除 12001 指定的距离，未指定则使用 CloseEnough。0 等到到齐，正数维持指定秒数，负数跳过。空弹且依赖机场的飞机先返场，无队长时继续 |
| `10103,0` | 按小队顺序装载，检查乘客名单、体积限制和剩余载荷。每次最多新增一次登机请求。普通空中运输机需要先降落。没有合适的载具或乘员时继续 |

10102 会跳过舱内和已离场成员，附近正在攻击的队员可继续作战。10103 为万花镜预留了[吊运机登机接口](TELESCOPE.md#p05-变量与编号)。目前 Telescope-x64 尚未提供特殊登机调度，普通载具使用原生进入命令。

以下每行是 [Actions] 的一条动作，整行开头还要写动作数。与同号的变量比较事件分别解析。

| 示例 | 行为 |
| --- | --- |
| `510,0,0,1,0,0,0,A` | 允许基地车重新收起。将第 4 项改为 0 可关闭，已接受的收起命令仍完成 |
| `511,-10,NACNST,0,0,0,0,H` | 让国家索引 0 的符合条件的 NACNST 收起后前往航点 H。支持多人席位。建筑名可用 `<All>`，第 2 项可读 10 或 -10 |
| `512,0,0,1,0,0,0,A` | 让当前载具数组索引 1 的车辆跟随关联此触发器的载具。多个关联时取最后一个有效的前车。越界和环链不会拆掉旧连接 |
| `611,4,ALL02T.MAP,0,0,0,0,A` | 战役中同时修改 NextScenario 与 AltNextScenario。沿用原生选关流程，直接跳转需配置 [Basic] SkipMapSelect=yes。0 或超过 31 字节的名称不改变路线 |

511 只对当前可收起且配置了 UndeploysInto 的建筑下令。建造场还受 `MCVRedeploy` 和心控状态限制；启用[受控基地车部署](#p06-受控基地车部署)后，心控不再单独阻止动作 511。`LimboDelivery` 尚未接入。收起后出车和移动由原生游戏处理。

## P05 超时空、维修和流程控制

| 小队脚本 | 参数与行为 |
| --- | --- |
| `10104,N` | 使用超时空传送仪把小队送到敌方基地附近。目标距离为 [General] AISafeDistance 加 N 格，N 可以为负。按队长移动类型在附近找落点 |
| `10105,N` | 工程师修复航点 N 上的可维修建筑。支持友方受损建筑、可恢复废墟、损坏桥梁的维修小屋和符合条件的中立驻军楼。无工程师或没有合法目标时继续 |
| `14001,N` / `14002,N` | 给第一条关联当前小队类型的 AI 触发增加或扣除 N 点权重，限制在对应触发的最小值与最大值之间。N ≤ 0 时分别采用 AITriggerSuccessWeightDelta 的绝对值和 AITriggerFailureWeightDelta 原值 |
| `14003,0` | 取消当前小队由 `49,0` 等指令登记的成功标记，不撤销已经结算的权重 |
| `16000,N` | 每 N 秒中断并重新执行当时所在的脚本行，直到关闭或替换计时器 |
| `16001,N` | N 秒后中断当时所在的脚本行，继续它的下一行，仅生效一次 |
| `16002,0` | 关闭跳转计时器。16000 和 16001 的 N ≤ 0 也会关闭。每秒按 15 个模拟刻计算 |
| `16003,N` | 以 N% 的概率跳过紧随其后的一行。0 和 100 也会各抽一次场景随机数 |
| `16004,N` | 从 [AIScriptsList] 中的第 N 组随机选择一条脚本，保存当前返回位置。组号从 0 开始，允许嵌套 |
| `16005,0` | 回到最近一次调用者，从 16004 后一行继续。没有调用者时继续当前脚本 |

**超武选择**　10104 优先读取地图和规则里的 [General] AIChronoSphereSW、AIChronoWarpSW。指定前者且未指定后者时先尝试 SW.PostDependent，其他缺项回退到注册表中最后一个对应类型的超武。当前仅接入 10104，原有 56、57 沿用引擎逻辑。未达 AIMinorSuperReadyPercent、断电或无合法敌方基地时跳过。达到阈值后等待充满。以 WoD 的 AISafeDistance=34 和 AIMinorSuperReadyPercent=.7 为例，`10104,-4` 会尝试在距敌方基地中心约 30 格处落地，已充能 70% 时就愿意等待。

**随机脚本示例**　在 rulesmd.ini 声明可选组，脚本本身仍需在 aimd.ini 或地图的 [ScriptTypes] 中注册。组号取声明顺序，键名可自定。地图同名键覆盖原组，新键追加。重复 ID 保留多份抽签机会。选中错误 ID 或空脚本时继续原脚本，空组不抽签。

```ini
[AIScriptsList]
Patrol=P5Short,P5Short,P5Long

[P5Main]
Name=Patrol cycle
0=16004,0
1=10102,5
2=6,1

[P5Short]
Name=Short guard
0=10100,10
1=16005,0

[P5Long]
Name=Long guard
0=10100,25
1=16005,0
```

子脚本需要显式写 16005。跳转计时器属于整个小队，跨越脚本切换，普通动作提前结束时仍会继续计时。要限定某个动作的最长执行时间，可按 `16001,30`、`10105,7`、`16002,0` 的顺序编排。

## P05 攻击、移动与目标选择

脚本写在 aimd.ini 或地图的脚本节。第二个参数有两种含义。按类别选敌时用 1 到 40 的目标编号，按清单选敌时用 [AITargetTypes] 里从 0 开始的组序号。

| 选择方式 | 近处反复 | 近处单次 | 远处反复 | 远处单次 |
|---|---|---|---|---|
| 目标类别 | 10000 | 10001 | 10005 | 10006 |
| 类型清单 | 10002 | 10003 | 10007 | 10008 |
| 清单内随机一种 | 10004 | — | 10009 | — |
| 类别按威胁排序 | 10010 | 10011 | 10014 | 10015 |
| 清单按威胁排序 | 10012 | 10013 | 10016 | 10017 |

单次攻击在本队击杀指定目标后完成。第三方击杀或目标失效时重新搜索。反复攻击持续到没有合适目标或小队不能继续作战。按威胁排序会计入距离、伤势、特殊威胁、敌对关系及预计生命值，近处取分数最高者，远处按 Mix 算法取最低者。随机命令按符合条件的对象抽取类型，再按距离选该类型中的一个目标，持有目标时不重复抽取。

| 移动目标 | 最近敌方 | 最近友方 | 最远敌方 | 最远友方 |
|---|---|---|---|---|
| 类别 | 10050 | 10053 | 10056 | 10059 |
| 清单 | 10051 | 10054 | 10057 | 10060 |
| 清单内随机一种 | 10052 | 10055 | 10058 | 10061 |

| 准备动作 | 参数和作用 |
|---|---|
| 12000,N | 没找到目标时每 30 个模拟刻再试一次，最多重试 N 次，N≤0 时一直等。找到目标即清除。无效编号直接跳过 |
| 12001,N | 下一次移动或 10102 集结的到达半径，单位为格。N≤0 使用 CloseEnough |
| 12002,N | 下一次移动由队长抵达（0）、任意一人抵达（1）或全部可行动队员抵达（2）结束 |
| 14000,N | 本队下次击杀指定目标时给关联触发器加 N 点权重，只结算一次，受触发器上下限约束。仅正数有效 |
| 14004,N | 本方全体小队的扩展攻击和对敌移动是否只找首要敌人。-1 恢复各小队 OnlyTargetHouseEnemy，0 关闭，1 打开，2 在执行时随机决定一次 |

常用类别有 1 任意非中立敌方目标、2 普通建筑、4 步兵、9 发电设施、11 可占领科技建筑、22 雷达或间谍卫星、37 损坏桥梁的维修小屋。完整分类见引擎的 modern/game/extensions/team_masks.cpp。类别 0 无效。地图可按键替换规则中的清单或追加新组。忽略未知类型，保留空组位置。

```ini
; rulesmd.ini 或地图
[AITargetTypes]
Oil=CAOILD,CAOILD_AI1
Airfield=CAAIRP

; aimd.ini 中的工程师小队，示例假设 Oil 是首组
[CaptureOil]
0=12000,2
1=10003,0
2=49,0

; 飞机等装填后，单次攻击最近的可打击敌人
[AirStrike]
0=10101,0
1=10001,1
2=49,0
```

## P05 工程师突袭

工程师突袭供非战役对局中存活的电脑玩家使用。被动阵营不参与。以下两项须同时生效，地图可单独覆盖其中一项。曙光之战已在 rulesmod.ini 开启突袭，在 SmartAI.ini 提供 Assisted。已有同名节时请合并键值。

```ini
[AI]
AI.System.Mode=Assisted
AI.Strategy.CaptureRaids=yes
```

**触发条件**　以下使用曙光之战的美军条目。aimd.ini 的 [AITriggerTypes] 已有 WODRAIDGAM，规则中以同名节绑定条件。其余六组可按各自的运输载具和工程师替换 Object。

```ini
[Conditions]
WODRAIDCAM=WODRAIDCAM

[Subtype]
WODRAID_ON=WODRAID_ON
WODRAIDPAMFV=WODRAIDPAMFV
WODRAIDPENGINEER=WODRAIDPENGINEER

[WODRAIDGAM]
Conditions=WODRAIDCAM
RespectTechLevel=yes

[WODRAIDCAM]
Type=All
Subtype=WODRAID_ON,WODRAIDPAMFV,WODRAIDPENGINEER

[WODRAID_ON]
Type=CaptureRaids
House=Self
Value=yes

[WODRAIDPAMFV]
Type=Prerequisite
House=Self
Object=AMFV
Value=yes

[WODRAIDPENGINEER]
Type=Prerequisite
House=Self
Object=ENGINEER
Value=yes
```

CaptureRaids 可以单独注册，也能与其他条件任意组合。注册方式、科技等级与地图覆盖规则见下节。

**小队脚本**　曙光之战已有以下定义，保留 20000、20001 给万花镜。

```ini
[WODRAIDSC]
Name=Engineer transport raid
0=10103,0
1=20002,0
2=8,2
3=20003,0
4=49,0
```

1. 10103 装载乘客。20002 让载有乘员的运输单位前往主敌基地 32 格内、已经发现且可占领的敌方生产建筑或登记的科技建筑。地面载具检查通行区域。
2. 运输单位进入目标 5 格内并离开建筑占地后，原生 8,2 负责卸载并释放运输单位。
3. 20003 仅让 12 格内下车的己方工程师占领原目标。目标失效或已归友方时停止。途中存档会保存目标及进度。
4. 接近和占领各最多等待 1200 个逻辑帧，每 20 帧复核一次。49 仍由脚本自行标记成功，不能据此判断建筑已经易主。占领后自动修筑碉堡属于后续 AI 建造规划。

## P05 AI 触发条件与科技线路

**科技等级**　在规则或地图的现有 [AI] 节加入以下键，对全部 AI 触发生效。默认关闭。

```ini
[AI]
AITrigger.RespectTechLevel=yes
```

开启后还会检查 aimd.ini 中 [AITriggerTypes] 第四列的原始科技等级。全局开启时单条 RespectTechLevel=no 无法豁免。仅想限制某几条时，关闭全局选项，在触发同名节写 RespectTechLevel=yes。TechLevel.Min 默认为 0，TechLevel.Max 默认为 -1，表示无上限。上下界均包含端点。原版特遣部队科技要求依然生效。

**命名条件**　下例要求 AI 已经选中工业线，电力充足，并且满足资金至少 3000 或敌方已经拥有重工厂之一。将 ExampleTrigger 换成实际 AITriggerTypes 的注册名。把各键并入已有节，避免注册槽重复。

```ini
[ExampleTrigger]
Conditions=IndustrialAttack
TechLevel.Min=5
TechLevel.Max=10

[Conditions]
ExampleRoot=IndustrialAttack

[Subtype]
ExamplePath=Industrial
ExamplePower=Powered
ExampleAny=Opportunity
ExampleCash=Reserve
ExampleEnemy=EnemyFactory

[IndustrialAttack]
Type=All
Subtype=Industrial,Powered,Opportunity

[Industrial]
Type=TechRoute
House=Self
Route=Industry

[Powered]
Type=LowPower
Value=no

[Opportunity]
Type=Any
Subtype=Reserve,EnemyFactory

[Reserve]
Type=Money
Operator=>=
Value=3000

[EnemyFactory]
Type=Count
House=Enemy
Object=GAWEAP
Operator=>=
Value=1
```

根条件须在 [Conditions] 注册。被其他条件引用的节点须在 [Subtype] 注册，同一节点可在两处注册。All 要求全部成立，Any 要求至少一项成立，Not 只能有一个子项。最多 128 层，叶子计一层。循环、未知注册名、无效类型或参数会使相关触发失效。地图按同名键覆盖规则，Conditions=<none> 恢复原生主条件。

命名条件替换原版的主判断。难度、阵营、科技等级、生产资格、组队与数量限制仍生效。仅设置等级时保留原生主判断。House 可取 Self（默认）、Enemy 或 Neutral。数值判断支持 `<`、`<=`、`==`、`>=`（默认）、`>`、`!=`，布尔 Value 默认 yes。

| Type | 参数与含义 |
| --- | --- |
| Count | Object 为单位或建筑，Value 为非负整数。用原生在场计数，升级件按已安装数量计算 |
| Prerequisite | Object 对应的建造前提是否满足，含 Ares 前提 |
| Money | Value 与可用资金比较 |
| PowerSurplus | Value 与发电减耗电的差额比较，可以为负 |
| LowPower | Value 表示是否缺电 |
| SuperWeapon | Object 为超武注册名，Value 为 0 到 100 的充能百分比。未授予时判断失败 |
| TechRoute | Route 为已注册的科技线路。未选线时判断失败 |
| CaptureRaids | Value 判断该所属方当前是否允许工程师突袭 |

**科技线路**　曙光之战苏俄已有如下设置，保留现有 Electric 和 Industry 节的完整 Buildings 清单。NARADR 在两条线路上均可用。

```ini
[AITechRoutes]
0=Electric
1=Industry

[Russians]
AI.TechRoutes=Electric,Industry
AI.TechRouteChances=60%,40%
```

每条线路用同名节的 Buildings 指定建筑白名单，含共用建筑和升级件。PlaceBuilding.Extra=yes 时，OnLand、OnWater 变体继承主建筑的线路资格。白名单只缩小 AI 候选范围，仍需满足建造前提。玩家不受限制，已拥有的建筑保留。用 TechRoute 条件限定单位小队。

概率按顺序对应，可省略百分号，支持六位小数，总和必须恰好为 100%。配置错误时该国停用线路限制。每家 AI 在新局使用同步随机数选一次，读档恢复原选择和触发条件。线路选择不依赖 AI.System.Mode。

## P05 所属方与单元格事件

地图 `[Events]` 使用 FA2 参数格式 2。下例省略触发器和动作定义，每行对应一个独立的触发器 ID。

```ini
[Events]
OwnsTank=1,601,2,4475,MTNK
NoTank=1,602,2,4475,MTNK
TankEntered=1,604,2,-2,MTNK
ListEntered=1,605,2,-1,0
```

- 601 和 602 分别要求指定所属方持有或没有该类型。支持国家索引和 4475–4482 多人席位。非建筑读取持有数，建筑读取在场数，未放置的建筑不满足 601。无效类型和空席位两项都返回假。
- 604 按进入单位的类型 ID 判断，605 按 `[AITargetTypes]` 中从 0 开始的列表序号判断。使用单元格标签。所属方填 -1 允许所有人，-2 只允许触发器所属方，也可指定国家或多人席位。未解析的所属方不会放宽为任意所属方。列表序号必须为十进制非负整数，空组、越界和非法字符均不触发。
- 本批使用 [Phobos.MapEvents v1](sdk/map_events_api.h)。地图规则版本为 12，配合万花镜登机服务时为 13。读取存档时须匹配同一版本。旧的假飞机映射不适用于原生 Jumpjet 生产，请直接使用真实单位 ID。事件 600 在原生护盾归零时触发，事件 606 尚待附加效果模块。

## P05 地图发射超武

在地图的 `[Actions]` 里填写以下动作。示例采用 `[SuperWeaponTypes]` 中索引为 3 的超武，请按实际注册顺序调整。

```ini
[Actions]
AtCell=1,505,0,0,3,4475,80,72,A
RandomY=1,505,0,0,3,-1,80,-1,A
AtWaypoint=1,506,0,0,3,-2,105,0,A
```

- 505 的最后两个数字是地格 X、Y。负数表示随机选择该轴，两个轴都可以随机。只在地图可玩区域内取点。示例第二行固定 X 为 80，由随机非中立所属方发射。
- 506 使用数值航点，示例第三行由第一家中立所属方向 105 号航点发射。末尾保留 `0,A`。
- 超武索引后填写所属方。支持国家索引和多人席位 4475–4482。-1 随机选非中立，-2 选首个 MultiplayPassive 所属方，-3 随机选人类。两个随机模式都会排除观察者和已战败方。
- 引擎直接执行超武效果，允许发射未授予的超武，保留玩家已有的冷却、就绪状态、资金和一次性使用资格。超武本身的效果仍可能改变战场和经济。未定义的航点、区域外目标、错误索引和无候选所属方会跳过本次发射，继续执行后续动作。
- 仍需满足具体效果的条件，例如空投必须配置载荷。超时空传送需要先选起点再发射关联的终点，沿用所属方的当前选点状态。正在等待投送时不会覆盖该次投送。持续耗能型、火风暴和电池型开关不支持这种单次发射。
- 此功能要求 [Phobos.MapStrike v1](sdk/strike_api.h)。地图规则版本为 14，有万花镜特殊登机服务时为 15。旧版 12/13 规则的存档不能用这组新规则续玩。联机双方需使用相同的规则版本。

## P05 所属方动作

以下动作修改触发所属方。每行是一个独立的地图动作示例，左侧应换成地图中的触发 ID。

~~~ini
[Actions]
AddAnger=1,606,0,4475,1,50,0,0,A
ClearAll=1,607,0,-1,0,0,0,0,A
ForceEnemy=1,608,0,0,4475,0,0,0,A
AutoEnemy=1,608,0,0,-1,0,0,0,A
FreeRadar=1,609,0,0,1,0,0,0,A
TeamDelay=1,610,0,0,90,0,0,0,A
~~~

- 606 修改指定目标的仇恨值。示例给多人席位 4475 加 50。可填国家索引或席位 4475–4482，-1 表示所有目标。跳过自己及盟友。运算编号 0–11 依次为赋值、加、减、乘、除、取余、左移、算术右移、按位取反、异或、或、与。整数按 32 位回绕。除数为零或移位数超出 0–31 时跳过。
- 607 清零指定目标的仇恨值。目标格式同 606，-1 会连同盟友的旧记录一起清零。
- 608 指定主要敌人。填国家索引或多人席位，-1 恢复按仇恨选敌，-2 暂停选敌。期间继续记录仇恨。目标结盟或战败后解除强制指定。
- 609 只对人类生效。1 提供免费雷达，仍受雷达中断影响。2 强制开启，3 强制关闭，0 恢复地图与建筑规则。
- 610 指定 AI 组队间隔，单位为帧。0 允许每帧检查，负数恢复当前难度的 TeamDelays。当前运行中的倒计时只会缩短。
- 要求 [Phobos.HouseActions v1](sdk/house_actions_api.h) 及配套 x64 宿主。地图规则版本为 16，启用万花镜特殊登机服务时为 17。联机与读档要求规则版本匹配。此批引擎已更新存档布局，升级后请开新局。地图事件 606 与动作 606 各自编号。

## P05 地图存档与任务计时器

地图中的示例分别使用独立的触发 ID。使用时换成自己的 ID 和 CSF 键。

~~~ini
[Actions]
Checkpoint=1,500,4,TXT_CHECKPOINT,0,0,0,0,A
Progress=1,513,0,0,1,120,0,0,A
Elapsed=1,513,0,0,0,120,1,0,A
LocalCount=1,513,0,0,3,1234,0,0,A
GlobalCount=1,513,0,0,4,512,0,0,A
~~~

**动作 500** 在战役或离线遭遇战中请求存档。存档说明由地图标题、连接符和 CSF 文本组成。CSF 键最长 31 字节。使用有效键，空键、超长键和找不到的文本不会产生存档。文件按本地时间命名，例如 Map.20261217-153000-00123.sav，使用引擎正常存档目录。建议使用一次性触发，反复触发会反复写盘。同一帧多次请求只保留最后一次，切换地图或读档时清空请求。禁用存读档时、回放和联网对局中跳过此动作。

**动作 513** 只改变已启动的任务计时器的显示。参数依次为模式、基准秒数或变量 ID、反向开关。任务到期时间、超武计时器和停电提示均保持原有行为。

| 模式 | 反向为 0 | 反向为 1 |
| --- | --- | --- |
| 0 | 剩余分秒 | 基准减剩余，显示分秒 |
| 1 | 已过百分比 | 剩余百分比 |
| 2 | 剩余秒数 | 基准减剩余，显示整数 |
| 3 | 局部变量值 | 同左 |
| 4 | 全局变量值 | 同左 |

例如基准为 120 秒、剩余 30 秒时，Progress 显示 75.00%，Elapsed 显示 01:30。百分比使用两位小数，基准非正时显示 100.00%。变量不存在时显示 0。未指定动作 513 的地图沿用原生显示。读档会恢复计时器设置及其变量引用。

本批需要 [Phobos.Mission v1](sdk/mission_api.h) 及配套宿主。地图规则版本为 18，加载万花镜特殊登机服务时为 19。配套引擎存档版本升至 18，旧档无法续玩。

## P05 死亡掉箱

给步兵、载具、飞机或建筑的类型节填写 DropCrate。地图里同名类型节的有效值优先，名称不区分大小写。未配置时不额外掉箱。

~~~ini
[MYTRUCK]
DropCrate=Veteran
~~~

地图动作 600 可分别指定、禁止和恢复掉箱。把示例左侧换成触发 ID，并通过 Tag 将触发挂到对象上。它影响执行时挂有该触发定义的全部对象，包含同一 Tag 上串联的触发。后来新建的对象沿用各自类型默认值。

~~~ini
[Actions]
GiveFirepower=1,600,0,1,11,0,0,0,A
Disable=1,600,0,0,0,0,0,0,A
Restore=1,600,0,-1,0,0,0,0,A
~~~

| 行为 | 含义 |
| --- | --- |
| 1 | 用下一个参数指定箱子编号，示例中 11 为 Firepower |
| 0 | 禁止此对象额外掉箱 |
| -1 | 恢复该对象当前类型的 DropCrate |

编号从 0 到 18，依次为 Money、Unit、HealBase、Cloak、Explosion、Napalm、Squad、Darkness、Reveal、Armor、Speed、Firepower、ICBM、Invulnerability、Veteran、IonStorm、Gas、Tiberium、Pod。类型节使用名称，动作使用数字。无效行为或越界编号不会改写已有设置。

摧毁时先尝试原格，受阻后逐圈检查至第 9 圈。陆地使用木箱，水面使用水箱。找不到合适格子或原生箱子槽已满时放弃本次掉落。占领、被俘、运输舱内的对象不额外掉箱。实际拾取效果仍按原生规则判定，包括战役金钱箱、海上奖励和单位资格限制。原生 CrateBeneath、CarriesCrate 独立生效。

本批需要 [Phobos.DropCrate v1](sdk/drop_crate_api.h) 和配套 x64 引擎。地图规则版本为 20，配合万花镜特殊登机服务时为 21。引擎存档版本升至 19，升级后需开新局。动作 600 与地图事件 600 分别编号。

## P05 地图横幅

用地图动作 800、801 在战场视窗的固定位置显示图片、动画或文字。以下示例在屏幕上方显示剩余数量。把 `TXT:Remaining` 换成自己的 CSF 键，例如将它的译文写成“剩余目标 ”。只有数字时可省略 CSF 并使用 `CSF.VariableFormat=variable`。

在规则中注册类型，也可以在地图中注册或覆盖同名类型的设置。

~~~ini
[BannerTypes]
0=RemainingTargets
1=Incoming

[RemainingTargets]
CSF=TXT:Remaining
CSF.VariableFormat=suffix
CSF.Color=245,215,100
CSF.Background=yes
Horizontal=center
Vertical=top
ClampToScreen=yes

[Incoming]
SHP=incoming.shp
SHP.Palette=palette.pal
SHP.RefreshAfterDelay=yes
Duration=60
Delay=30
~~~

在地图中声明局部变量并把动作挂到实际触发器上。下例中 Show、Replace、Hide 为示意触发 ID。同一 INI 已有对应节时，合并到原节中。

~~~ini
[VariableNames]
1234=Remaining,7

[Actions]
Show=1,800,4,RemainingTargets,33,50,8,1234,A
Replace=1,801,4,RemainingTargets,33,50,8,512,A
Hide=1,802,0,33,0,0,0,0,A
~~~

- 800 使用局部变量，801 使用全局变量。类型名后依次是横幅 ID、水平位置百分比、垂直位置百分比、变量编号。Show 显示局部 1234 的值。Replace 改读规则中已声明的全局 512。变量变化自动更新。需要变量但找不到该编号时隐藏文字。
- 802 按 ID 删除横幅。重复删除无副作用。重复使用 ID 会保留绘制顺序、剩余显示时间、间隔和动画帧。要从头播放，请先 802 再创建。未知类型保留原横幅。类型名最多 31 字节。
- 素材优先级为 `PCX=文件名.pcx`、`SHP=文件名.shp`、`CSF=键名`。PCX 使用 8 位索引色，支持大幅图片。SHP 默认使用原生普通调色板。文字默认使用提示色且无背景。变量格式支持 none（默认）、variable、prefix / prefixed（数字在前）、suffix / suffixed（数字在后）。
- Horizontal 支持 left、center、centre、right，Vertical 支持 top、center、centre、bottom，两者默认居中。坐标相对战场视窗，随视窗尺寸更新。ClampToScreen 默认开启，关闭后超出视窗的部分裁掉。
- Duration 和 Delay 按绘制次数计算，均默认为 -1。负 Duration 持续显示。显示结束后，负 Delay 保持隐藏，非负值决定再次显示前等待的绘制次数。SHP.RefreshAfterDelay 默认关闭，开启后每次重新显示都从首帧开始。

需要 [Phobos.Banner v1](sdk/banner_api.h) 和配套引擎。地图规则版本为 22，同时启用万花镜特殊登机服务时为 23。存档版本 20，旧存档需要开新局。横幅会保存类型配置、变量引用和播放进度，读档时重新加载本机素材。

## P06 受控基地车部署

默认不允许玩家收起或移动已被心控的建造场，也不允许被心控的载具部署为建造场。以下标签写在规则或地图的 `[General]` 节，地图同名键优先：

```ini
[General]
AllowDeployControlledMCV=yes
```

- 默认 `no`。显式地图 `no` 可取消规则中的 `yes`；缺失或无法解析的地图值沿用规则层。仅解除心控限制，不改变人类所属方、`MCVRedeploy`、有效目标位置及其他原生部署条件。
- 开启后，被心控的建造场可执行原生移动和收起，被心控且可部署为建造场的载具可部署，地图动作 511 也可对其下令。归属、心控关系和出车流程仍由原生逻辑处理。
- 最终生效值写入类型规则策略块，并同时进入开局摘要和原生录像校验。需要配套 x64 宿主；版本要求见文首，旧存档及旧协议不兼容。地图规则版本仍为 24 或 25。
- Release 独立与联合构建、独立回归、原生存档与联机摘要测试通过。真实对局中的心控、收起、部署和联机尚未验收。

## P06 建筑生产进度

单独加载即可在已造好的建筑上方显示其生产进度。以下标签写在规则或地图的 `[AudioVisual]` 节，地图同名键优先。

```ini
[AudioVisual]
FactoryProgressDisplay=yes
FactoryProgressDisplay.VisibleToHouses=all
FactoryProgressDisplay.Offset=0,0
FactoryProgressDisplay.Pips=3
ProgressDisplay.Buildings.PipsShape=pips.shp
```

- `FactoryProgressDisplay` 默认关闭。`VisibleToHouses` 支持以逗号分隔的 `all`、`team`/`allies`、`owner`/`self`、`enemies`/`enemy`、`observers`/`observer`、`none`，默认 `all`；观察者始终能看见。无效数值或包含未知归属名称的列表保留已有值。
- `Offset` 是相对建筑选择标记位置的像素偏移。`Pips` 指定填充格使用的素材帧，默认 3；设为负数时只保留背景槽。`ProgressDisplay.Buildings.PipsShape` 指定填充素材，省略或无法加载时使用原生 `pips.shp`。
- 建筑生产显示当前建筑和防御两行，第二行只在主行有进度时向右下偏移。防御沿用对应主要工厂。AI 沿用自身主工厂及防御工厂。独立工厂需要宿主和万花镜的 `yr.production.progress` 服务；万花镜 x64 已提供该服务，缺少时该建筑不借用主工厂的队列进度。
- 进度为 0 但工厂内有产品时仍绘制空槽；暂停保留当前填充，取消或交付后清除。填充按基础高度计算，最长为高度乘 15 再除以 2，进度上限 54。没有素材时保留可用的一行。关闭、卸载或清场后恢复原版绘制。

需要 [yr.display.factory_bars v1](sdk/factory_bars.h)。本批不改变存档布局或联机协议。自动化测试已覆盖双插件两种加载顺序和独立工厂进度查询，实际绘制仍待实机验证。

## P06 建造限制组

以下配置让 LRFSV 与三种变体共享 9 个名额。限制只控制写有该配置的产品。要对四种形态同时生效，在另外三个已有的类型节里也写入这几行。

```ini
[LRFSV]
BuildLimitGroup.Types=LRFSV,LRFSV2,LRFSVUP,LRFSVUP2
BuildLimitGroup.Nums=9
BuildLimitGroup.Factor=1
BuildLimitGroup.NotBuildableIfQueueMatch=yes
```

- `BuildLimitGroup.Nums` 写一个数时合计整组，部署前后两种形态同时列入时各算一次。写与 `BuildLimitGroup.Types` 等长的多个数时逐项比较。未知成员、重复 ID 或数量不匹配会跳过该组，原有 `BuildLimit` 依然有效。
- `BuildLimitGroup.Factor` 是该类型每个实例占用的名额，默认 1。比如剩余 1 个名额时，权重 2 的产品无法再下单。
- `BuildLimitGroup.ContentIfAnyMatch=yes` 表示逐项比较时任一项到限即阻止生产，默认要求全部到限。`BuildLimitGroup.NotBuildableIfQueueMatch=yes` 让新订单同时检查等待队列。在产对象已进入持有计数时只算一次。两项默认均为 `no`，可在 `[General]` 设置，类型节可覆盖。地图同名键优先。
- `BuildLimitGroup.ExtraLimit.Types` 列出提供额外名额的类型，`BuildLimitGroup.ExtraLimit.Nums` 逐项指定每个实例增加的名额，使用实际持有数，不乘权重。`BuildLimitGroup.ExtraLimit.MaxCount` 逐项限制计入的实例数，`BuildLimitGroup.ExtraLimit.MaxNum` 限制加成后的最终上限，缺省或非正数均不限。

[Phobos.BuildLimits v1](sdk/build_limits_api.h) 只判断是否允许生产。与 Phobos-Mix 的差异是查询时不会主动撤单或退款。额外名额消失后，已开工产品沿用宿主流程，等待订单轮到开工时按当时的持有量重新检查。需要配套 x64 宿主，地图规则版本 24 或 25，存档版本见文首。

## P06 建筑邻接

在离线战役或遭遇战中，手动摆放建筑时可以限定哪些建筑提供建造范围。单独加载 Phobos-x64 即可使用。以下示例只允许从盟军建造场或发电厂延伸，发电厂施工期间暂不提供范围。

```ini
[GAPILE]
Adjacent=2
Adjacent.Allowed=GACNST,GAPOWR

[GAPOWR]
NoBuildAreaOnBuildup=yes
```

将标签写入已有类型节。地图同名键优先，空名单可清除规则中的名单。新增布尔值默认均为 `no`。

- 待建建筑的 `Adjacent` 表示两者边缘之间最多可留多少格，0 允许紧邻。普通路径按待建建筑的宽高检查周边，忽略占地框内部。实际占地、地形和视野仍由宿主判定。
- 先排除设置了 `NoBuildAreaOnBuildup=yes` 且仍在施工的建筑，再检查 `Adjacent.Allowed`。未设置允许名单时不限制类型。盟友还须满足对局允许借用盟友建造范围及其建筑自身的资格。
- `Adjacent.Disallowed` 排除己方指定建筑。加上 `Adjacent.Disallowed.Prohibit=yes` 后，符合前述筛选的禁建来源可以否决整个位置，即使附近还有其他有效来源。正数 `Adjacent.Disallowed.ProhibitDistance` 单独指定否决距离，默认 0 沿用正常距离。覆盖范围以外跳过严格禁令。
- `[General]` 中的 `CheckExtraBaseNormal=yes` 开启额外范围。给来源类型设置 `ExtraBaseNormal=yes`，需要共享给盟友时再加 `ExtraBaseForAllyBuilding=yes`。步兵、载具、飞机和建筑均可按自身坐标提供范围。待建建筑可用 `Adjacent.AllowedExtra` 和 `Adjacent.DisallowedExtra` 筛选这些来源，禁止名单优先。额外范围不能抵消严格禁令。
- [万花镜联动](TELESCOPE.md) 可切换到周边建筑各自的半径。额外来源始终使用待建建筑的半径。

当前不在联机、录像录制或回放中启用。读档时按可用的规则和地图重新配置。建造范围填色仍待移植。

## P06 建筑放置自动让路

在规则文件中启用。默认关闭，地图可以在同一节覆盖。

```ini
[General]
ExtendedBuildingPlacing=yes
```

离线对局中，玩家可在能移动的己方或友军地面部队脚下放置已完工建筑。悬停只预览占地，点击时才为停留单位在建筑实际占地外围一圈分配不同的可达空格。已在移动的单位自行离开。站着的单位没有足够的落脚点时，不会只让一部分单位移动。光标颜色不保证有足够的出口。

建筑留在工厂中，每 8 帧检查一次，仍被堵住时每 40 帧尝试重新安排让路。第 240 帧最后检查一次。地块清空后由游戏完成放置并推进原队列。超时、失去视野或失去建造范围会停止等待，仍在工厂的成品可以重新选址。重选同一成品会取消旧位置。存读档不保留等待指令。

同一开关还支持以下两种情况，需要配套的 x64 宿主。

- 基地车等使用 `DeploysInto` 的载具执行部署命令时，预览和让路都排除载具自身。等待时可先转向，空地腾出后再展开。停止或改派任务会取消等待。载具不需要处在已有基地的建造范围内。
- AI 在预定地点放置主工厂的成品时，友军正在让路的时间不计入基地节点的失败次数。地块腾空后继续原生建造。遇到硬障碍或无法分配出口时，交回原生选址失败处理。此功能不改变 AI 如何选择建造地点。

这两种情况都沿用 8 帧复查和 40 帧重新安排移动的节奏。x64 版额外设定 240 帧等待上限，最后一帧仍可成功放置。计时不写入存档，读档后仍在进行的原生任务会重新判断。

手动放置支持普通和防御建筑，以及万花镜独立产线的成品。先放地基再施工、围墙和升级件等特殊放置沿用原有流程。联机、录制或回放中不开启自动让路。

## P08 弹头不可击杀

在规则或地图的弹头节设置：

```ini
[SOMEWARHEAD]  ; WarheadType
CanKill=false  ; boolean，默认 true
```

关闭后，这种弹头仍按原伤害计算，但不能把单位、建筑等科技类目标直接打死；会把生命降至零的伤害只扣到一点。强制伤害仍可击杀。其他弹头、不造成伤害的攻击和未达到致死线的伤害保持原行为。此开关与 Ares、Phobos-Mix 一致，未更改其他武器的命中规则。

启用时，规则摘要和联机摘要会记录实际关闭击杀的弹头类型。两端都需要支持该功能的 x64 宿主；任一端缺少此接口或摘要不一致时阻止开局。原生录像也会核对这项规则，禁用功能或退出后不保留旧配置。

弹头开关只在规则载入时读取一次，运行时不重读配置、不扫描对象或类型；启用后按弹头类型直接查找。

## P08 攻击移动忽略武器检查

以下标签写在规则或地图的 `[General]` 节，地图同名键优先：

```ini
[General]
AttackMove.IgnoreWeaponCheck=yes
```

- 默认 `no`。显式地图 `no` 可取消规则中的 `yes`；缺失或无法解析的地图值沿用规则层。数值接受以 `1`、`T`、`Y` 或 `0`、`F`、`N` 开头的值，不区分 ASCII 大小写，与 Phobos-Mix 的解析一致。
- 开启后，没有可用主武器的步兵和载具类型可通过攻击移动的武器检查并收到攻击移动命令。单位不会因此获得武器或攻击能力，`PreventAttackMove=yes`、飞机、建筑和其他原有条件仍会阻止攻击移动。
- 开关只在规则载入时解析一次；配置完成后的摘要查询是常数时间，不扫描对象或类型。实际生效值进入类型规则策略块、开局摘要和原生录像校验，需要配套 x64 宿主。当前策略块格式 20，存档版本 33，地图规则版本仍为 24 或 25，联机与录像协议 `0x64050022`，录像规则摘要版本 12；旧存档及旧协议不兼容。

## P08 接近目标时停止

在规则或地图的 `[General]` 节设置全局默认，在科技类型节设置该类型的覆盖值：

```ini
[General]
ApproachTarget.StopWhenInRange=yes

[SOMETECHNO]                         ; TechnoType
ApproachTarget.StopWhenInRange=no    ; boolean
```

- 默认 `no`，保留原版目标进入射程后继续接近的行为。`AttackMove.StopWhenTargetAcquired` 是兼容别名；同一层的两个键均有效时，`ApproachTarget.StopWhenInRange` 优先。
- 地图层优先于规则层。类型节的空值或 `<default>` 清除规则层类型覆盖并继承最终全局值；地图层的类型复位也会遮蔽规则层覆盖。`[General]` 的空值或 `<default>` 清除该层全局值，地图层复位还会遮蔽规则层并回到默认关闭。无法解析的值不覆盖当前层已解析的值。布尔值接受以 `1`、`T`、`Y` 或 `0`、`F`、`N` 开头的值，不区分 ASCII 大小写。
- 开启后，目标进入射程时，沿用原生接近目标流程且正在移动的单位会停止并中止当前接近移动；满足原有的在场、运动及装载条件才会生效。只改变这一停止分支，不修改射程、武器、目标选择或开火规则。
- 配置只在规则与地图载入时解析，运行时接近判定只读取已配置的标志，不重读 INI、不遍历对象或类型。全局位与类型显式值进入策略块、开局摘要、联机握手和原生录像校验；需要配套 x64 宿主。当前策略块格式 20，存档版本 33，地图规则版本为 24 或 25，联机与录像协议 `0x64050022`，录像规则摘要版本 12；旧存档、旧协议及旧录像不兼容。

## P08 混乱目标筛选

在规则或地图的 `[CombatDamage]` 节设置：

```ini
[CombatDamage]
BerzerkTargeting=all  ; 允许开火的所属方，默认 all
```

- 只有目标所属方命中列表时，混乱状态下的科技类单位才能通过 `Can_Fire` 的目标筛选。列表按所属方关系判定，不是按科技类型、武器或弹头配置。该规则不改变混乱状态的触发和持续时间，不改变其他目标获取、射程、武器或开火条件。
- 取值不区分 ASCII 大小写，忽略每项前后的空格和制表符，可用逗号组合。`owner` 或 `self` 表示自己，`allies` 或 `ally` 表示盟友，`team` 表示自己和盟友，`enemies` 或 `enemy` 表示敌人，`neutral` 表示多玩家被动所属方，`others` 表示自己、盟友和敌人，`all` 表示所有目标，`none` 表示没有允许的目标。
- 默认 `all`，不启用筛选，也不进入规则摘要；`none` 启用筛选但拒绝所有目标，只影响混乱状态下的开火判定。规则层给出有效值后作为默认值，地图 `[CombatDamage]` 的有效值优先。缺失、空项、未知项等无效值沿用下一层，所有层均无有效值时保持原版。
- 配置阶段只解析一次；运行时只读取已保存的类别位和检查当前所属方关系，不重读 INI，不扫描对象或类型。全局位和类别位进入策略块、开局摘要、联机握手和原生录像校验，需要配套 x64 宿主；旧版宿主或插件缺少该能力时保持原版。当前策略块格式 20，存档版本 33，地图规则版本为 24 或 25，联机与录像协议 `0x64050022`，录像规则摘要版本 12；旧存档、旧协议及旧录像不兼容。

## P08 随机地图箱仅陆地

在规则或地图的 `[CrateRules]` 节设置：

```ini
[CrateRules]
CrateOnlyOnLand=yes  ; boolean，默认 no
```

- 开启后，`MapClass::Place_Random_Crate` 跳过水域候选格并继续原有的随机取样循环，仅从陆地候选格按原生流程选择可通行位置。关闭时保留原生流程：水域候选先转为水上附近位置。该规则不改变已有箱子、定点生成或其他随机地图流程。
- 默认 `no`。有效的地图值覆盖规则层，显式地图 `no` 可以取消规则中的 `yes`，缺失或无法解析的地图值沿用规则层。布尔值接受以 `1`、`T`、`Y` 或 `0`、`F`、`N` 开头的值，不区分 ASCII 大小写。
- 配置阶段只读取一次，随机放置时仅检查已保存的位，不重读 INI、不扫描对象或类型。开关进入策略块、开局摘要、联机握手和原生录像校验，需要配套 x64 宿主；旧版宿主或插件缺少该能力时保持关闭。当前策略块格式 20，存档版本 33，地图规则版本为 24 或 25，联机与原生录像协议 `0x64050022`，录像规则摘要版本 12；旧存档、旧协议及旧录像不兼容。

## P08 基地回血不散开

在规则或地图的 `[CrateRules]` 节设置：

```ini
[CrateRules]
HealBaseNoScatter=yes  ; boolean，默认 yes
```

- 开启后，拾取基地回血箱的科技类对象即使已满血或生命值高于最大值，也使用负治疗量进入原版回血流程，不再被原版散布检查推开。受伤对象仍按当前生命与最大值的差恢复生命；关闭时保留原版的零伤害与散布行为。该规则不改变其他箱子、伤害类型或散布规则。
- 默认 `yes`，与 Phobos-Mix 一致。有效的地图值覆盖规则层，显式地图 `no` 可以取消规则中的 `yes`，缺失或无法解析的地图值沿用规则层。布尔值接受以 `1`、`T`、`Y` 或 `0`、`F`、`N` 开头的值，不区分 ASCII 大小写。
- 配置阶段只解析一次，回到原版对象循环时只检查已保存的标志，不重读 INI、不扫描类型或额外收集对象。开关进入策略块、开局摘要、联机握手和原生录像校验，需要配套 x64 宿主；旧版宿主或插件缺少该能力时保持关闭。当前策略块格式 20，存档版本 33，地图规则版本为 24 或 25，联机与原生录像协议 `0x64050022`，录像规则摘要版本 12；旧存档、旧协议及旧录像不兼容。

## P08 免费 MCV 与车辆箱上限

在规则或地图的 `[CrateRules]` 节设置：

```ini
[CrateRules]
UnitCrateVehicleCap=50      ; integer，默认 50；负数表示不限制
FreeMCV=yes                 ; boolean，默认 yes
FreeMCV.CreditsThreshold=1500 ; integer，默认 1500
```

- `UnitCrateVehicleCap` 控制车辆箱的所属方现有载具数量上限。原版在车辆数超过上限时把车辆箱改为钱箱；设置为负数后不再按车辆数改箱子。上限同样约束免费 MCV，陆地和水域的其他处理保持原版。
- `FreeMCV` 控制原版基地车箱分支是否提供免费基地车。开启时仍须满足原版建筑数、基地选项和没有可用基地车等条件，并要求所属方可用资金严格大于 `FreeMCV.CreditsThreshold`；阈值本身不会增加资金，也不改变没有免费基地车条件时的普通车辆箱。
- 有效的同节地图值覆盖规则层，显式地图 `no` 可取消规则中的 `yes`。整数按十进制读取，`$` 前缀也按十进制；带 `h`/`H` 后缀时按十六进制读取，可带 `0x` 前缀。缺失或无法解析时保留下一层或默认值。布尔值接受以 `1`、`T`、`Y` 或 `0`、`F`、`N` 开头的值，不区分 ASCII 大小写。
- 配置阶段只读取一次，运行时只读取已保存的标志和数值，不重读 INI、不扫描对象或类型。宿主通过 `Phobos.TechnoPolicy v1` 尾部新增的 `configure_crates` 和 `PhobosCrateOptionsV1` 取得选项，并按 `PH_CRATE_OPTIONS`、`PH_FREE_MCV` 纳入策略块、开局摘要、联机握手和原生录像校验；缺少新尾字段时继续使用原有的基地车补偿条件和 50 辆上限。当前策略块格式 20，存档版本 33，地图规则版本为 24 或 25，联机与原生录像协议 `0x64050022`，录像规则摘要版本 12；旧存档、旧协议及旧录像不兼容。
- 已验证默认值、两层覆盖与非法值回退、负数无限上限、免费 MCV 开关与阈值、策略存档往返、截短接口兼容和卸载清理；双端联机、完整录像和实机箱体表现尚未验证。

## P08 连发无延迟

在规则或地图的任意武器类型节（例如 `[M60]`）设置：

```ini
[M60]
Burst.NoDelay=yes ; boolean，默认 no
```

- 原版步兵和载具在一帧内只开一枪，其余连发要等后续帧。启用 `Burst.NoDelay` 后，当前连发周期内的后续各发在同一次 AI 开火入口中继续尝试，不再受一帧单发限制；总发数仍是已配置的 `Burst`。
- 首枪沿用原版 `Fire_At` 及其失败处理。若首枪后 `BurstIndex` 仍非零，则逐发调用原版 `Can_Fire`，成功后才调用 `Fire_At`；每发保留原版 `BurstIndex`、Arm 后摇和其他可开火条件。任一发 `Can_Fire` 失败即停止，不跨到下一发周期。目标选择、射程、伤害、弹体和玩家手动开火仍走原有流程；当前接点仅覆盖步兵与载具 AI 开火入口，不改变建筑、飞机或其他开火路径。
- 有效的地图值覆盖规则层，缺失或无法解析的地图值沿用规则层。布尔值接受以 `1`、`T`、`Y` 或 `0`、`F`、`N` 开头的值，不区分 ASCII 大小写；默认 `no`。
- 配置阶段每类武器只解析一次，运行时只查询已保存的命中集合，不重读 INI，不遍历武器类型或对象。宿主通过 `Phobos.TechnoPolicy v1` 尾部新增的 `configure_weapon` 取得标志，按 `PH_BURST_NO_DELAY` 将启用类型写入策略块、开局摘要、联机握手和原生录像校验；回放端需要能力位 8。旧表截短或旧宿主保持原版；当前策略块格式 20（策略头 140 字节），存档版本 33，地图规则版本仍为 24 或 25，联机与原生录像协议 `0x64050022`，录像规则摘要版本 12；旧存档、旧协议及旧录像不兼容。
- 已验证默认关闭、规则与地图覆盖及非法值回退、连发计数与 Arm 时序、原生 `Can_Fire` 和首枪失败路径、摘要、策略存档往返、旧能力及截短接口拒绝、回放与卸载清理；双端联机、完整录像和实机表现尚未验证。

## P08 计时器暂停

在规则或地图的 `[General]` 节设置全局默认值，并在任意技术类型节逐项覆盖：

```ini
[General]
NoRearm.UnderEMP=no   ; boolean，默认 no
NoRearm.Temporal=no   ; boolean，默认 no
NoReload.UnderEMP=no  ; boolean，默认 no
NoReload.Temporal=no  ; boolean，默认 no

[SOMETECHNO]          ; TechnoType
NoRearm.UnderEMP=     ; boolean，留空或 <default> 继承 General
NoRearm.Temporal=
NoReload.UnderEMP=
NoReload.Temporal=
```

- `NoRearm.*` 在对应状态下暂停重新装填计时，`NoReload.*` 在对应状态下暂停弹药重载计时；`UnderEMP` 对应 EMP 瘫痪或 `Deactivated`，`Temporal` 对应超时空武器锁定。暂停期间保留剩余时间，不重置、不清零计时器，恢复后从剩余时间继续；同一帧同时受两类暂停原因影响时，每个计时器只补偿一帧。未启动和已经到期的计时器不受影响。本功能不改变机场飞机的原有装填流程。
- 规则与地图层各键默认 `no`。类型项留空或写 `<default>` 时继承 `[General]` 对应键；有效的同节地图值覆盖规则层，无法解析的地图值沿用规则层。布尔值接受以 `1`、`T`、`Y` 或 `0`、`F`、`N` 开头的值，不区分 ASCII 大小写。
- 配置阶段只读取一次，运行时仅在原有 AI 路径中检查当前技术类型已保存的标志，不重读 INI、不扫描类型或对象，也不增加逐帧遍历。
- 宿主通过 `Phobos.TechnoPolicy v1` 尾部新增的 `configure_timers` 取得全局与逐类型标志，接口表由 48 字节增至 56 字节；旧表截短或缺少该能力时保持原版。`PH_NO_REARM_UNDER_EMP`、`PH_NO_REARM_TEMPORAL`、`PH_NO_RELOAD_UNDER_EMP`、`PH_NO_RELOAD_TEMPORAL` 以及类型显式覆盖标记进入策略块、开局摘要、联机握手和原生录像校验；回放端需要能力位 16。当前策略块格式 20（策略头 140 字节），存档版本 33，地图规则版本仍为 24 或 25，联机与原生录像协议 `0x64050022`，录像规则摘要版本 12；旧存档、旧协议及旧录像不兼容。
- 已验证默认关闭、规则与地图覆盖及非法值回退、类型继承与显式反向覆盖、未启动与已到期计时器、重新装填与重载的暂停时序、同帧多原因合并、摘要、策略存档往返、旧能力及截短接口拒绝、回放与卸载清理；双端联机、完整录像和实机表现尚未验证。

## P08 建筑路径点

在规则或地图的 `[General]` 节设置：

```ini
[General]
BuildingWaypoints=no ; boolean，默认 no
```

- 原版禁止建筑成为路径点规划的发起者。开启后，建筑可以像单位一样被选中并规划攻击路径点；原有的路径点命令提交、规划显示和取消流程继续复用，不增加建筑专用路径点状态。建筑自身的 `NoManualFire` 等原有开火限制仍然有效。
- 开启时，规划模式中建筑的格子非攻击点击和对象非攻击点击会被忽略，不会借机设置集结点、出售或解部署建筑，也不会触发其他即时对象动作；攻击点击继续进入原版规划节点流程。规划模式外恢复原版建筑命令。关闭开关、无插件或旧插件时保持原版限制。
- 规则与地图层默认 `no`。有效的同节地图值覆盖规则层，显式地图 `no` 可以取消规则中的 `yes`，缺失或无法解析的地图值沿用规则层。布尔值接受以 `1`、`T`、`Y` 或 `0`、`F`、`N` 开头的值，不区分 ASCII 大小写。
- 配置阶段只解析一次，运行时只查询已保存的全局位，不重读 INI、不扫描类型或对象。宿主通过已有的 `configure_global` 返回 `PH_BUILDING_WAYPOINTS = 1 << 30`，不改变 `Phobos.TechnoPolicy v1` 的表大小或布局。该位进入策略头、开局摘要、联机握手和原生录像校验；当前策略块格式 20（策略头 140 字节），存档版本 33，地图规则版本仍为 24 或 25，联机与原生录像协议 `0x64050022`，录像规则摘要版本 12；旧存档、旧协议及旧录像不兼容。
- 已验证默认关闭、规则与地图覆盖及非法值回退、类型判定、规划模式内外格子和对象命令、摘要、策略存档往返、旧格式及未知位拒绝、回放与卸载清理；双端联机、完整录像和实机表现尚未验证。

## P08 单位箱重抽概率

在规则或地图的任一单位类型节设置：

```ini
[E1]
CrateGoodie=yes
CrateGoodie.RerollChance=25%
```

- 键 `CrateGoodie.RerollChance` 只看原有 `CrateGoodie=yes` 的类型，仅影响随机单位箱候选的选取。对原 `CrateGoodie` 为真且该类型活动概率大于零的每个候选，宿主在后续基础、人类资格检查之前先抽取一次 `RandomNumber(1, INT_MAX) / 2147483648.0`；抽样值小于等于概率时放弃当前候选并重新选择随机单位箱候选，大于概率时保留。即使候选随后被资格检查拒绝，也已消耗这次随机数。强制成功 MCV、强制矿车、显式 `UnitCrateType` 路径和其他非随机箱类型不受影响。
- 概率只在规则配置阶段解析一次：按 `strtod` 风格的 ASCII 数值读取并转换为 binary32 float；原字符串任意位置含 `%` 时，将该 binary32 值乘 `0.01f`。因此 `100%` 是 binary32 乘法的结果，不保证恰好等于十进制的 1。
- 有效的地图值覆盖规则值，零、负值或 NaN 等归零结果也算有效；地图值缺失或无法解析时沿用有效规则值，两层均无有效值则关闭。零、负值、NaN 或不可解析的值不启用且不抽随机数；大于等于 1 的值（包括 `+infinity`）规范化为 `1.0f`，仍会抽一次。所有候选的概率均为 1 时可能无限重抽；这是与上游兼容的行为风险，没有额外重试上限。
- 配置阶段保存逐单位密集 IEEE-754 binary32 位值，运行时以 O(1) 查询，只对活动概率的 `CrateGoodie` 候选分支，不重读 INI、不扫描类型或对象，除既有上游 RNG 调用外不分配内存。只有活动概率位进入规则摘要。
- 宿主通过 `Phobos.TechnoPolicy v1` 尾部新增的 `configure_crate_reroll` 取得 `PhobosCrateRerollV1 { uint32_t chanceBits; }`，接口表由 56 字节增至 64 字节；只有原有 56 字节前缀和完整 64 字节回调查询都使用同一 API 指针时才接纳。旧插件保持原行为，新插件在旧宿主上仍可独立使用其他功能。`PH_CRATE_REROLL = 1u << 31` 是逐单位策略摘要特性，不是全局开关或 `PolicyEntry` 位。
- 有活动概率时，`summary.features` 置 `PH_CRATE_REROLL`，逐单位概率位随类型名称和标志参与摘要，并进入联机握手与原生录像校验；回放端还必须发布能力位 `32`。读档恢复快照并拒绝非法位或条目，不调用插件回调。当前策略块格式 21（策略头 144 字节），存档版本 34 / `0x64000041`，地图规则版本仍为 24 或 25，联机与原生录像协议 `0x64050023`，录像规则摘要版本 13；旧存档、旧协议、旧录像及未知能力位拒绝载入。
- x64 Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖默认关闭、规则与地图分层覆盖及非法值回退、概率钳制、binary32 存储与取样边界、摘要、策略存档往返、旧能力及非法条目拒绝、回放和卸载清理。双端联机、完整录像和实机表现尚未验证。

## P08 邻近墙体伤害

在规则或地图的 `[CombatDamage]` 节设置：

```ini
[CombatDamage]
AdjacentWallDamage=200 ; int32，默认 200
```

- 该值只取代墙体被摧毁后、向相邻墙格递归调用 `Reduce_Wall` 时传入的伤害参数，不修改墙塔移除时对邻格的初始伤害，也不修改其他 `Reduce_Wall` 调用。递归资格、墙体损伤点、邻格种类与覆盖值检查、传播层数及 `ScenarioInit` 分支沿用原版实现。
- 参数按有符号 32 位整数原样传递，不钳制或特殊解释 `-1`。默认 `200` 与原版随机摧毁判定和 RNG 顺序相同；`-1` 无条件摧毁且不抽取随机数；`0` 和其他负数不能通过随机摧毁判定，但仍照常调用 `Random_Pick` 消耗随机数；大于等于 `DamagePoints` 的值确定性摧毁。改变数值可能改变连锁访问的格子及 RNG 消耗次数，因此该值进入规则摘要、联机握手及原生录像校验。武器伤害或 `Strength` 不由此键修改。
- 规则和地图层默认 `200`。有效的同节地图整数覆盖规则层，缺失或无法解析的地图值沿用规则层。整数接受十进制、`$` 前缀十进制及 `H`/`h` 后缀十六进制；空白、非法文本、尾随非法字符或超出有符号 32 位范围的结果不生效，并沿用前一层或默认值。
- 配置阶段只读取一次，运行时只把已保存的整数传给原版递归调用，不重读 INI、不扫描类型或对象，也不产生新分配。`Phobos-x64.dll` 在 `Phobos.TechnoPolicy v1` 尾部新增 `configure_wall_damage(const YR_SidebarConfigV2*, PhobosWallDamageV1*)` 与 `PhobosWallDamageV1 { int32_t adjacentWallDamage; }`，接口表由 64 字节增至 72 字节；只有原有 64 字节前缀（含 `configure_crate_reroll`）和完整 72 字节表均用同一 API 指针确认后才接纳。旧插件保持原版 `200` 且不置新位；新插件回调始终返回 `PH_ADJACENT_WALL_DAMAGE = 1u << 15`（即使解析值为默认 `200`、零或负数）。
- 启用时该位及整数值进入策略头、规则摘要、联机握手和原生录像校验；回放端还必须发布能力位 `64`。旧插件缺少该位时沿用原版。当前策略块格式 22（策略头 148 字节），存档版本 35 / `0x64000042`，地图规则版本仍为 24 或 25，联机与原生录像协议 `0x64050024`，录像规则摘要版本 14；旧存档、旧协议、旧录像及旧能力位不足的回放拒绝载入。
- x64 Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖默认值、规则与地图覆盖、无效值回退、有符号值、摘要、策略存档往返、旧格式、旧能力和未知位拒绝、回放和卸载清理。双端联机、完整录像和实机表现尚未验证。

## P08 工程师修复

在步兵或建筑类型的规则节或地图节设置：

```ini
[Engineer]
EngineerRepairAmount=250 ; int32，默认 0

[GAPOWR]
EngineerRepairAmount=-20
BuildingRepairedSound=BuildingRepaired ; none 或 <none> 可静音
```

- 该设置只替换友方工程师进入受损友方建筑时的修复结果。正数在当前生命值上增加指定点数；负数按建筑最大生命值的百分比修复，先把当前生命比例增加 `-amount / 100` 并钳制到 0..1，再以 `std::round` 取整到最近整数；两者都不超过建筑最大生命值且不低于 0。`0` 回满。工程师类型和建筑类型均启用时，分别按各自数值计算，再取较小结果。工程师只在原版允许修复的入口执行，建筑归属与受损资格沿用原版；修复更新生命值与估算生命值，跨过受损阈值时同步受损动画，并由受损恢复到健康时移除原有受损粒子。
- 建筑类型可用 `BuildingRepairedSound=<音效名>` 覆盖修复音效，有效值覆盖规则层，缺失或不能解析的地图值沿用规则层；`none` 与 `<none>` 不区分大小写，表示静音。未知音效名不生效，未指定或未解析出覆盖时使用原有 `[AudioVisual] BuildingRepairedSound`。只配置音效覆盖也会走完整修复流程，从而播放覆盖或静音，但不会单独开启联机规则位。音效索引仅在宿主运行时使用，不写入策略存档或模拟摘要。
- 金额在规则配置阶段读取一次，接受十进制、`$` 前缀十进制和 `H`/`h` 后缀十六进制；缺失、无法解析或超出有符号 32 位范围时沿用低层或默认值。`EngineerRepairAmount` 仅对步兵和建筑类型生效；为零或不可用时沿用原版。宿主在已解析的少量类型策略中保存金额，运行时不重读 INI、不扫描对象，音效只在修复完成时播放一次。
- `Phobos-x64.dll` 在 `Phobos.TechnoPolicy v1` 尾部、`configure_wall_damage` 之后追加 `configure_engineer_repair(const YR_SidebarConfigV2*, int32_t kind, const char* section, int32_t (__cdecl *find_sound)(const char*), PhobosEngineerRepairV1*)`，并新增 `PhobosEngineerRepairV1 { int32_t amount; int32_t repairedSound; uint32_t flags; }`；接口表由 72 字节增至 80 字节。只有原有 72 字节前缀和完整 80 字节表都用同一 API 指针确认后才接纳。新回调返回的 `PH_ENGINEER_REPAIR = 1u << 9` 只作规则摘要特性，不出现在全局标志或类型标志中；建筑音效覆盖用类型标志 `PH_REPAIRED_SOUND_SET = 1u`。
- 存在非零修复金额时，金额和摘要特性进入规则摘要、联机握手和原生录像校验；`BuildingRepairedSound` 只影响表现，不参与模拟摘要。金额保存为逐类型策略条目尾部字段，旧插件缺少回调时保持原版。回放端还必须发布能力位 `128`。当前策略块格式 23（策略头 148 字节），存档版本 36 / `0x64000043`，地图规则版本仍为 24 或 25，联机与原生录像协议 `0x64050025`，录像规则摘要版本 15；旧存档、旧协议、旧录像及能力位不足的回放拒绝载入。
- x64 Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖默认关闭、正负/零金额、边界取整、规则与地图覆盖及非法回退、建筑与工程师数值取小、受损动画状态、策略存档往返、旧格式和旧能力拒绝、音效覆盖的规则摘要隔离、回放和卸载清理。双端联机、完整录像和实机表现尚未验证。

## P08 自伤放行

在规则或地图的 `[General]` 节设置默认值，并在弹头自身节按需覆盖：

```ini
[General]
AllowDamageOnSelf=false ; boolean，默认 false

[SOMEWARHEAD]
AllowDamageOnSelf=      ; boolean，默认继承 [General]
```

- 开启时，范围爆炸命中来源对象时额外接受该弹头的许可，即使来源类型没有 `DamageSelf=yes`。原版对其它对象的阵营、装甲、免疫和伤害处理保持原样；Psychedelic 等原有资格检查也不会因此放宽。陆上与贴花路径的既有碾压放行保持原版，机内爆炸目标仍检查来源类型和该弹头许可。
- 弹头值可在地图或规则节设置，有效地图值覆盖规则值，缺失或无法解析的地图值沿用规则值，空的或 `<default>` 的地图值回退到 `[General]`；布尔值按首个有效字符判定。规则值缺省时使用 `[General]` 的默认值。
- `Phobos-x64.dll` 的已有 `configure_warhead` 在生效时返回弹头标志 `PH_ALLOW_DAMAGE_ON_SELF = 1u << 11`，不改变表布局或分配类型字段。插件只在配置阶段按弹头读取一次；宿主运行时仅查询已保存的标志，不重读 INI、不扫描弹头或对象。标志进入规则摘要、联机握手、策略块及原生录像校验；接口表的尾部 `capabilities` 必须发布能力位 `PH_TECHNO_CAP_ALLOW_DAMAGE_ON_SELF`（位值 `512`）。
- Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖默认值、规则与地图覆盖及非法值回退、放行条件真值表、摘要、策略存档往返、旧能力拒绝、回放和卸载清理。双端联机、完整录像和实机伤害场景尚未验证。

## P08 飞机开火保留乘客

在规则或地图的 `[General]` 节设置默认值，并在武器节按需覆盖：

```ini
[General]
AircraftWeapon.KickOutPassengers=true ; boolean，默认 true

[SOMEWEAPON]
KickOutPassengers=                    ; boolean，默认继承 [General]
```

- 飞机装载乘员后由原开火入口尝试开火时，原版会先强制卸下全部乘员并返回。将该武器设为 `no` 后不再调用强制卸客，并继续原有开火流程；保留的是机内乘客状态，不修改手动卸载、跳伞、坠毁或其它卸客规则。
- 每武器值支持规则与地图覆盖；有效地图值覆盖规则值，无法解析的地图值沿用规则值，空的或 `<default>` 的地图值回退到 `[General]` 的对应键。未写该键时默认继续原版卸客行为。
- 已有 `configure_weapon` 在生效时返回武器标志 `PH_NO_KICK_OUT_PASSENGERS = 1u << 10`，不增加回调参数或类型字段。插件只在配置阶段读取一次，宿主运行时只查询已保存的标志，不重读 INI、不扫描对象，也不产生新分配。标志进入规则摘要、联机握手、策略块及原生录像校验；接口表 `capabilities` 必须发布能力位 `PH_TECHNO_CAP_NO_KICK_OUT_PASSENGERS`（位值 `256`）。
- Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖默认值、规则与地图覆盖及非法值回退、全局继承与覆盖、摘要、策略存档往返、旧能力拒绝、回放和卸载清理。双端联机、完整录像和实机飞机开火场景尚未验证。

## P08 基地中心忽略类型

在规则或地图的任意技术类型节设置：

```ini
[SOMETECHNO] ; TechnoType
IgnoreForBaseCenter=false ; boolean，默认 false
```

- 设为 `yes` 时，该类型不参与建筑所属方中心的重新计算，也不计入开局基地中心的起始技术类型统计。原版对建筑、有效位置、存活与归属的筛选以及其它类型保持原样。规则与地图布尔值按首个有效字符判定，有效地图值覆盖规则值，缺失或无法解析的地图值沿用规则值。
- 插件只在规则配置阶段为各类型读取一次，并通过已有 `configure_type` 返回类型标志 `PH_IGNORE_FOR_BASE_CENTER = 1u << 24`。该位与 `PH_FREE_MCV` 位于不同的值域，不冲突。存在活动类型时规则摘要的全局特性置 `PH_HAS_IGNORE_FOR_BASE_CENTER = 1u << 12`（只作摘要，不是逐类型标记）。宿主运行时按当前类型查询已保存的类型位，不重读 INI、不扫描类型集合，也不产生新分配。该位进入规则摘要、联机握手、策略块及原生录像校验；接口表 `capabilities` 必须发布能力位 `PH_TECHNO_CAP_IGNORE_FOR_BASE_CENTER`（位值 `1024`）。
- Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖默认关闭、规则与地图覆盖及非法值回退、类型标志、建筑中心与开局基地中心用途、摘要、策略存档往返、旧能力拒绝、回放和卸载清理。双端联机、完整录像和实机 AI 行为尚未验证。

## P08 禁用目标选择提前返回

在规则或地图的 `[General]` 节设置：

```ini
[General]
DisableOveroptimizationInTargeting=false ; boolean，默认 false
```

- 原版搜索目标对象时，在四分之一或一半搜索半径找到候选便提前返回。设为 `yes` 后仍保持原版遍历顺序、评分和同分取舍，但在找到对象后继续遍历完整搜索范围，只返回完整范围内的最高评分目标。仅在无对象时评估可返回单元格的分支不变。
- 规则与地图值只在配置阶段读取一次；有效地图值覆盖规则值，无法解析的地图值沿用规则值。插件通过已有 `configure_global` 返回全局标志 `PH_DISABLE_OVEROPTIMIZATION = 1u << 5`，不新增长度或逐类型字段。此位属于全局策略字，不用作 `summary.features` 位，避免和同值的逐类型计时器覆盖标志混淆；它仍参与规则摘要、联机握手、策略块及原生录像校验。
- 接口表 `capabilities` 必须发布共同能力位 `PH_TECHNO_CAP_TARGETING_OPTIONS`（位值 `2048`）。旧插件缺少该位时保持原版行为；保存读档拒绝带此策略却未声明能力的条目。回放时以重新配置后的规则摘要匹配本项。
- Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖默认关闭、规则与地图覆盖及非法值回退、摘要、策略存档往返、旧格式与旧能力拒绝、恢复、回放和卸载清理。双端联机、完整录像和实机目标选择结果尚未验证。

## P08 飞机租借状态覆盖

在飞机类型的规则节或地图节设置：

```ini
[SOMEAIRCRAFT] ; AircraftType
IsALoaner=     ; boolean，默认未设置
```

- 未设置时，飞机进入地图后继续按原版类型可选择性、可降落性和首武器摄像标志决定 `IsALoaner`。显式设置后，该值在飞机成功进入地图时覆盖原版推导结果，`false` 也能清除原版会设置的标志。此选项只作用于飞机类型，不改变其它类型或后续任务/卸载逻辑。
- 规则与地图布尔值按首个有效字符判定；有效地图值覆盖规则值，缺失或无法解析的地图值沿用规则值。已有 `configure_type` 返回类型标志 `PH_AIRCRAFT_IS_A_LOANER_SET = 1u << 16`，显式真值另设 `PH_AIRCRAFT_IS_A_LOANER = 1u << 17`。宿主仅保留飞机类型的两位，并在保存校验时拒绝只有值没有 SET 的条目。宿主运行时只按类型查询已保存的标记，不重读 INI、不扫描类型或对象，也不产生新分配。
- 类型标志不写入 `summary.features`，但参与规则摘要、联机握手、策略块及原生录像校验。接口表 `capabilities` 必须发布共同能力位 `PH_TECHNO_CAP_TARGETING_OPTIONS`（位值 `2048`）；旧插件缺少该位或未设置显式值时保持原版行为。
- Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖默认保留原版、规则与地图覆盖及非法值回退、非飞机类别无效、摘要、策略存档往返、旧格式及缺少能力位或孤立值拒绝、恢复、回放和卸载清理。双端联机、完整录像和实机飞机生命周期尚未验证。

## P08 从自身位置自动索敌

在任意技术类型的规则节或地图节设置：

```ini
[SOMETECHNO]                          ; TechnoType
AutoTargetOwnPosition=false           ; boolean，默认 false
AutoTargetOwnPosition.Self=false      ; boolean，默认 false
```

- 设为 `yes` 后，该类型不再通过原版索敌寻找附近合适的对象。默认以自身所在格为目标，由原版强制攻击规则选择武器；同时把 `.Self` 设为 `yes` 则以对象自身为目标，继续遵循普通目标与武器选择规则。仅设置 `.Self` 不会开启该策略；关闭主键或设为非法值回退后恢复原版索敌。使用方仍需避免目标类型上 `CanPassiveAquire=false` 等原版设置阻止索敌调用。
- 规则与地图值按首个有效字符判定布尔值；有效地图值覆盖规则值，无法解析的地图值沿用规则值。已弃用的 `AutoFire` 和 `AutoFire.TargetSelf` 仍分别作为这两个键的别名，同时存在时新键覆盖别名。
- 已有 `configure_type` 返回类型标志 `PH_AUTO_TARGET_OWN_POSITION = 1u << 18`，同时设置 `.Self` 时另返回 `PH_AUTO_TARGET_OWN_POSITION_SELF = 1u << 19`。宿主清除没有主标志的 `.Self`，保存校验也拒绝孤立位。插件只在配置阶段读取一次，宿主运行时只查询已保存的类型标志，不重读 INI、不扫描类型或对象，也不产生新分配。标志进入规则摘要、联机握手、策略块及原生录像校验；接口表 `capabilities` 必须发布共同能力位 `PH_TECHNO_CAP_COMBAT_TARGETING = 1u << 12`（位值 `4096`）。旧插件缺少该位时保持原版。
- Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖默认关闭、规则与地图覆盖及非法值回退、新旧键优先级、孤立 `.Self` 拒绝、摘要、策略存档往返、旧格式与能力拒绝、恢复、回放和卸载清理。直接索敌入口尚未做自动化行为或实机验证。

## P08 盖特降档重置

在任意技术类型的规则节或地图节设置：

```ini
[SOMETECHNO]        ; TechnoType, IsGattling=yes
RateDown.Reset=false ; boolean，默认 false
```

- 仅对 `IsGattling=yes` 的类型生效。设为 `yes` 后，清除或更换目标时立即把 `GattlingValue` 与 `CurrentGattlingStage` 归零，不再等待原版逐帧降档；此前已进入降档阶段时调用原版 `GattlingRateDown(0)` 停止该状态。攻击移动清除、恢复或设置目标时也使用同一规则。关闭该键、非盖特类型和其它原版路径保持不改。
- 规则与地图值按首个有效字符判定布尔值；有效地图值覆盖规则值，无法解析的地图值沿用规则值。已有 `configure_type` 返回类型标志 `PH_RATE_DOWN_RESET = 1u << 20`，不增加回调参数或公共结构字段。插件只在配置阶段读取一次，宿主运行时只查询已保存的类型标志，不重读 INI、不扫描类型或对象，也不产生新分配。该标志进入规则摘要、联机握手、策略块及原生录像校验；接口表 `capabilities` 必须发布共同能力位 `PH_TECHNO_CAP_COMBAT_TARGETING = 1u << 12`（位值 `4096`）。旧插件缺少该位时保持原版。
- Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖默认关闭、规则与地图覆盖及非法值回退、盖特类型限制、清零与停止降档、非盖特类型无影响、摘要、策略存档往返、旧格式与能力拒绝、恢复、回放和卸载清理。完整对局中的换目标节奏与实机表现尚未验证。

## P08 工厂与矿石精炼器供电

在建筑类型的规则节或地图节设置：

```ini
[SOMEBUILDING]
FactoryPlant.Powered=false ; boolean，默认 false
OrePurifier.Powered=false  ; boolean，默认 false
```

- `FactoryPlant.Powered=yes` 仅在设施供电时保留原版工厂成本增益，`OrePurifier.Powered=yes` 仅在设施供电时保留原版矿石精炼收入增益。两项不会自行赋予建筑工厂或精炼器能力，也不改变没有相应原版能力的建筑。有效供电要求所属方总电力充足且没有停电计时、建筑单独开启供电且在线；受策略约束的离网设施不贡献增益，同一所属方的其它在线设施或未受策略约束的设施继续按原版贡献。每座设施独立判断，恢复供电后立即生效；关闭策略后仍按原版处理。
- 规则与地图值只在配置阶段读取一次，有效地图值覆盖规则值，无法解析的地图值沿用规则值。已有 `configure_type` 对建筑返回类型标志 `PH_FACTORY_PLANT_POWERED = 1u << 21`、`PH_ORE_PURIFIER_POWERED = 1u << 22`；其数值与部分全局策略标志重合，但只能用于建筑类型，宿主与保存校验分别检查标志、类别与接口能力。能力位 `PH_TECHNO_CAP_FACILITY_POWER = 1u << 13`（位值 `8192`），旧插件缺少该位时保持原版。
- 标志进入规则摘要、联机握手、策略块和原生录像校验，不写入 `summary.features`。没有启用策略时，成本查询和精炼器计数保持原版路径；启用后只检查现有工厂或精炼器，每次交付只统计一次并在扣到零时停止，不逐帧扫描对象。Release 引擎、Phobos 独立检查及联合原生夹具通过，真实卸矿循环、双端联机与实机表现尚未验证。

## P08 克隆设施供电

在建筑类型的规则节或地图节设置：

```ini
[SOMEBUILDING]
Cloning.Powered=false ; boolean，默认 true
```

- 原版克隆出车要求设施在线供电；`Cloning.Powered=false` 取消这一供电门槛，其它原版条件保持。`Cloning.Powered=true` 或省略时仍要求供电。该键只控制现有克隆设施，不自行赋予建筑克隆能力，也不改变克隆单位的生产或出厂流程。
- 规则与地图值只在配置阶段读取一次，有效地图值覆盖规则值，无法解析的地图值沿用规则值。已有 `configure_type` 对建筑返回类型标志 `PH_CLONING_POWERED_OFF = 1u << 23`，仅在显式关闭时设置；其数值与部分全局策略标志重合，但只能用于建筑类型。宿主与保存校验分别检查标志、类别与接口能力。能力位 `PH_TECHNO_CAP_CLONING_POWER = 1u << 14`（位值 `16384`），旧插件缺少该位时保持原版。
- 标志进入规则摘要、联机握手、策略块和原生录像校验，不写入 `summary.features`。运行时只在既有克隆候选处读取已保存的类型标志，不重读 INI、不新增对象遍历或缓存；没有活动策略时继续原版判断。Release 引擎、Phobos 独立检查及联合原生夹具通过，真实对局中的克隆出车、双端联机与实机表现尚未验证。

## 方向装甲

N126 和 X004 使用 `yr.directional.armor` v1。单人未录制对局中，`[CombatDamage]` 提供 `DirectionalArmor`、`DirectionalArmor.FrontMultiplier`、`SideMultiplier`、`BackMultiplier`、`FrontField` 和 `BackField` 的默认值，后四个键同样带 `DirectionalArmor.` 前缀。载具节逐键覆盖。弹头需开启 `Directional`，`Directional.Multiplier` 与对应扇区倍率相乘。正面与背面半角分别为各自 Field 乘 90 度，限制在 0 至 90 度，按车体朝向左右对称。正面含边界，背面不含边界，剩余为侧面。非零伤害缩放后截断为零时保留原符号的 1 点。

宿主在弹体爆炸时读取飞行方向，瞬发弹按发射点和目标点计算。实际应用限载具和舰船、距爆心至多 64 lepton、未强制忽略防御的有效命中。入向在发射者离场后仍可用于装甲判定。万花镜 10.15 可以独立选择记录扇区，记录使用实际来袭武器以及方向倍率前的伤害。没有万花镜时方向装甲照常工作。反射弹仍受装甲影响，不重复记录。

配置随原有类型和弹头注册一次，不重复遍历类型表。命中时查询配置索引，调用栈只传递当次弹体和具体目标的借用数据，退出后清除，嵌套爆炸不沿用外层来向。护盾、自定义轨迹和非弹体伤害暂未接入。

## 电厂增幅器

N020 已接入单人非录制模式的建筑发电与已安装插件。建筑节可用 `PowerPlantEnhancer.AffectTypes` 指定目标建筑类型，兼容旧键 `PowerPlantEnhancer.PowerPlants`。`PowerPlantEnhancer.Range` 按格读取，非正值不限距离。`PowerPlantEnhancer.MaxCount` 为同类型正数上限。`PowerPlantEnhancer.Factor` 默认 1，`PowerPlantEnhancer.Amount` 默认 0。各类有效来源的倍率相乘，每个发电组件独立四舍五入，合计后按建筑血量折算一次，再加固定值。BioReactor.Power 由宿主在倍率前并入。缺少万花镜时保留原版乘员贡献。移动单位、范围提示和联机同步尚未接入。

通过 `yr.power.enhancer` v1 向宿主提供配置与结算，DLL 不持有建筑指针。注册只反查当前规则明确列出的类型。宿主随建筑出现、消失、转属与通电变化维护所属方及类型索引，读档复用建筑索引重建。无限范围读取组大小。有限范围在电力查询时仅核对匹配类型的活动来源，距离由每座目标建筑的实际位置决定，为所有目标缓存配对会增加建造、转属和停电时的级联更新。独立构建与两项 CTest 已通过。

## P08 发电厂伤害系数

在建筑类型的规则节或地图节设置：

```ini
[SOMEBUILDING]
PowerPlant.DamageFactor=1.0 ; floating point or percent，默认 1
```

- 原版受损发电厂的正供电按 `HealthRatio` 衰减。`PowerPlant.DamageFactor=1` 保留该行为；`0` 忽略损伤对正供电的影响；其它系数按 `1 - 系数 + 系数 * HealthRatio` 缩放最终输出并向零截断，非正结果取零，超过 `int` 上限时饱和。负系数可使受损建筑输出高于未衰减值，较大的正系数在低健康比例时可把输出降为零。只影响原本启用且最终供电为正的建筑的输出，不改耗电、启用状态、额外供电的生成或其它规则。
- 普通浮点值和带百分号的写法均可使用。规则与地图值只在配置阶段读取一次，有效地图值覆盖规则值，无法解析或非有限的地图值沿用规则值，地图值 `1` 可关闭规则值。`-0` 规范为 `+0`；其余有限系数保存为 IEEE-754 binary32 位模式。
- 插件通过已有 `configure_type` 对建筑返回类型标志 `PH_POWER_PLANT_DAMAGE_FACTOR = 1u << 25`，并通过追加在 `capabilities` 之后的 `configure_power_plant_damage` 回调发布系数，新接口前缀为 96 字节。新能力位 `PH_TECHNO_CAP_POWER_PLANT_DAMAGE = 1u << 15`（位值 `32768`）；旧插件缺少回调或能力位时保持原版。标志与系数进入规则摘要、联机握手、策略块和原生录像校验，不写入 `summary.features`。
- 默认不启用时沿用原版代码路径。启用后运行时只按当前类型查询一次已保存的系数并做常数次算术；不重读 INI、不遍历对象或类型、不新增缓存。Release 引擎、Phobos 独立检查及联合原生夹具通过，覆盖规则与地图覆盖、非法值回退、受损输出、零与负系数、饱和、摘要与能力、策略存档往返和旧格式拒绝、恢复、回放及卸载清理。完整对局中的供电重算频率、停电切换实测、双端联机及实机表现尚未验证。

## 来源

功能语义对照 Phobos-Mix 的 Mix-ECpack 分支 c88edc51 与本地扩展，接口取自 ra2-decomp 的 modern/x64 工作区。保留相应贡献者的版权。代码按 GPL-3.0-or-later 发布，详见 [LICENSE.md](LICENSE.md)。

## S1 只读样例

仅测试。`YRPP_S1_PROBE=ON` 让本 DLL 在 connect 时通过 [yr.techno.reader ABI 1](sdk/techno_ref_api.h) 绑定基础 `read` 和可选 `read_foot`，在 disconnect 时解除绑定。[本地 C++ 视图](sdk/yrpp_read.hpp) 只复制数据。`YRPP_S1_Read` 供引擎 `tools/test-yrpp-s1.ps1` 对照使用，默认构建不导出。缺少新尾部时仍可读基础属性，不能把无空间信息当作空格或静止。宿主负责校验场景及登记身份。没有增加移动命令、逐帧订阅或对另一插件的依赖。

## S2 建筑让路对照

`-DYRPP_S2_PLACEMENT=ON` 仅供隔离实验，默认关闭。在 `Phobos.ExtendedBuildingPlacing` ABI 1 的 [可选表尾](sdk/placing_candidates.h) 发布 `select`，用 [MotionView](sdk/yrpp_read.hpp) 读取宿主本次提供的运动状态，每批最多 32 项。宿主复核位掩码，负责出口和移动命令。旧宿主可继续使用原表前缀，缺少回调时仍由宿主筛选。没有增加 DLL 导出或万花镜依赖。

配套宿主的 `tools/test-yrpp-s2.ps1 -PhobosSource ../Phobos-x64` 可复跑两种 Release 构建、独立测试和实际 DLL 让路对照。旧版的速度判断与 x64 的目的地判断有差异。保留 x64 规则，暂不推广这项接口。

## S4 通用 SDK

[超时空小队脚本 10104](src/team_chrono.cpp) 已用 [CoordStruct](sdk/yrpp_coord.hpp) 计算 XY 距离，保留偏移计算中的小数，最终才转为地格。`CellClass::Coord2Cell` 在转换时会截断，不能用于提前取整。该改动无新增 DLL 依赖或宿主调用。

[帧计时器](sdk/yrpp_timer.hpp) 要求显式传入模拟帧。[目标筛选](sdk/yrpp_target.hpp) 使用调用者提供的已知事实。Phobos 走 `YRpp::EnumFunctions`，万花镜的阵营位定义有差异，禁止直接互转。普通版工程师突袭通过 `ReviewAt` 保持 20 帧复查、1200 帧优先超时。宿主保留原生选址、发令和读档职责。

## S5–S9 本地联调

`YRPP_S1_PROBE=ON` 额外导出 `YRPP_CellEligible` 和 `YRPP_ReadArea`，普通构建关闭。测试函数使用[随附的单格筛选](sdk/yrpp_cell.hpp)，对照旧版 `src/Utilities/EnumFunctions.cpp` 的 `AreCellAndObjectsEligible`。空格判断先看顶层链首，再逐个核对地面对象。Phobos 掩码 9 允许本人和被动国家，保留与万花镜普通掩码的差异。

[读取表](sdk/techno_ref_api.h) 保留 40 字节前缀，48 字节可读所属方关系，56 字节可按层读一格，64 字节可读半径 0～3 的分层方格。多格占用按首次出现排序，保留每个对象的占格位图。仅在离线模拟期间使用。旧表、缺失服务或断开连接时，缺少的操作返回不可用。查询失败时不能使用筛选结果。对象引用仅供本局重新解析，不能写入存档。效果摘要按当前对象重新读取，受控易主、效果命令、场景变量及随机采样均由宿主授权和验证，普通 DLL 未增加命令提交或逐帧订阅。

## S10–S15 SDK 试移植

[规则读取](src/rule_views.cpp)通过[随附 SDK](sdk/yrpp_ini.hpp)处理规则和地图覆盖，保留字段的有效位、字符串及百分数语义。小队脚本 10100、10101、10102 使用[同步成员游标](sdk/yrpp_events.hpp)。每次选中一名成员至多提交一个决定。领队选择及跟随仍分两次，由宿主处理停机、返航和任务提交。仅联调版导出 `YRPP_ReadStatus`，普通版没有新增导出。原清单状态和玩法开关不变。

## 第六阶段独立验证

随仓公开头对齐 YRpp-x64 SDK 6.0.26。默认 x64 Release 仅需本仓源码与 VS2026 v145。在独立构建目录开启 BUILD_TESTING 后运行 CTest。生命周期测试默认仅加载 Phobos，如需显式联调可向 yr_phobos_lifetime.exe 依次传入 Phobos 和可选协作 DLL 的绝对路径，测试会分别用两种顺序装载并断开双方。测试不启动游戏。

当前实现与离线边界见[逐项清单](PORTING-CHECKLIST.md)和[实际服务表](PORTING-IDS.md)。不接管通用寻路优化与战争迷雾底层修复。联机、回放、存读档及实机表现需独立验证。
