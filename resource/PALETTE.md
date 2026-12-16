# 颜色管理

`ThemeModeController` 管理明暗模式。`DisplaySettings` 从 [display.json](../run/server/content/shirone/config/display.json) 接收本次浏览的显示默认值，只有色相、风格或规范变化时才通知 `Palette` 更新配色。`Palette` 发送 `appColorChange`，控件通过 `ColorRole` 更新绘制缓存或样式。预览色点使用当前规范、色相和明暗模式查询目标风格，不切换全局配色。

## 同步生成与查询

首次调用 `Palette::instance()` 时，构造函数同步调用 [generateSchemes](../src/Core/Paltette/Internal/Schemes.cpp)。生成器以 HCT 色相、色度 60 和明度 50 为种子，使用 Material 默认对比度和 phone 平台规则。生成时暂存各色阶的明度搜索结果，共用同一种子的色温计算，返回后释放临时缓存。

`Palette` 持有只读的 `std::vector<QRgb>`。从外到内依次按风格、规范、整数色相、明暗模式和 `ColorRole` 索引。9 种风格 × 2 套规范 × 360 个色相 × 2 种模式 × 51 个角色共 660,960 项，占 2,643,840 字节。色相 360 与 0 共用一组数据。切换配色和预览都直接查表。

- 2025 规范单独实现 tonalSpot、vibrant、expressive 和 neutral。其余五种风格沿用 2021 结果，与参考项目一致。
- 风格和规范的顺序见 [Schemes.h](../src/Core/Paltette/Internal/Schemes.h)。原始颜色角色从 `Primary` 到 `ErrorDim`，应用语义角色从 `PageBg` 开始。
- `ColorProfile.json` 保留内置默认色相、语义映射和固定色。页面浅色使用 surfaceContainerLow，深色使用 surface。卡片浅色使用 surfaceContainerLowest，深色使用 surfaceContainerHigh。固定色采用 `#RRGGBB` 或 `#RRGGBBAA`。

新增应用角色时同步注册 JSON 映射。正文使用 OnSurface 或 OnSurfaceVariant，DeepText 对应 OnPrimary，仅供主色背景上的文字使用。

## 参考实现与校验

[Material Color Utilities](https://github.com/material-foundation/material-color-utilities/tree/e7dd2e6b54aa20d9a820aa11598a020e04ff9aa1/cpp) 的 C++ 子集位于 [Internal/Material](../src/Core/Paltette/Internal/Material)，保留 [Apache-2.0 许可](../src/Core/Paltette/Internal/Material/LICENSE)。配色规则对应 Shirone 的 `mc-utils.ts` 与 `@material/material-color-utilities@0.4.0`。构建和运行均无需 Node.js、参考仓库或外部色表。

校验时按上述顺序将每项拆成 R、G、B 三个字节，忽略不透明的 Alpha 通道。基线来自提交 `5dced68` 的 `ShironeSchemes.rgb`，SHA-256 为 `cede474ce01b7441520718a4ba3c74ad06170e83e0032ea12f669debcb790eb3`。

## 首次构造耗时

2026-12-17 在同一台 Windows 11 机器上使用 Qt 6.12.1 Release 测量，三个环境依次运行，每个环境 5 次。桌面端每次启动新进程，WASM 在无头 Edge 159 中每次重新加载页面。基准程序链接实际的 `Palette`、主题控制器和颜色配置。

在 `QApplication` 初始化完成后用 `QElapsedTimer` 测量首次调用 `Palette::instance()` 的耗时，包含色表生成、默认角色解析与主题初始化。模块下载、Qt 启动、色表校验和页面绘制均在计时范围外。

| 环境 | 中位数（ms） | 范围（ms） |
| --- | ---: | ---: |
| Windows x64 / MSVC | 1366.45 | 1316.34–1553.01 |
| WASM 单线程 | 1463.38 | 1295.43–1676.29 |
| WASM 多线程 | 1434.00 | 1331.78–1622.77 |

全部 15 次的色表摘要均与基线一致。当前生成过程在调用线程同步执行，WASM 多线程构建也未并行计算。首次访问会阻塞调用线程，后续切换复用色表。
