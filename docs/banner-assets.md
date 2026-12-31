# 静态轮播图与字体

配置文件统一放在 `run/server/www/config/`：

- `banner.json`：按 desktop/mobile、light/dark 分组，数组中的图片路径按顺序播放。
- `fonts.json`：包含字体文件列表、字族和回退顺序。

JSON 内的图片和字体路径相对于站点入口目录（不是 config/ 目录），使用 `Images/...`、`font/...`，不要加开头的 `/`，以兼容 GitHub Pages 的项目子目录。

通过配置编辑器更新图片和字体设置后重新生成站点即可，字族名称需与字体文件内部名称一致。

WASM 以入口页面所在目录（document.baseURI）为资源基址；桌面开发默认访问 http://localhost:8000/。可以使用 Flask 预览服务提供这些文件，多线程 WASM 还需配置 COOP/COEP 响应头；仓库提供的 `run/serve-wasm.ps1` 已包含该配置。不再提供 `/api/home/banner`。

ConfigManager 在启动时下载并解析轮播清单。轮播控件在配置和字体就绪后创建，构造时自行取得地址表并选择分组；跨越1024px、切换主题时使用内存中的地址表，不重新下载清单，并保留现有双槽位与淡入淡出效果。按6秒周期预取和切换；图片未就绪时保留当前画面、继续下一张。BasicFramework 构造时调用 AppResources；后者先委托 ConfigManager 并行加载配置，再由 FontManager 并行下载、注册并应用字体，完成后通知窗口统一创建轮播等首页界面。必需配置或字体失败时在窗口显示错误；轮播图仍在界面创建后按原逻辑异步加载。

轮播控件通过 `AppResources::loadImage` 取得 `QImage`，由 Quick 创建纹理。`BasicFramework` 提供横幅是否可见及是否应播放动画的信息。短距离滚动暂停动画，隐藏或滚离视口超过一屏时清空两层图片并取消未完成的请求。返回后按记录的索引重新加载当前图，再根据轮播设置决定是否预取下一张。

分组示例图片的来源和许可见[轮播图片来源](../resource/BANNER-ASSETS.md)。

首页其他区域也已改用独立静态 JSON；部署前运行 `python -m generator.build`，见 `docs/static-home.md`。
