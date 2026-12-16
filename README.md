# Phobos-x64

面向 ra2-decomp 原生 x64 引擎的可选扩展，按模块移植 Phobos-Mix 的新增功能。原版和 Ares 修复由引擎维护。旧版 Phobos-Mix、万花镜 Telescope 和本仓库独立维护。

## 构建和运行

在 VS 2026 开发者终端进入本仓库，使用 v145 和 CMake 4.2 或更高版本。

```powershell
cmake --preset v145-x64
cmake --build --preset v145-x64
ctest --preset v145-x64
```

DLL 输出到 `build/v145-x64/Release/Phobos-x64.dll`。独立编译使用 [SDK 快照](sdk/extension.h)，无需引擎源码。运行需要支持 V2 及可选显示接口的 gamemd_x64.exe。禁止用它替换 Win32 游戏的 Phobos.dll。

如果引擎位于同级 ra2-decomp，先构建对应的 Release 引擎，再从本仓库执行下面的路径检查。换成独立游戏数据目录后去掉 `-CheckOnly` 可以启动。

```powershell
..\ra2-decomp\tools\start-phobos-x64.ps1 -GameDir 'D:\CnC：War of Dawn vR1.0.0' -PluginPath '.\build\v145-x64\Release\Phobos-x64.dll' -CheckOnly
```

引擎也可以通过 YR_PHOBOS_DIR 引入这个仓库。此时用引擎接口头构建，输出到引擎 Release 目录。引擎内的测试链接真实宿主，独立测试从导出入口加载 DLL。修改接口时保持 V2 前缀和调用约定，更新 SDK 快照并分别跑两组测试。

## 进度

| 批次 | 功能 | 验收 |
| --- | --- | --- |
| P00 | 原生 DLL 启停及接口协商 | Release 通过 |
| P01 | 资金显示步长、电力差值、Weeds 计数 | 自动化通过，待实机 |
| P02 | 矿车、四页签生产进度、超武计时器排序与百分比 | 自动化通过，待实机 |
| P03 | 双向服务、SelectedDisplay、超武侧栏、协议按钮、换肤及字幕 | 待实现 |
| P04–P10 | 类型和同步基础、地图脚本、生产、对象效果、战斗、AI、环境与发布 | 待实现 |

- [引擎移植计划及配置](../ra2-decomp/modern/PHOBOS-EXTENSION.md) 保留各批次接点、配置示例和回归记录。
- [万花镜联动清单](TELESCOPE.md) 记录两个方向的接口和兼容要求。当前没有可运行的 x64 万花镜模块。
- [插件源代码](src/sidebar.cpp)、[独立回归](tests/standalone.cpp) 和 [宿主回归](tests/check.cpp)。

## 来源

功能语义对照 Phobos-Mix 的 Mix-ECpack 分支 c88edc51 与本地扩展，接口取自 ra2-decomp 的 modern/x64 工作区。保留相应贡献者的版权。代码按 GPL-3.0-or-later 发布，详见 [LICENSE.md](LICENSE.md)。
