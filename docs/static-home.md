# 静态首页配置与部署

首页数据由部署前的 Python 脚本生成，运行时只读取静态文件。Django 只提供 `www/` 的文件访问，不再提供 `/api/home/banner`、`/api/v1/home`、`/api/v1/posts` 或 `/api/v1/calendar`。

## 编辑与生成

在 `run/server/content/shirone/config/` 编辑七份独立配置：

- `profile.json`：姓名、简介、头像路径。
- `music.json`：显示开关、默认曲目/音量/模式、曲目列表。
- `announcement.json`：公告文字、关闭开关、动作按钮文字和地址。
- `home_text.json`：首页标题、副标题列表、站点时区。
- `display.json` 提供每次打开页面时的显示预设。
- `footer.json`：版权、订阅和站点地图文字、技术支持署名与版本。
- `top_bar.json`：站名、导航、工具按钮和抽屉副标题。

[显示配置](../run/server/content/shirone/config/display.json) 在启动时读取一次，调色板修改仅在本次浏览中生效。恢复默认会还原这份配置中的全部选项，深浅模式由独立的主题菜单管理。

| 字段 | 可选值与行为 |
| --- | --- |
| `hue` | 0 到 360 的整数，滑轨步长 5，360 和 0 同色 |
| `style` | `tonalSpot`、`vibrant`、`content`、`expressive`、`rainbow`、`fruitSalad`、`monochrome`、`neutral`、`fidelity` |
| `spec` | 字符串 `"2021"` 或 `"2025"` |
| `background` | `banner` 显示轮播、波浪与打字机，`solid` 移除横幅并停止其图片请求 |
| `layout` | `list` 或 `grid`。网格在文章区可容纳两列（每列 384px，间距 16px）时生效，缩窄窗口会自动回到列表。手动切换时用 400 毫秒平移到新位置 |
| `texture` | `none`、`starlight`、`cyber-dots`、`topography`、`geometric`、`sakura` |
| `texture_opacity` | 0 到 1 的小数，默认 0.12 |
| `reduce_motion` | 布尔值。开启后横幅只展示静态图片和首句副标题，暂停波浪和纹理动画，弹层、列表重排与翻页回顶直接完成 |

纹理尺寸、动画周期和 WASM 绘制方案的对比见[页面纹理与性能](page-textures.md)。

[页脚配置](../run/server/content/shirone/config/footer.json) 中的 `copyright` 允许使用 `{year}` 和 `{name}`，导出时分别取站点时区的当年年份和 `profile.json` 中的姓名。`links`、`powered_by` 分别按顺序列出第一行链接与第二行技术署名，`prefix` 和 `suffix` 是署名前后的文案。`version_label`、`version` 显示参考项目版本，版本号留空即隐藏。链接仅作视觉展示。

顶部栏配置见 [top_bar.json](../run/server/content/shirone/config/top_bar.json)。`title` 是站名，`subtitle` 仅在抽屉显示。`align` 可选 `center` 或 `left`。`search`、`settings`、`theme` 分别指定操作按钮的名称，留空或省略即可隐藏对应按钮。`light_label`、`dark_label`、`system_label` 分别设置主题菜单中的三项文字，默认使用 Light、Dark、System。

`links` 按数组顺序展示，每项含 `label`、可选的 `icon` 和 `url`。分组用一层 `children` 代替 `url`。图标名使用 `UiMetrics::IconPaths` 已注册的文件名，省略目录和扩展名。站内路径以 `/` 开头，完整外链显示外跳箭头。原型仅更新导航选中态，不执行跳转或搜索。

分类、标签、系列数量及站点统计由文章原稿生成，不重复手工维护。系列名称与默认分类来自 `series/*.md`，瞬间数量来自 `moments/*.md`。

```powershell
cd run/server
.\.venv\Scripts\python build_static.py
```

脚本只依赖 Python 和 PyYAML，无需启动或配置 Django：

```powershell
python -m pip install PyYAML tzdata
python build_static.py --source content/shirone --output www
```

Windows 的站点时区数据库由 `tzdata` 提供。生成失败会直接报告原稿或配置错误，修正后重新运行即可。

## 发布文件

