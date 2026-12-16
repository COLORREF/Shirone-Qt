# 颜色管理

`ThemeModeController` 管理明暗模式。`DisplaySettings` 从 [display.json](../run/server/content/shirone/config/display.json) 接收本次浏览的显示默认值，只有色相、风格或规范变化时才通知 `Palette` 更新配色。`Palette` 发送 `appColorChange`，控件通过 `ColorRole` 更新绘制缓存或样式。预览色点使用当前规范、色相和明暗模式查询目标风格，不切换全局配色。

- `Profiles/Palette/ShironeSchemes.json` 记录风格、规范和角色的排列顺序。
- `ShironeSchemes.rgb` 按风格、规范、整数色相、明暗、角色的顺序连续存储 sRGB 三字节值。9 种风格 × 2 套规范 × 360 个色相 × 2 种模式 × 51 个角色共 1,982,880 字节。色相 360 与 0 共用一组数据。
- `ColorProfile.json` 保留内置默认色相、语义映射和固定色。页面浅色使用 surfaceContainerLow，深色使用 surface。卡片浅色使用 surfaceContainerLowest，深色使用 surfaceContainerHigh。固定色采用 `#RRGGBB` 或 `#RRGGBBAA`。

新增应用角色时同步注册 JSON 映射。正文使用 OnSurface 或 OnSurfaceVariant，DeepText 对应 OnPrimary，仅供主色背景上的文字使用。

## 更新色表

在 `reference/Shirone` 安装参考项目锁定的依赖后，从本项目根目录使用 Node.js 24 或更高版本运行以下命令。

```powershell
node resource/Profiles/Palette/export-schemes.mjs
```

脚本直接调用参考项目 `src/utils/mc-utils.ts` 的 `resolveScheme`。更新时一并替换索引与 RGB 文件。客户端构建及运行时无需 Node.js 或参考仓库。
