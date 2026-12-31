# Shirone-Qt

提交改动前请先阅读[提交信息规范](docs/commit-message.md)，按实际改动选择类型，并用简体中文撰写提交信息。

Shirone-Qt 是一个使用 Qt/C++ 实现的个人博客前端，面向桌面和 WebAssembly，界面与交互参考 [LyraVoid/Shirone](https://github.com/LyraVoid/Shirone)。站点内容由静态 JSON 和媒体文件提供，Flask 仅用于本地预览。

当前已完成首页框架、轮播图、字体与图片加载，以及资料、音乐展示、公告、分类、系列、标签、统计和文章列表的静态数据接入。部署前运行 Python 脚本生成 JSON，Qt 客户端直接加载；分类筛选、分页在客户端处理，日历数量和运行天数由脚本预先计算。

当前资源映射见 `resource/SHIRONE-ASSETS.md`。界面图标编入 qrc，由 `src/Widgets/SvgIcon` 统一着色和缓存。

内容准备与部署流程见 [静态首页说明](docs/static-home.md)，示例原稿见 [内容目录](run/server/content/README.md)。

项目仓库：[COLORREF/Shirone-Qt](https://github.com/COLORREF/Shirone-Qt)

## 参考基准

项目以 Shirone 的 Material 3 Expressive 设计、响应式布局与交互为参考。Qt 端独立实现，具体支持范围见下方的当前进度。

当前参考源码：`reference/Shirone`，提交 `15242f730242d5e8e14fcaac87aac4f415652057`。参考仓库、依赖与缓存均不提交。

如果你想了解原项目，请访问：

- 当前参考项目：[Shirone](https://github.com/LyraVoid/Shirone)
- [在线演示](https://shirone.mysqil.com/) · [文档](https://docs.shirone.mysqil.com/)

## 技术栈

- C++20
- Qt 6：Core、Gui、Widgets、Network、QuickWidgets、Concurrent、Svg、Multimedia。需要同版本的 GuiPrivate 和 WidgetsPrivate 开发头文件，分别用于查询线程绘图能力和复用 Qt 的文字阴影滤镜。
- CMake 3.21+、Ninja、Git
- Qt for WebAssembly
- Python + Flask

## 当前进度

已完成：

- 首页主体框架与响应式尺寸计算
- 从首页卡片和归档时间轴进入[文章阅读页](docs/markdown.md)。支持按需加载 Markdown 正文、标题目录、GIF 和动态 WebP、图组轮播、数学公式、随主题变化的可缩放 Mermaid 矢量图、代码高亮与复制、宽表格预览，以及[文件树、代码树、字段卡片和富文本注解](docs/markdown.md#扩展支持)
- 桌面与 WASM 共用 [MDX 原生组件](docs/markdown.md#mdx-原生组件)，支持 Shirone 示例中的 14 种组件及静态数据映射
- [文章页尾](docs/markdown.md#文章页尾)支持版权声明、复制链接、生成带二维码的分享海报、系统分享、延伸阅读、更新提醒和相邻文章导航
- 页脚信息 UI，桌面端跟随文章列表，单列布局移至侧栏之后，支持主题配色和窄屏换行
- 固定顶部栏 UI，支持横幅透明态、实色栏与胶囊导航、桌面下拉菜单、窄屏抽屉、桌面悬停搜索与移动端全屏搜索、调色板及深浅色模式切换
- [显示设置](docs/static-home.md) 按配色、背景、布局分栏，窄屏从底部展开。支持九种配色风格、两套 Material 规范、横幅开关、可调尺寸与浓度的[背景纹理](docs/page-textures.md)、列表与双列网格和减少动效。更改仅保留到本次浏览结束
- 页面与弹层使用覆盖式滚动条，滚动结束后自动淡出。触屏优先设备扩大常用按钮和标签的点击范围，模态弹层限制背景滚动和键盘焦点
- 桌面左栏分类、系列、标签分组吸顶，窄屏恢复普通滚动；实现说明见 [侧栏局部停驻](docs/sidebar-sticky.md)
- 资料卡支持头像悬停反馈、单个带名称的社交按钮或多个连体图标按钮，按配置打开链接
- 文章区类别栏 UI，含首页、归档、分类数量徽标及横向滚动
- 分类、系列和标签侧栏支持查看全部和文章筛选。归档按年份、分类或标签分组，各组可单独折叠
- [友链页](docs/static-home.md#友链)支持按站名、简介、域名和标签搜索，按单个标签筛选和分页。可在配置编辑器中管理名片和本地头像
- [动态页](docs/static-home.md#动态)展示本地 Markdown 动态，支持置顶、心情、地点、标签搜索、分批加载、图集预览和原图灯箱
- [番剧页](docs/static-home.md#番剧)支持海报网格、横向列表、追番状态筛选和观看进度。可在配置编辑器中维护本地清单、个人评分和封面
- [站点罗盘](docs/static-home.md#站点罗盘)按分组展示常用网站。支持按站名、简介和域名搜索，筛选结果可分享。分组、站点、图标和本地图片均可在配置编辑器中维护
- [相册页](docs/static-home.md#相册)支持按标题、说明、地点和标签查找相册。照片可按网格或瀑布流排列，点击缩略图查看原图。支持本地目录和外链清单
- 公告支持关闭和底部操作链接。音乐支持本地按钮和滑块状态展示，日历支持按发文月份跳转、年度热力图和当日文章列表，统计区分内容与运行信息
- 首页 Banner 异步供图、QML 双图层轮播、四种 Ken Burns 运镜、交叉淡入淡出及主题遮罩
- 打字机文字组件
- 波浪形视觉组件
- 系统深浅色监听与应用主题切换基础
- 启动时并行异步加载全部配置，再并行下载字体，应用字体后创建首页；图片异步加载
- Flask 静态文件预览；轮播图和字体从静态 JSON 清单加载
- Python 部署前导出首页各部分独立 JSON、公开文章摘要及统计
- 控件统一通过 `AppResources` 访问资源。内部由 `ConfigManager`、`FontManager`、`ImageManager` 分别处理配置、字体和图片，`NetworkManager` 负责异步下载。`ContentWidget` 协调首页分页和归档导航，`ArchivePage` 展示分组卡片和分类、系列、标签索引，`CalendarCard` 从日历计数生成年度热力图，按发布日期关联文章摘要
- 首页控件由数据驱动：分类栏筛选、文章分页、日历切月、统计/分类/系列/标签/公告/音乐/资料卡动态更新
- [Markdown 阅读](docs/markdown.md)支持按需加载 GitHub 仓库信息、行内语音及视频播放。正文语音和直链视频统一使用 Qt Multimedia。桌面端点击 YouTube、Bilibili 和 AcFun 卡片后，系统默认浏览器会打开视频原页。WASM 支持正文内嵌播放和封面预加载。见 [WASM 补丁与实测](docs/wasm.md#正文音视频)
- Windows 桌面端与 WebAssembly 运行路径的基础适配

计划中：

- 文章解密
- 独立系列详情页与篇章导航
- 正文全文搜索、评论等扩展功能
- GitHub Pages 等静态托管部署验证
- 生产托管平台的发布流程
- 更多浏览器与移动端的 WebAssembly 兼容性验证

所有配置通过 `ResourcePath.h` 引入手动维护的 Qt `ConfigId` 枚举，统一通过元对象取得枚举名称并拼成 `config/<名称>.json`。`BasicFramework` 构造时启动独立单例 `AppResources`；全部配置并行加载并解析、字体下载注册就绪后统一创建轮播等首页子控件。`main` 只创建和显示窗口。轮播容器转发当前图片地址表，QML 管理双图层、预取和切换；控件内的 Quick 适配调用 AppResources::requestImage(url, requester, false)，接收 imageReady(QImage) 后直接交给 Quick 创建纹理，不生成预缩放显示缓存。图片统一通过 requestImage 请求，请求完成时始终发送 imageReady（下载或解码失败时为空图）；needPixmap 默认为 true，随后按需转换并发送 pixmapReady（失败时同样为空图），现有 QWidget 控件保持默认调用。图片不自动重试；轮播收到空图后统一清空背景并停止动画及后续请求，不区分失败阶段。首页各部分分别读取 `profile.json`、`music.json`、`announcement.json`、`categories.json`、`series.json`、`tags.json`、`stats.json`、`home_text.json`、`top_bar.json`、`footer.json`、`display.json`、`post_list.json`、`sidebar.json`、`posts.json`、`archive.json`、`calendar.json`。文件直接提供对象或数组，不使用 API 信封与 revision。头像、音乐封面和文章封面由对应控件调用 `AppResources::requestImage` 请求；`ImageManager` 解码后由 `AppResources` 转发 `pixmapReady` 信号，控件按请求者和地址接收图片，父布局不参与图片处理。首页一次读取全部公开文章摘要并为每篇文章创建一张卡片。归档按文章 ID 引用摘要，首页分页复用卡片，布局中只放当前页的文章（默认每页 8 篇）。卡片显示时请求封面，隐藏时取消下载并释放图片，再次显示时重新请求。分页使用连体按钮，容器宽度不足 640px 时使用可输入页码的紧凑模式。翻页、切分类和日历切月均不重新请求文章索引。

侧栏音乐播放器支持无声进度预览。点击播放后按曲目时长计时，可拖动滑块或用方向键调整位置。播放时进度条显示与番剧页共用的波浪动画，暂停时恢复直线。播放器不加载音频。

文章页沿用首页框架和分类筛选，宽屏右栏提供章节目录，窄屏通过浮动按钮打开目录。进入[阅读模式](docs/markdown.md)可隐藏页面导航、横幅和侧栏，底部工具栏提供目录、宽度切换和退出。

[SidebarCard](src/Widgets/SidebarCards/SidebarCards.h) 管理标题、标题栏操作、正文和可选的底部入口。分类、系列、标签由 `DirectoryCard` 统一读取索引，超过展示上限时显示总览入口。[CardFlow](src/Widgets/CardControls/CardFlow.h) 负责社交按钮与标签的换行布局。侧栏卡片只发出操作信号，由 `ContentWidget` 处理导航。

## 界面参数维护

枚举、公共参数和控件专用参数统一定义在 [Defs.h](src/Core/Defs.h)。固定数值优先用 `inline constexpr`，按用途选择命名空间。

| 调整内容 | 定义位置 |
| --- | --- |
| 页面宽度、侧栏宽度、栏间距 | `UiMetrics` |
| 视口断点、根字号、页边距 | `UiMetrics::Viewport` |
| 字体族、默认字号和色相 | `UiMetrics::Font`、`UiMetrics::ThemeColors` |
| 轮播尺寸、QML 动画初值、波浪和打字机 | `UiMetrics::Banner`、`Wave`、`Typing` |
| 调色板、背景纹理和通用动效 | `UiMetrics::Display`、`Motion` |
| 文章卡片、资料卡、侧栏、分类栏和分页 | `UiMetrics::Post`、`Profile`、`ProfileLinks`、`Avatar`、`Sidebar`、`TagChip`、`Category`、`Pagination`、`Archive` |
| 文章页与正文 | `UiMetrics::Article`、[Markdown 样式](src/Widgets/Markdown/Style.h)、[代码样式](src/Widgets/Markdown/CodeStyle.h)、[树形视图样式](src/Widgets/Markdown/TreeStyle.h)、[MDX 布局](src/Widgets/Markdown/Mdx/BoxStyle.cpp)与[控件样式](src/Widgets/Markdown/Mdx/ControlStyle.h) |
| 日历、音乐、公告和统计 | `UiMetrics::Calendar`、`Music`、`Announcement`、`Stats` |

- 按控件和用途命名。两个控件的字号或圆角恰好相同，也保留各自的定义，只有需要联动的参数才共享
- 同一控件的测量、布局和绘制复用相应参数。能由尺寸推导的值直接计算，例如日历列间距总和等于列间隙数量乘以单个间距
- [ResponsiveLayout.h](src/Core/SizeManager/ResponsiveLayout.h) 根据视口计算布局，[SizeManager](src/Core/SizeManager/SizeManager.cpp) 分发变化。分页根据自身容器宽度决定展示模式
- 固定样式直接读取常量。仅为运行时会变化或需跨事件保留的状态设置成员，例如当前页、动画进度和用户覆盖的打字速度
- 轮播控件在加载 QML 前传入 `UiMetrics::Banner::initialProperties()`。单独复用 BannerCarousel.qml 时也需提供这些初始属性
- [主题色表](resource/PALETTE.md)由 `Palette` 在构造时同步生成，站点内容由静态 JSON 提供。运行时文件增删时同步更新 `ConfigId` 和解析分支

## 目录结构

```text
.
├── CMakeLists.txt
├── resource/                 # Qt 内置资源
├── docs/                     # 静态配置与部署说明
├── run/
│   ├── start_server.bat      # Windows 下启动 Flask 静态预览
│   └── server/
│       ├── preview.py        # Flask 静态文件预览
│       ├── content/          # 文章、系列、瞬间与 config/ 私有配置源
│       ├── generator/        # 配置校验、静态生成和 Markdown 处理
│       ├── archive/          # 资源来源与迁移清单
│       ├── config_editor.py  # 可视化配置入口
│       ├── requirements.txt
│       └── www/              # 静态入口、图片、字体等公开资源
└── src/
    ├── Core/                 # 资源管理、主题控制、Home 数据层等核心模块
    ├── ImageProcessing/      # 图像处理相关代码
    ├── Widgets/              # 自定义 Qt 组件
    └── index/                # 首页基础框架与 ContentWidget 数据绑定
```

## 生成静态内容

双击 [run/edit_config.bat](run/edit_config.bat) 打开 PySide6 配置编辑器。首次使用需安装编辑器依赖，已有虚拟环境可跳过第一行。

```powershell
python -m venv run/server/.venv
.\run\server\.venv\Scripts\python -m pip install -r run/server/requirements-editor.txt
.\run\edit_config.bat
```

日常在编辑器中逐项修改，检查文章诊断、公开文章清单和文件差异后选择保存或生成。各栏目统一维护在 `run/server/content/config/`。可在[文章管理](docs/markdown.md)导入普通 Markdown，填写或修改文章属性。系列与动态仍编辑原稿。

文章支持基础 Markdown、登记的 Shirone 扩展、常用 HTML 语义标签与指定静态 MDX 组件。请先查看[支持边界与降级](docs/markdown.md#支持边界与降级)。在 `run/server/` 运行 `python -m generator.build --check` 可预览变化，去掉 `--check` 可生成站点。解析器内部异常和正文协议错误会阻止发布，加上 `--strict-markdown` 还会拦截[可恢复的文章诊断](docs/markdown.md#检查文章)。启用代码高亮和公式、图表排版需执行 `npm ci --ignore-scripts` 并准备[本机浏览器](docs/markdown.md#生成依赖数学公式与-mermaid)。排版失败时保留相应源码。详见[配置分工和更新步骤](docs/static-home.md)。

发布时只上传完整的 `run/server/www/`。本次配置结构升级需要同步更新 Qt 客户端，后续只改站点设置或内容无需重编译。定时发布请在发布时间重新生成并部署。

WASM 从入口页面目录读取相对路径，兼容 GitHub Pages 项目子目录；桌面开发默认访问 `http://localhost:8000/`。多线程 WASM 需要带跨源隔离响应头的托管服务。

## 本地开发

Shirone 参考站点已在 `reference/Shirone` 内配置 Node 26.13.0 和 pnpm 11.28.2，默认语言为简体中文。运行时、依赖、缓存和产物均保存在该目录内，不使用全局安装：

```powershell
cd reference/Shirone
.\local-pnpm.ps1 dev --host 127.0.0.1 --port 4321
# 检查与生产预览
.\local-pnpm.ps1 check
.\local-pnpm.ps1 build
.\local-pnpm.ps1 preview --host 127.0.0.1 --port 4321
```

本地环境说明见 `reference/Shirone/LOCAL-SETUP.md`。该目录被 Git 忽略，上述命令用于当前工作区已经配置的参考环境。

准备环境：

1. 当前本机使用 Qt 6.12.1，路径为 `D:/ProgramFiles/Qt/6.12.1`，桌面套件为 `msvc2022_64`，需安装 Widgets、Network、Svg、Multimedia 等桌面模块。
2. WebAssembly 使用 Qt 6.12.1 套件及匹配的 Emscripten，构建需要 CMake 3.21 或以上版本、Ninja 和 Git。CMake 在每个预设的构建目录内自动准备 Qt Multimedia。优先用同版本的 Qt 源码，没有源码时首次配置会下载并校验官方归档。已有预设无需增加本机路径。
3. 安装 Python，并在 `run/server` 下安装预览与内容生成依赖。

预览与内容生成依赖安装示例：

```powershell
cd run/server
python -m venv .venv
.\.venv\Scripts\python -m pip install -r requirements.txt
```

从旧版升级时，在已有虚拟环境中重新安装 `requirements.txt` 即可。预览服务只读取 `www/`，无需数据库或原稿。

启动本机预览：

```powershell
cd run
.\start_server.bat
```

或直接运行：

```powershell
cd run/server
.\.venv\Scripts\python preview.py --port 8000
```

构建规则与本机依赖分别存放：

- `CMakePresets.json`：提交到仓库的隐藏基础配置，不含安装绝对路径。
- `CMakeUserPresets.json`：本机三个可选配置与 `local-dependencies` 路径，不提交到仓库。
- 首次使用复制 `CMakeUserPresets.json.example` 为 `CMakeUserPresets.json`，填写 Qt 三个套件、Emscripten、Node、Ninja 和 MSVC 开发环境脚本路径。

Qt 或 SDK 升级时修改本机文件，再重新加载 presets。CLion 在 CMake 配置菜单中选择工具链，运行菜单中的入口则在整个项目范围内显示，并各自绑定对应 profile。WASM 入口构建后打开 `http://127.0.0.1:8000/`，需先运行静态服务。

在 MSVC 开发者 PowerShell 中可执行：

```powershell
cmake --preset desktop-msvc
cmake --build build/desktop-msvc -j 4
```

构建并托管 WebAssembly（Emscripten 5.0.5 已安装于 `D:/ProgramFiles/emsdk`）：

```powershell
# 在 CLion 中选择 wasm-singlethread 或 wasm-multithread profile，重新加载 CMake 并构建。
# 修改文章等内容后，单独更新静态内容：
Push-Location run/server
.\.venv\Scripts\python.exe -m generator.build
Pop-Location
.\run\serve-wasm.ps1  # http://127.0.0.1:8000/，桌面端和 WASM 共用
```

两种套件已通过本机 Edge 启动、资源加载、分类筛选和分页测试。安装、参数、输出目录、Flask 响应头及实测限制见 [WASM 构建与测试](docs/wasm.md)。桌面使用 MSVC，WASM 提供单线程和多线程两种构建。当前仓库不会提交 Python 运行时、CMake 构建目录和 WebAssembly 生成产物。

主项目提供三个 CMake preset：`desktop-msvc`、`wasm-singlethread`、`wasm-multithread`。
本机 CLion 运行列表保留 `MSVC Desktop` 和两个 `WASM` 入口，机器相关运行环境保存在不提交的 `.idea/runConfigurations`。WASM 入口绑定相应 profile，构建并发布到 `run/server/www` 后打开本机静态服务。
本机已关闭 CLion 的自动运行配置生成，避免为 Qt 导入目标再次生成大量配置。

导出脚本可通过 `--source`、`--output` 指定原稿与发布目录。

## 构建和测试

[统一入口](tests/run.py) 依次测试生成器、配置编辑器、桌面 Qt、单线程和多线程 WASM，任一组失败会返回非零退出码。先配置上面的三个本机预设，在 MSVC 开发者 PowerShell 中从仓库根目录运行。需要桌面 Qt Test、Node 和本机 Edge（其他 Chromium 通道可设 `SHIRONE_BROWSER`）。

```powershell
.\run\server\.venv\Scripts\python.exe -m pip install -r run/server/requirements.txt -r run/server/requirements-editor.txt
npm ci --ignore-scripts --prefix run/server
.\run\server\.venv\Scripts\python.exe -B -X utf8 tests/run.py --build
```

- `--build` 在测试前配置并编译对应套件。WASM 按顺序部署到 `run/server/www`，全量构建后启用多线程版。去掉该参数可直接测试已有产物，测试期间不会切换预览站点的套件。
- `--only` 可指定 `generator`、`editor`、`desktop`、`singlethread` 或 `multithread`。[GitHub Actions](.github/workflows/markdown.yml) 只执行生成器组，包括单元测试和全站严格预检。
- 桌面测试通过 `SHIRONE_BUILD_TESTS=ON` 复用主程序的编译对象，常规构建默认关闭。浏览器测试自动使用临时本机端口，外部平台由本地响应模拟。详见[测试说明](docs/markdown-contract-proposal.md#qt-与-wasm)。
- WASM 测试默认使用 SwiftShader 软件渲染，启动时会核对 WebGL 渲染器。在 PowerShell 中设置 `$env:SHIRONE_SOFTWARE_GL = "0"` 可改用浏览器默认的渲染方式。这个设置仅影响测试。
- 测试入口调用 CMake 构建时默认使用 4 个并行任务，可通过 `CMAKE_BUILD_PARALLEL_LEVEL` 调整。
- 生成文件集中在 `build/`。完成部署后，两个 `build/wasm-*` 目录可以独立清理。下次重新配置会重建 Qt Multimedia。请勿把手写脚本、原稿或需要长期保留的文件放入构建目录。

## 开源协议

素材来源与许可见[资源映射](resource/SHIRONE-ASSETS.md)和[轮播图片来源](resource/BANNER-ASSETS.md)。

仓库代码采用 MIT License 发布。项目中使用的字体、图片、Qt、Flask 等第三方内容遵循其各自许可证。

## 致谢

- [LyraVoid/Shirone](https://github.com/LyraVoid/Shirone)：视觉与体验参考来源。
- Qt、Flask 以及相关开源生态。
