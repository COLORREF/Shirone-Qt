# 静态首页配置与部署

## 日常更新

站点设置在 [content/config/](../run/server/content/config/) 中维护。仅部署 `run/server/www/`。文章、系列、动态、关于页原稿和相册源文件都放在私有的 [content/](../run/server/content/) 目录。

首次使用在仓库根目录执行以下命令。已有虚拟环境可跳过第一行。

```powershell
python -m venv run/server/.venv
.\run\server\.venv\Scripts\python -m pip install -r run/server/requirements-editor.txt
.\run\edit_config.bat
```

以后在 Windows 双击 [edit_config.bat](../run/edit_config.bat) 即可。其他系统在安装依赖的环境中运行 `python run/server/config_editor.py`。编辑器可独立于预览服务运行。

1. 将配置直接引用的公开图片和字体放入 `www/Images/`、`www/font/`。本地文件选择器只引用公开目录中的文件。[导入文章](markdown.md#导入普通-markdown)的配图和[相册](#相册)原图由生成器按发布规则复制。支持外链的字段可填 HTTP(S) 地址，需确保浏览器允许跨域加载。
2. 在左侧选择栏目。列表可增删、编辑和上下移动，双击导航项可编辑子菜单。重载或退出时会提示放弃未保存的修改。
3. **检查并保存配置** 只写入配置源。**预览并生成站点** 会同时保存配置并生成发布数据。先核对[文章诊断](markdown.md#检查文章)、按首页顺序排列的公开文章、各文件差异和目标路径，返回编辑不会落盘。
4. 生成后刷新本地页面检查效果，再上传 `www/`。编辑器不上传文件，也不编译 Qt。原稿更新后即使没有修改设置，也要重新生成。

## 配置分工

| 配置源 | 编辑内容 | 发布时的处理 |
| --- | --- | --- |
| site.json | 站名、描述、时区、建站日期、网站图标 | 设置 HTML 标题、描述、图标、加载页及顶部栏标题和副标题。建站日期留空时使用最早公开文章的日期 |
| banner.json | 主标题、副标题、桌面和移动端各自的浅色与深色图片 | 标题留空沿用站名。生成轮播图清单及首页文案 |
| display.json | 深浅模式、色相、风格、规范、背景、布局、纹理、尺寸倍率、不透明度、减少动效 | 初始模式可以跟随系统。用户在页面上的修改仅在本次浏览生效 |
| top_bar.json | 对齐、按钮与菜单名称、导航项、子菜单 | 导航项支持一级子菜单。搜索、显示设置或主题按钮名称留空会隐藏该按钮 |
| post_list.json | 每页篇数、封面、日期、分类、字数、摘要、标签 | 展示开关不影响索引和筛选。隐藏封面后卡片不会请求图片。桌面列表的 `cover_position` 可选 `right`（默认）或 `left` |
| sidebar.json | 左栏、左栏吸顶区、右栏、各列表上限、统计项目顺序 | 同一组件只能放入一个区域。移除即隐藏，窄屏沿用原有断点，右栏隐藏，单栏取消吸顶 |
| profile.json | 昵称、简介、头像、抽屉插画、社交平台图标与地址 | 平台顺序按列表，图标使用 Qt 已打包的资源。空地址仅展示图标 |
| friends.json | 标题、换链说明、每页条数、名片列表 | 校验网站和本地头像，提取域名，生成头像版本号及去重排序的筛选标签 |
| moments.json | 标题、页面说明、每次加载条数 | 从本地 Markdown 生成公开动态、正文块、搜索文字、筛选标签和配图清单 |
| anime.json | 启用、标题、页面说明、每页条数、番剧清单 | 校验条目和本地封面，生成带版本号的封面地址及按首次出现顺序排列的状态筛选项 |
| compass.json | 启用、标题、页面说明、站点分组、外链和图标 | 校验分组标识与地址，提取域名，为本地图片生成版本号，跳过空分组 |
| albums.json | 启用、标题和页面说明 | 扫描相册目录，发布列表、封面、缩略图和按需读取的照片清单 |
| [timeline.json](../run/server/content/config/timeline.json) | 时间线节点、日期范围、要点和相关链接 | 按起止日期稳定排序，保留原始日期文字 |
| [projects.json](../run/server/content/config/projects.json) | 项目阶段、技术栈、网站和仓库 | 生成封面地址，保留项目顺序 |
| [devices.json](../run/server/content/config/devices.json) | 设备品牌、规格、状态和详情链接 | 生成图片地址，保留设备顺序 |
| [games.json](../run/server/content/config/games.json) | 游戏状态、评分、游玩时长、平台和标签 | 生成封面地址，省略未填写的评分和时长 |
| [skills.json](../run/server/content/config/skills.json) | 技能、图标、说明和熟练度 | 只发布已启用的技能和对应分类 |
| [about.json](../run/server/content/config/about.json) | 关于页开关、标题和说明 | 将 [about.md](../run/server/content/about.md) 编译成正文块，写入同名配置 |
| announcement.json | 公告标识、启用、标题、正文、关闭与操作按钮 | 启用并放入侧栏且正文非空时显示，关闭后本次会话内隐藏 |
| music.json | 启用、曲目、默认曲目标识、音量与播放模式 | [音乐播放](#音乐播放)支持站内音频或 HTTP(S) 直链，站内文件附带版本号 |
| footer.json | 版权模板、链接名称、署名、版本 | 支持 `{year}`、`{name}`、`{site}`，分别取站点时区的年份、资料昵称和站名。版本留空隐藏 |
| fonts.json | 字体文件、常规字族回退顺序、Medium 独立字族、日历和文章等宽字族 | 填写字体内部字族名。日历列表为空时沿用常规字族，等宽列表为空时使用系统等宽字体。必要字体下载或注册失败会导致初始化失败 |

移动导航抽屉使用资料卡的头像、昵称和社交链接。`drawer_illustration` 可指定站点图片或 HTTPS 地址，留空关闭底部插画。桌面和移动搜索共用已加载的公开文章摘要，按标题、简介、分类和标签匹配，多个关键词需全部命中。输入后按回车可打开首条结果。主题菜单和导航下拉支持上下方向键、Home 和 End。Escape 关闭最上层面板并返回触发控件。

资料卡和公告支持 HTTP(S) 链接，也可填站内路径 `/`、`/archive/`、`/friends/`、`/moments/`、`/anime/`、`/compass/`、`/albums/`、`/categories/`、`/series/`、`/tags/` 或[「更多」菜单中的页面](#更多菜单)。公告的 `action_external` 控制入口箭头样式。

站点配置不包含间距、字号、动画参数、轮播间隔和断点等设计参数。它们继续由 `UiMetrics` 管理。固定界面文案继续由 Qt 端维护。原稿中不公开的内容不要填入站点配置，显示开关不提供访问控制。

## 友链

在配置编辑器的「友链」栏目或 [friends.json](../run/server/content/config/friends.json) 中维护名片。按列表顺序展示，默认每页 12 条。网站地址需包含 `https://` 或 `http://`。头像文件放在公开目录中，例如 `Images/Friends/astro.png`，留空时显示站名的首字。编辑后重新导出静态站点，部署时带上图片文件和 [生成的配置](../run/server/www/config/friends.json)。旧配置目录缺少该栏目时，生成器会发布空列表。

顶部导航和移动抽屉均通过站内路径 `/friends/` 打开页面。Qt 从本地索引筛选，搜索词可以匹配站名、简介、域名或标签，忽略大小写。单击已选标签可取消筛选。WASM 在原部署路径上使用查询参数，例如 `?friends=1&q=theme&tag=Blog`，翻页后附加 `page`，复制地址即可分享当前结果。

## 动态

在配置编辑器的「动态」栏目或 [moments.json](../run/server/content/config/moments.json) 中设置标题、说明和每批条数，默认每批 10 条。每篇动态在 [content/moments/](../run/server/content/moments/) 下单独写一个 `.md` 文件。昵称和头像来自资料卡。

```markdown
---
published: 2026-08-03T09:15:00+08:00
pinned: true
location: 书桌前
mood: material-symbols:sentiment-excited-outline-rounded
tags: [wallpaper, daily]
images:
  - src: /images/moments/girls-roll/roll-1.webp
    alt: 今日壁纸
---

换了一张 **新壁纸**。
```

除发布时间外，示例中的属性均可省略。正文沿用[文章 Markdown](markdown.md) 的静态解析规则。生成器按置顶优先、时间倒序写入 [www/config/moments.json](../run/server/www/config/moments.json)。草稿、隐藏、未来发布、带密码或标为加密的动态不进入公开数据和统计。当前只读取本地原稿，不接入远程动态服务或解密阅读。

公开配图放在 `www/Images/moments/` 下。可在其 `thumbnails/` 子目录按相同相对路径放置 `文件名-384.webp`，缺少缩略图时使用原图。公开目录可被直接访问，请勿将私密配图放进去。单图点击打开灯箱，多图最多平铺六张，点击展开预览。左右方向键切换图片，Esc 收起，点击大图可查看原图。

从导航或移动抽屉选择「动态」进入 `/moments/`。可搜索正文、地点、标签并叠加一个标签筛选，再次点击已选标签取消筛选。WASM 使用部署入口加查询参数分享结果，例如 `?moments=1&q=seven&tag=wallpaper`。筛选和「加载更多」都使用已发布的静态数据，配图在滚入视口后请求。

## 番剧

在配置编辑器的「番剧」栏目维护[本地追番清单](../run/server/content/config/anime.json)，按列表顺序展示，默认每页 12 部。可填写名称、状态、评分、已看和总集数、一句话感想、放送年份、制作公司、题材和条目外链。开看与结束年月仅保存在私有配置中。页面不调用 Bangumi 或 B 站接口，不需要账号凭据。

| 状态 | 分享链接中的 `status` |
| --- | --- |
| 在看 | `watching` |
| 看完 | `completed` |
| 想看 | `planned` |
| 搁置 | `onHold` |
| 弃番 | `dropped` |

评分范围为 0 至 10，最多保留一位小数。仅「在看」且总集数大于 0 的番剧显示进度。将封面放到公开目录，例如 `Images/Anime/lkls.webp`。留空、文件缺失或图片无法读取时，卡片保留主题色占位图。填写完整的 HTTP(S) 地址后，点击封面可打开外部条目。

观看进度大于 10% 且小于 95% 时，已看部分显示流动的波浪，其余进度显示直线。侧栏音乐播放器复用同一条波浪，暂停时波浪收平。开启「减少动态效果」会停止波浪流动，音频继续播放。

从导航或移动抽屉进入 `/anime/`，可搜索片名、感想、年份、制作公司或题材。清单包含多种状态时可再选一种状态筛选，重复点击取消。WASM 可分享当前筛选和页码，例如 `?anime=1&status=watching&q=Healing`。网格与列表独立于首页布局，浏览器允许本地存储时会记住选择。

更改清单后，重新导出并部署 [config/anime.json](../run/server/www/config/anime.json) 和相关封面。关闭「启用」会从顶部导航和移动抽屉移除站内番剧入口，并发布空清单。公开目录里的封面仍可直接访问。

## 站点罗盘

从顶栏或移动抽屉进入「站点罗盘」。输入站点名称、简介或域名即可搜索，点击分组可进一步筛选，再点一次取消。结果按配置顺序排列，隐藏没有匹配项的分组。点击卡片或聚焦后按回车打开站点。站内路径为 `/compass/`，WASM 可分享筛选后的地址，例如 `?compass=1&group=dev&q=mozilla.org`。

在配置编辑器的「站点罗盘」栏目或 [compass.json](../run/server/content/config/compass.json) 中维护清单。

1. 添加分组，填写名称和唯一标识。标识以英文字母或数字开头，也可包含连字符和下划线。分享链接使用标识定位分组，改名时保留标识即可。分组图标和说明可选。
2. 在分组内添加站点，填写名称和完整的 HTTP(S) 地址。简介留空时显示去掉 `www.` 前缀的域名。分组和站点都可调整顺序。
3. 可从内置图标中选择，也可在 `www/Images/` 下放入自定义图片。自定义图片优先。图片缺失、损坏或未配置任何图标时，卡片显示站名的首字符。页面不会向外部站点请求网站图标。

修改清单后重新生成并部署 [config/compass.json](../run/server/www/config/compass.json) 和相关图片。关闭「启用」会清空公开分组并移除站内导航入口，切换开关后需同时部署 `config/top_bar.json`。

## 相册

从顶栏或移动抽屉进入「相册」。搜索范围包括标题、说明、地点和标签，可叠加一个标签筛选。点开相册后，点击照片查看原图，可用左右方向键翻页、Esc 关闭。点击「返回相册」保留搜索和筛选条件。

站内链接支持 `/albums/` 和 `/albums/AcgExample/`。WASM 分享时使用站点入口加查询参数，例如 `?albums=1&tag=local&q=archive` 或 `?albums=1&album=AcgExample`，无需配置服务器路径重写。

在配置编辑器的「相册」栏目修改页面开关、标题和说明。每个相册在 [content/albums](../run/server/content/albums) 下占一个目录。目录名用英文字母或数字开头，后续还允许连字符和下划线，不能只靠大小写区分。每个目录放一份 `info.json`。下面的配置将「海边散步」设为三列网格。

```json
{
  "title": "海边散步",
  "description": "落日前后",
  "date": "2025-08-01",
  "location": "厦门",
  "tags": ["旅行", "海边"],
  "layout": "grid",
  "columns": 3
}
```

- **本地照片**直接放在该目录中。生成器按文件名自然排序，同名时优先 WebP。可用 `cover.webp` 等名为 `cover` 的图片单独指定封面，否则取首张照片。封面不参与照片计数。本地缩略图最长边为 640 像素。
- **外链相册**参照 [ExternalExample](../run/server/content/albums/ExternalExample/info.json)，设 `mode` 为 `external`，用 `photos` 列出每张照片的 `src`、`thumbnail`、`alt`、`width` 和 `height`。只有 `src` 必填，省略缩略图会使用原图。封面可用 `cover` 指定。构建时不下载外链，WASM 端需要图片服务允许跨域访问。
- **排版**默认使用 `masonry` 瀑布流，按竖图、方图、横图分栏。`grid` 网格支持 2 至 4 列，视口宽度小于 480 像素时固定两列。
- **可见性**设 `hidden` 为 `true` 仅从列表中隐藏相册。照片仍公开，知道地址即可访问。设 `protected` 或 `encrypted` 为 `true`，或[配置密码](#内容规则)时，只展示公开元数据和锁定提示，不发布该相册的封面、照片或密码。当前版本不支持输入密码解锁。请勿将私密信息写入标题、说明、地点或标签。

重新生成后同步部署 `www/config/albums.json`、`www/config/albums/` 和 `www/Images/albums/`。删除相册、改为受保护或关闭页面时，部署端也需要同步移除旧文件。开关变化还需部署 `config/top_bar.json`。参考项目的示例图片仅供开发测试，发布前请换成有权使用的图片。

## 音乐播放

在配置编辑器的「音乐」页维护 [music.json](../run/server/content/config/music.json)。把有权发布的音频放入 `www/assets/music/`，为曲目填写唯一的 `id`、`title` 和 `audio_url`，例如 `/assets/music/daybreak.mp3`。可选填 `artist`、`cover_url` 和 `duration_seconds`。时长留空或填 -1 时在播放后读取，实际音频时长优先。未配置音源的旧条目保留在编辑器中，播放器会跳过它们。

- `default_track_id` 留空或对应曲目没有音源时，使用第一首可播放曲目。`default_volume` 范围为 0 至 1。
- `default_mode` 支持顺序循环 `sequence`、单曲循环 `repeat-one` 和随机 `shuffle`。左侧按钮切换模式，右侧按钮展开歌单。播放超过三秒时，上一首按钮先回到本曲开头。
- 首次点击播放或点歌才请求音频。拖动进度条时预览目标时间，松开定位，也可以用左右方向键调整。静音后再次点击恢复之前的音量。
- 桌面端使用 Qt Multimedia，WASM 使用浏览器原生音频。两端共用播放列表和播放状态。音频能否解码取决于平台。HTTPS 站点建议使用本站 MP3，若使用外链需支持浏览器跨源隔离要求，服务端支持 Range 请求才能可靠定位。

重新生成后同步部署 `www/config/music.json`、音源和封面。音源路径可用文件选择器填写，站内原始文件名无需预先编码。示例曲目《晨光》和《月色》是为测试站生成的原创器乐片段。

## 更多菜单

在 [top_bar.json](../run/server/content/config/top_bar.json) 的「更多」子菜单中使用下表的站内路径。每页独立设置 `enabled`、`title`、`description`。关闭页面或旧站点缺少该配置时，生成器隐藏站内入口，清空公开条目或正文，保留外部链接。启用后请确认菜单中仍配置了对应路径。

| 站内路径 | 主要字段与用法 |
| --- | --- |
| `/timeline/` | `date` 可写 `2026.08` 或 `2025.03 – 至今`。页面的 `order` 取 `desc`（倒序）或 `asc`（正序）。`highlights` 存放要点，`links` 每项含 `label`、`url` 和可选 `icon` |
| `/projects/` | `phase` 取 `shipped`、`building` 或 `exploring`。用 `technologies` 列出技术栈，`website` 和 `repository` 可独立配置 |
| `/devices/` | `status` 取 `active`、`backup`、`archived` 或 `wishlist`。卡片展示 `specs` 摘要，`link` 指向详情 |
| `/games/` | `status` 取 `playing`、`completed`、`backlog` 或 `wishlist`。`rating` 为 0 至 5 分，按半分填写。`hours` 为非负整数。两项均可留空，填 0 会显示 |
| `/skills/` | `level` 从低到高依次为 `beginner`、`intermediate`、`advanced`、`expert` |
| `/about/` | 在 `content/about.md` 直接编写 [Markdown](markdown.md)，无需文章头部。正文不计入文章索引和统计 |

前五页用 `categories` 定义筛选项，`key` 是唯一标识，`label` 是显示名称。`items` 中每条记录用 `category` 引用标识，时间线可不分类。条目的 `enabled` 设为 `false` 时不发布，空分类自动隐藏。图标填写 Qt 已打包的名称，例如 `code-rounded` 或 `simple-icons:python`。

再次点击选中的分类可取消筛选。项目、设备和游戏支持叠加关键词搜索。WASM 可直接分享 `?projects=1&category=android&q=Kotlin`、`?skills=1&category=backend` 或 `?about=1` 等地址。

项目和游戏的 `cover_url`、设备的 `image_url` 可填公开目录内的路径或 HTTP(S) 地址。发布时同步对应的 `www/config/*.json` 和图片，修改开关或导航时还需同步 `config/top_bar.json`。关闭栏目不会删除手动放入公开目录的图片。关于页原稿及 `Images/Projects/`、`Images/Games/` 示例素材来自 Shirone，见[迁移清单](../run/server/archive/manifest.json)。公开部署前请换成有权使用的图片。

## 显示设置

点击顶部调色板打开面板。宽度不足 640 像素时，面板从底部展开。切换「配色」「背景」「布局」时，选项区回到顶部。方向键可切换分类、色卡和纹理，Home 和 End 可跳到组首与组尾。滑块支持方向键微调、Shift 加方向键跨十步调整、双击恢复该项默认值。

「背景」中的[纹理尺寸与浓度](page-textures.md)只在选择图案后显示。「恢复默认」需要确认，会一并还原三个分类的设置，不影响独立的深浅模式。按 Esc 先关闭确认框，再关闭面板。

## 自动生成与迁移

在 `run/server/` 下运行模块命令。旧版私有内容目录已上移一级，自定义脚本请将源路径改为 `content/`。资源清单移入 `archive/`，不会参与生成。

[配置编辑器](../run/server/config_editor.py)和命令行共用 [build.py](../run/server/generator/build.py) 的生成流程。[config.py](../run/server/generator/config.py) 定义字段和校验规则，[sections.py](../run/server/generator/sections.py) 生成各栏目的公开数据，[images.py](../run/server/generator/images.py) 处理图片地址、尺寸与版本。文章、动态和关于页共用公式、图表、代码高亮及视频封面生成流程。

```powershell
cd run/server
.\.venv\Scripts\python -m pip install -r requirements-generator.txt
npm ci --ignore-scripts
.\.venv\Scripts\python -m generator.build --check
.\.venv\Scripts\python -m generator.build
```

两种入口均支持 `--source content --output www`。源目录与公开目录必须分离。自定义输出目录需预先放入引用的资源。命令行的 `--check` 和编辑器预览均不写入站点。[file_plan.py](../run/server/generator/file_plan.py) 比较待发布文件，预览时显示文本差异和图片大小，生成时先暂存全部更新，再逐文件替换并清理下架的生成文件。

[相册生成器](../run/server/generator/albums.py)对无需转码的原图只记录源路径、大小和内容摘要。暂存时分块复制并复核摘要。若待复制的原图在预览后发生变化，本批文件不会替换，请重新预览再生成。缩略图和转码结果保留在内存中。

- 旧的配置源 `home_text.json` 已拆入 `site.json` 和 `banner.json`。顶部栏不再重复填写站名和描述。原来直接维护在公开目录的字体及轮播清单已迁回配置源。
- `www/config/` 下有 29 份启动配置，按需加载的[文章正文](markdown.md)与[相册详情](#相册)分别存放在 `articles/` 和 `albums/`。设置栏目中，`site` 提供站点元信息，`article` 的[文章页尾设置](markdown.md#文章页尾)随 `post_list.json` 发布，其余栏目生成同名文件。`home_text.json` 合并横幅文案、站点时区和生成日期。轮播图按设备和主题分组，`fonts.json` 包含 `files` 和字族设置。
- `archive.json`、`posts.json`、`categories.json`、`series.json`、`tags.json`、`calendar.json`、`stats.json` 由公开内容和站点设置推导。编辑器只预览这些结果。文章支持 Markdown 和 MDX，动态和关于页使用 Markdown。
- 保留 `www/index.html` 中的 `site:head` 和 `site:loader` 成对注释。生成器只更新这两个区块，其他加载器代码保持原样。
- 导出时生成 [startup.json](../run/server/www/startup.json)，记录本次发布的顶层配置和去重后的字体列表。本地文件带字节数和内容版本。更换字体文件后也要重新导出。
- 升级 Qt 程序时请同步部署启动清单和完整的 `www/config/`。即使关闭[更多菜单](#更多菜单)中的页面，也要部署 `timeline.json`、`projects.json`、`devices.json`、`games.json`、`skills.json` 和 `about.json`。以后只改配置值或原稿无需重编译。

## 内容规则

- 草稿、隐藏和尚未到发布时间的文章与动态不参与公开索引和统计。
- 文章、动态和相册共用 [密码判断](../run/server/generator/posts.py)。只有省略 `password`、设为 `null` 或空字符串才表示未设密码。数字 `0`、字符串 `"0"` 和仅含空格的字符串都视为已设密码。`encrypted` 为 `true` 时，即使没有密码也按加密处理。
- 文章和动态按置顶优先、发布时间倒序、ID 升序排列。客户端保持这个顺序。
- 分类优先使用文章分类，其次系列默认分类，最后为“未分类”。
- 标签去重，分类/标签/系列的数量来自完整公开文章集，不随客户端筛选变化。
- 日历用 `calendar.json` 中的发文数生成按年归一化的月份热力图。日期列表复用 `posts.json` 中的文章标识与标题。切月跳过空月，点击月份标题可回到配置中的今天。统计卡按站点生成日期计算最近更新的相对天数。
- 公开且未加密的文章按[正文树统计字数](markdown.md#手动管理)，包含折叠和选项卡正文，排除代码块、网址和排版占位，空正文为 0。
- 加密动态不发布，也不计入统计。加密文章保留索引，不导出正文和密码。隐藏首页内容时使用固定摘要、空字数和空封面。
- 未设封面时输出 null。已指定的本地封面不可读或地址无效时也输出 null，同时报告 `MD_COVER`。
- 日历由脚本按站点时区的文章发布日期聚合到 calendar.json，CalendarCard 内部切月展示对应日期，不再由页面筛选月份，也不扫描文章或统计数量。
- 运行天数、日历“今天”标记和统计以生成日为准，发布后不会自动每日增长；重新运行脚本并部署即可更新。
- 定时发布需在发布时间重新生成并部署。客户端不会公开提前排除的文章。

## Qt 代码入口

- `src/Core/Defs.h`：包含注册到 Qt 元对象的 ConfigId 枚举，按发布目录 config/ 下的 JSON 文件名手动维护成员（Q_NAMESPACE / Q_ENUM_NS）。枚举成员直接使用 home_text、profile 等文件名；不保存额外配置表。ResourcePath.h 的 configPath() 通过 QMetaEnum::valueToKey 取得名称，统一生成 config/<名称>.json 路径。
- [HomeTypes.h](../src/Core/Home/HomeTypes.h) 只保存数据类型。动态配图和相册照片共用 `Photo`，相册详情以 `AlbumDetail` 表达。[CollectionData](../src/Core/AppResources/Internal/CollectionData.cpp) 负责解析五个分类列表的公共字段和各自的条目。
- [CollectionRoute](../src/Core/Home/CollectionRoute.h) 定义各栏目的路径、搜索开关、筛选键、详情键和页码规则。`SiteLinks` 处理基址与栏目开关，`ContentWidget` 在导航提交后提供当前地址，WASM 用 `browserLocation` 更新入口查询参数。动态追加批次和番剧布局偏好只在本地保存。
- [CollectionPage](../src/Widgets/CardControls/CollectionPage.cpp) 管理页眉、搜索框、筛选、计数、空态和详情切换。跨断点时保留搜索框，隐藏的列表在下次打开时应用新布局。动态页原位更新正文、内联图片和灯箱样式。`PagedCollectionPage` 只为友链和番剧增加分页和按需建卡。
- [CollectionFilter](../src/Core/Home/CollectionFilter.h) 供友链、番剧和动态逐字段检索。相册和罗盘继续匹配拼接文本，允许搜索词跨相邻字段。标签、分组和状态仍由各栏目单独判断。
- [CardControls](../src/Widgets/CardControls/) 中的 `SegmentedControl` 管理归档和番剧的互斥选择。`CardGrid` 只对新进入结果的卡片触发入场，并和相册的普通网格共用等高行布局。`TileButton` 负责卡片的键盘激活、焦点与绘制，`GridTile` 增加入场和悬停动画。
- `src/index/ContentWidget`：一次读取完整的 posts.json 列表，每篇文章只创建一张卡片。首页分页复用卡片，隐藏的卡片在下次显示前同步最新布局断点。
- `src/Widgets/CategoryBar` 只显示分类和篇数。分类筛选使用主色高亮，文章所属分类使用主色容器提示，首页和全部归档入口保留在顶栏。切换页面或调整视口后，分类栏会滚动到当前项。横向滚动到边界时，滚轮可以继续滚动页面。
- `src/Widgets/ArchivePage`：归档、分类和标签总览共享一个独立页面。分类栏和侧栏按分类或标签进入筛选后的年份时间轴，面包屑返回对应总览。分组折叠状态在当前会话中按视图保留。折叠只改变可见区域的高度，文章行按完整高度排版。
- 导航入口指定滚动策略。正文顶部的分类栏、归档分组和面包屑保留当前滚动位置，侧栏、站点顶部工具栏和首页分页在目标页就绪后请求回顶。页面容器只管理转场。
- `archive.json` 由生成器从公开文章派生。year、category、tag 三个数组分别保存分组名称 name 和文章 ID 列表 posts。年按站点时区倒序，组内按发布时间倒序，不受首页置顶影响。标题、日期和标签从 posts.json 读取。部署时请同步生成和发布这两份文件及其余配置。
- `src/Widgets/Pagination`：对齐参考分页样式，容器宽度达到640px时显示页码窗口和省略号，否则显示上一页、当前页/总页数跳转和下一页；单页或空列表隐藏。控件只发出 `pageRequested`，无障碍名称和分页数据由栏目提供。首页由 `ContentWidget` 按 `post_list.page_size` 分页，友链与番剧使用各自的 `page_size`。`BasicFramework` 在切页后平滑滚回整页顶部，显示完整横幅。分页尺寸和默认页容量位于 UiMetrics::Pagination，字体随现有视口参数变化。
- `src/Widgets/CalendarCard`：直接接收全部静态日历日期，自行切换月份并标记有文日期，不扫描文章或重新统计。
- `src/Core/NetworkManager` 通过 QNetworkAccessManager 异步下载字节。每次请求独立回调，失败返回空字节，详细原因仅记入调试日志。请求句柄可主动取消，上下文销毁时中止下载并跳过回调。
- `src/Core/AppResources` 是控件访问资源的统一入口，负责解析站点相对地址、协调初始化和转发信号。加载期间或就绪后再次调用 `initialize()` 不会重复下载。
- `AppResources/Internal` 中的三个单例各自处理请求结果。ConfigManager 解析并持有首页、轮播和字体配置，在配置加载完毕时按标签名为文章关联标签 ID。FontManager 注册并应用字体，ImageManager 统一调度图片下载和解码。控件无需包含这些内部头文件。
- `AppResources::requestAlbum` 以详情控件作为请求上下文，按相册标识获取 JSON。[GalleryData](../src/Core/AppResources/Internal/GalleryData.cpp) 校验响应标识并解析照片和布局，页面分别处理请求失败、受保护、空相册和照片墙。
- `AppResources::loadImage` 通过回调交付原图或动画首帧以及可选的动画字节。下载或解码失败时交付空图。相同地址和超时设置的在途请求共用一次下载和解码，完成后不保留结果。详细规则见[图片处理职责](../src/ImageProcessing/README.md)。
- 头像、音乐封面、文章封面以及友链、番剧、动态、相册和罗盘使用同一套视口与释放规则。动态页的各张卡片共用一份作者头像。
- `src/Widgets/PostCard` 按列表、窄屏和网格分别排版。列表封面占卡片宽度的 38%，窄屏和网格的封面位于顶部，宽高比分别为 2∶1、16∶9。点击标题、封面或右侧箭头打开文章，分类名和标签分别打开对应的归档。
- 封面进入视口时才请求。卡片隐藏或离开视口超过一屏时，销毁请求上下文并释放原图与缩放结果。`PostCover` 复用图像缓存，绘制渐隐和跟随指针的主题色光晕。开启减少动态效果后，封面停止缩放，按压时保留颜色反馈。
- `src/Widgets/UiMotion.h` 统一归档、分类和卡片的数值过渡。运行时开启减少动态效果会让正在播放的过渡直接到达目标状态。
- `src/Widgets/BannerCarouselWidget`：创建后自行监听 AppResources、主题和布局变化；取得对应地址表后通过 AppResources 请求图片，独立管理播放索引、预取、取消、双图片槽位和动画。滚远或隐藏时释放两层图像。

## 启动顺序与路径

1. 浏览器在 [startup.js](../run/server/www/startup.js) 中并行请求应用和清单内的资源，写入 Emscripten 内存后调用 `main`。桌面端直接进入 `main`。
2. `main` 创建 QApplication 和 Widget。`BasicFramework` 构造时调用 `AppResources::initialize`。`ConfigManager` 通过 `QMetaEnum` 遍历 `ConfigId`，得到配置的相对路径。
3. [StartupResourceLoader](../src/Core/AppResources/Internal/StartupResourceLoader.cpp) 按批交付字节。网页端取走相应路径的预取数据，桌面端由 `NetworkManager` 并行请求。两端使用相同的 JSON 解析和字体注册逻辑。
4. 配置全部就绪后，`AppResources` 把字体路径交给 `FontManager`。成功注册并应用字体时发出 `ready`。失败时 `failed(file)` 携带资源路径，桌面端取消同批余下请求，网页端可重新加载。
5. BasicFramework 按原顺序创建轮播控件、标题、ContentWidget 和波浪控件；轮播控件在构造时检测到资源已就绪，自行取得图片地址，进入视口后加载首图并按需预取下一张。后续每张图片及主题/断点切组都不经过 BasicFramework。

所有请求都是异步的，不使用 QEventLoop::exec 等同步等待，也不需要 Asyncify。配置路径通过 src/Core/ResourcePath.h 中引入的枚举统一访问，使用 configPath(ConfigId::banner) 等调用从枚举名称生成路径，并统一生成 config/<名称>.json 路径。媒体路径来自 JSON，按站点入口目录解析（不是 config/ 目录）。banner.json 启动时读取一次，切换主题/断点只更换已解析的地址表；图片仍以6秒周期预取和取消，保留双槽位、1.2秒淡出与放大动画。

新增、删除或重命名运行时 JSON 时，在 `src/Core/Defs.h` 中手动更新 `ConfigId`，同步调整 `ConfigManager` 解析分支并重新编译。普通内容更新只需重新生成静态文件。

全部首页控件统一在配置和字体就绪后创建，也不保留配置加载状态、刷新/重试按钮和普通图片的请求号/队列状态。内容更新后重新打开应用或刷新浏览器页面即可读取新配置。

## 预览与部署

公开资源目录结构：

```text
www/
├── index.html
├── startup.js
├── startup.json     # 静态生成器写入配置与字体清单
├── wasm-build.json  # CMake 写入当前构建信息
├── config/      # 29 份启动配置及文章、相册详情子目录
├── Images/
└── font/
```

`python -m generator.build --output <站点目录>` 自动写入 `<站点目录>/config/`；
JSON 中的 `Images/...`、`font/...` 仍相对站点入口目录，兼容项目子目录部署。

```powershell
cd run/server
.\.venv\Scripts\python -m pip install -r requirements.txt
.\.venv\Scripts\python preview.py
```

本机统一使用 `run/server/www/` 和8000端口。在 CLion 中选择 WASM profile 并构建，
CMake 自动将 JS、WASM、qtloader 复制到 `www/`，覆盖上次产物。
执行 `run/serve-wasm.ps1` 启动 Flask 静态预览，桌面端也从该服务读取资源。
完整步骤见 [WASM 说明](wasm.md)。发布时上传 `www/`，不上传预览服务 或原稿目录。

WASM 以入口页面所在目录为资源基址，支持 GitHub Pages 的 `/仓库名/` 子目录。桌面开发默认访问 `http://localhost:8000/`。正文的媒体与导航规则见[文章阅读页](markdown.md)。

## 验证

在仓库根目录使用[统一测试入口](../tests/run.py)。[运行说明](../README.md#构建和测试)列出各组依赖和命令。生成器验证文章索引和静态正文，桌面端验证正文协议、媒体、显示设置、集合页导航和[公共控件](../tests/qt/ControlsTests.cpp)，WASM 测试通过临时 Flask 服务检查页面启动、文章导航、主题与媒体请求。历史实测数据见 [WASM 实测记录](wasm.md)。