| 文件（位于 www/config/） | 顶层结构 | 用途 |
| --- | --- | --- |
| profile.json | `{name,bio,avatar_url}` | 资料与头像 |
| music.json | `{enabled,default_track_id,default_volume,default_mode,tracks:[...]}` | 音乐展示；每首曲目包含 id、title、artist、duration_seconds、cover_url |
| announcement.json | `{id,enabled,title,text,closable,action_label,action_url,action_external}` | 公告与按钮，动作字段平铺 |
| categories.json | `[{id,name,count},...]` | 分类目录与数量 |
| series.json | `[{id,name,count},...]` | 系列目录与数量 |
| tags.json | `[{id,name,count},...]` | 标签目录与数量 |
| stats.json | `{posts,moments,categories,tags,series,words,started_on,running_days,last_activity}` | 站点统计和运行天数均由脚本计算；last_activity 为日期显示文本 |
| display.json | `{hue,style,spec,background,layout,texture,texture_opacity,reduce_motion}` | 本次浏览的显示默认值 |
| footer.json | `{copyright,links,prefix,powered_by,suffix,version_label,version}` | 页脚文案，版权占位符已替换 |
| top_bar.json | `{title,subtitle,align,links,search,settings,theme,light_label,dark_label,system_label}` | 顶部栏与导航抽屉 |
| home_text.json | `{title,subtitles:[...],timezone,today}` | 首页文案、站点时区与生成日 |
| posts.json | `[{id,title,published_at,...},...]` | 全部公开文章摘要，本地分页与分类筛选 |
| calendar.json | `[{date,count},...]` | 脚本预先统计的有文日期与文章数，按日期排序 |
| banner.json | `{desktop:{light:[...],dark:[...]},mobile:{...}}` | 手工维护的轮播图清单 |
| fonts.json | `["font/...",...]` | 手工维护的字体清单 |

不使用 schema_version、revision、data 包装。文章摘要中的 category_id、category_name 为平铺字段，tags 是名称数组；没有正文、密码或解密材料。所有图片路径相对于发布目录，使用 `Images/...`，不要加开头的 `/`；图片内容变化会生成新的 `?v=` 参数。

## 内容规则

- 草稿、hidden 和尚未到发布时间的文章/瞬间不参与公开索引和统计。
- 文章按置顶优先、发布时间倒序、ID 升序排列；客户端保持这个顺序。
- 分类优先使用文章分类，其次系列默认分类，最后为“未分类”。
- 标签去重，分类/标签/系列的数量来自完整公开文章集，不随客户端筛选变化。
- 字数由 Python 统一提取 Markdown 可见文本计算，空正文为0。
- 加密文章不导出正文和密码；隐藏首页内容时使用固定摘要、空字数和空封面。
- 缺失图片输出 null，卡片保留已有无图/占位逻辑。
- 日历由脚本按站点时区的文章发布日期聚合到 calendar.json，CalendarCard 内部切月展示对应日期，不再由页面筛选月份，也不扫描文章或统计数量。
- 运行天数、日历“今天”标记和统计以生成日为准，发布后不会自动每日增长；重新运行脚本并部署即可更新。
- 定时发布需在发布时间重新生成并部署。客户端不会公开提前排除的文章。

## Qt 代码入口

- `src/Core/Defs.h`：包含注册到 Qt 元对象的 ConfigId 枚举，脚本根据发布目录 config/ 下 JSON 文件名更新其成员（Q_NAMESPACE / Q_ENUM_NS）。枚举成员直接使用 home_text、profile 等文件名；不保存额外配置表。ResourcePath.h 的 configPath() 通过 QMetaEnum::valueToKey 取得名称，统一生成 config/<名称>.json 路径。
- `src/Core/Home/HomeTypes.h`：只定义首页数据类型，不包含 JSON 解析函数。
- `src/index/ContentWidget`：一次读取完整的 posts.json 列表，每篇文章只创建一张卡片。全部文章和分类索引共用卡片，切页时仅调整当前布局中的卡片，隐藏的卡片在下次显示前同步最新布局断点。
- `src/Widgets/Pagination`：对齐参考分页样式，容器宽度达到640px时显示页码窗口和省略号，否则显示上一页、当前页/总页数跳转和下一页；单页或空列表隐藏。控件只发出 pageRequested，由 ContentWidget 每页展示8篇、切分类回到第一页，BasicFramework 在切页后平滑滚回整页顶部，显示完整横幅。分页尺寸与页容量统一位于 UiMetrics::Pagination，字体随现有视口参数变化。
- `src/Widgets/CalendarCard`：直接接收全部静态日历日期，自行切换月份并标记有文日期，不扫描文章或重新统计。
- `src/Core/NetworkManager` 通过 QNetworkAccessManager 异步下载字节。每次请求独立回调，失败返回空字节，详细原因仅记入调试日志。请求句柄可主动取消，上下文销毁时中止下载并跳过回调。
- `src/Core/AppResources` 是控件访问资源的统一入口，负责解析站点相对地址、协调初始化和转发信号。加载期间或就绪后再次调用 `initialize()` 不会重复下载。
- `AppResources/Internal` 中的三个单例各自处理请求结果。ConfigManager 解析并持有首页、轮播和字体配置，FontManager 注册并应用字体，ImageManager 解码图片并按需转换为 QPixmap。控件无需包含这些内部头文件。
- 请求者仍存活时，AppResources 转发 `imageReady`，如果需要 QPixmap 还会转发 `pixmapReady`。下载或解码失败时发送空图。支持线程的套件在后台解码，单线程套件在下载回调中直接解码。
- `src/Widgets/ProfileCard`、`MusicPlayerCard`：在原有构造函数中读取 AppResources 中的配置，自行请求头像或音乐封面。
- `src/Widgets/PostCard`：卡片进入当前页并显示时请求封面，隐藏时销毁本次请求上下文并释放原图与缩放结果，再次显示时重新请求。同一张卡片在分类切换前后持续显示时保留当前图片。
- `src/Widgets/BannerCarouselWidget`：创建后自行监听 AppResources、主题和布局变化；取得对应地址表后通过 AppResources 请求图片，独立管理播放索引、预取、取消、双图片槽位和动画。各图片控件通过槽函数接收 imageReady，只处理请求者和地址均匹配的图片。

