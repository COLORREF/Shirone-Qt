# 静态轮播图与字体

配置文件统一放在 `run/server/www/config/`：

- `banner.json`：按 desktop/mobile、light/dark 分组，数组中的图片路径按顺序播放。
- `fonts.json`：需要下载并注册的字体路径数组。

JSON 内的图片和字体路径相对于站点入口目录（不是 config/ 目录），使用 `Images/...`、`font/...`，不要加开头的 `/`，以兼容 GitHub Pages 的项目子目录。

更新 JSON 和对应图片/字体后重新发布静态目录即可，无需重新编译 Qt。字体文件的内部字体族名称仍需与界面使用的 Outfit / Yozai Medium 匹配。

WASM 以入口页面所在目录（document.baseURI）为资源基址；桌面开发默认访问 http://localhost:8000/。可以使用 Django 或静态 HTTP 服务提供这些文件，多线程 WASM 还需配置 COOP/COEP 响应头；仓库提供的 `run/serve-wasm.ps1` 已包含该配置。不再提供 `/api/home/banner`。

AppResources 在启动时下载并解析轮播清单。轮播控件在配置和字体就绪后创建，构造时自行取得地址表并选择分组；跨越1024px、切换主题时使用内存中的地址表，不重新下载清单，并保留现有双槽位与淡入淡出效果。按6秒周期预取和切换；图片未就绪时保留当前画面、继续下一张。BasicFramework 构造时调用 AppResources；后者委托 ResourceManager 并行下载十份首页配置、轮播清单与字体清单，再并行下载字体，解析配置、注册并应用字体后通知窗口统一创建轮播等首页界面。必需配置或字体失败时在窗口显示错误；轮播图仍在界面创建后按原逻辑异步加载。

轮播控件自行调用 AppResources::requestImage 请求图片；AppResources 委托 ResourceManager 下载字节，在统一槽函数中解码，再通过 imageReady 信号交给轮播控件显示。BasicFramework 不参与图片请求或结果处理。

分组示例图片的来源和许可见[轮播图片来源](../../../resource/BANNER-ASSETS.md)。

首页其他区域也已改用独立静态 JSON；部署前运行 `python build_static.py`，见 `docs/static-home.md`。