## 启动顺序与路径

1. main 创建 QApplication 和 Widget，显示窗口并进入事件循环。
2. BasicFramework 构造时启动资源初始化，暂不创建轮播等首页子控件。
3. BasicFramework 调用 AppResources::initialize，ConfigManager 通过 QMetaEnum 遍历 ConfigId 并行请求配置。回调捕获各自的配置 ID，实际网络并发由 QNetworkAccessManager 调度。
4. 配置全部就绪后，AppResources 把字体地址交给 FontManager 并行下载。字体注册并应用后，AppResources 发出 ready。任一必要资源失败时取消本批剩余请求，发出无参数的 failed，窗口显示统一提示。失败后可以重新调用 initialize。
5. BasicFramework 按原顺序创建轮播控件、标题、ContentWidget 和波浪控件；轮播控件在构造时检测到资源已就绪，自行取得图片地址并开始预取。后续每张图片及主题/断点切组都不经过 BasicFramework。

所有请求都是异步的，不使用 QEventLoop::exec 等同步等待，也不需要 Asyncify。配置路径通过 src/Core/ResourcePath.h 中引入的枚举统一访问，使用 configPath(ConfigId::banner) 等调用从枚举名称生成路径，并统一生成 config/<名称>.json 路径。媒体路径来自 JSON，按站点入口目录解析（不是 config/ 目录）。banner.json 启动时读取一次，切换主题/断点只更换已解析的地址表；图片仍以6秒周期预取和取消，保留双槽位、1.2秒淡出与放大动画。

开发时新增、删除或重命名配置文件后，在仓库根目录运行 `python run/server/generate_config_catalog.py`，再更新对应解析分支并编译。脚本按 C++ 枚举声明定位 Defs.h 中唯一的 enum class ConfigId，忽略注释和字符串中的伪声明，匹配花括号后只替换成员列表；保留其他枚举、声明和 Qt 注册。找不到、定义不完整或存在多个同名定义时不写入文件。不推导业务字段，也不生成路径或类型映射表。普通内容更新仍只需运行 build_static.py 并部署，不必生成头文件或重新编译。JSON 字段名（如 title、avatar_url）保留为文件格式中的字符串。

全部首页控件统一在配置和字体就绪后创建，也不保留配置加载状态、刷新/重试按钮和普通图片的请求号/队列状态。内容更新后重新打开应用或刷新浏览器页面即可读取新配置。

## 预览与部署

公开资源目录结构：

```text
www/
├── index.html
├── config/      # 全部 15 份运行时 JSON（13 份导出配置 + banner、fonts）
├── Images/
└── font/
```

`build_static.py --output <站点目录>` 自动写入 `<站点目录>/config/`；
`generate_config_catalog.py` 默认只扫描 `www/config/*.json`。
JSON 中的 `Images/...`、`font/...` 仍相对站点入口目录，兼容项目子目录部署。

```powershell
python -m http.server 8000 --directory www
# 或 python manage.py runserver 0.0.0.0:8000
```

本机统一使用 `run/server/www/` 和8000端口。在 CLion 中选择 WASM profile 并构建，
CMake 自动将 JS、WASM、qtloader 复制到 `www/`，覆盖上次产物。
执行 `run/serve-wasm.ps1` 启动 Django 静态预览，桌面端也从该服务读取资源。
完整步骤见 [WASM 说明](wasm.md)。发布时上传 `www/`，不上传 Django 或原稿目录。

WASM 以入口页面所在目录为资源基址，支持 GitHub Pages 的 `/仓库名/` 子目录。桌面开发默认访问 `http://localhost:8000/`。音乐目前仍只展示信息和本地 UI 状态；文章正文渲染、音频播放和目标页面导航待后续开发。

## 验证

测试与校验脚本仅在本机保留，不随仓库发布。

Qt 测试覆盖本地分类/分页/日历、静态 JSON 子目录访问、配置失败后的重试、配置和字体并行加载、控件自行请求图片、图片结果归属与旧结果过滤、请求者销毁时取消下载，以及原有控件行为。两种 WASM 套件已通过本机 Django + Edge 启动和交互检查，范围与限制见 [WASM 实测记录](wasm.md)。
