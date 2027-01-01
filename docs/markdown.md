# 文章阅读页

## 支持边界与降级

Shirone-Qt 将文章转换为可离线排版的结构化正文，桌面与 WASM 共用 Qt 控件。写作时优先选择 Markdown 和已登记的扩展。每种语法都有允许的位置和子内容，支持两种写法不代表可以任意嵌套。

| 输入 | 可以依赖的行为 | 超出范围时 |
| --- | --- | --- |
| 基础 Markdown | CommonMark 解析器加 GFM 插件，以及下文列出的中文强调、脚注等规则 | 其他方言没有兼容承诺，未识别的普通语法可能按文字显示 |
| Shirone 扩展 | 以参考版本 `15242f7` 为基准，登记了 [23 项扩展](../run/server/generator/extensions.py)，有 [34 种写法示例](../run/server/tests/test_extensions_contract.py) | 先验证整组内容。混合图组按原顺序显示图文，缺项或选项标识重复的选项卡保留普通正文 |
| 常用 HTML | 下表所列标签转换成已有的段落、行内样式、列表、表格或媒体 | 普通包装尽量保留可读子项。复杂表格改用顺序阅读，无法嵌入的媒体保留安全链接、说明或占位 |
| 静态 MDX | 只在 `.mdx` 中识别下文的 14 个组件、静态属性与受限模板 | 缺少有效标签、属性或内容时保留能确认的静态文字，动态内容显示为 `〔动态内容〕`。普通 `.md` 的花括号仍可作为正文 |

### HTML 范围

| 用途 | 标签和限制 |
| --- | --- |
| 文字 | `strong/b`、`em/i`、`del/s/strike`、`ins/u`、`sup/sub`、`code/kbd`、`mark`、`abbr`、`br` |
| 链接与图片 | `a`、`img`，按标签读取 `id`、`name`、`href`、`title`、`src`、`alt`、受限尺寸和 `data-no-enhance`。链接接受相对路径、锚点、HTTP(S) 和邮件地址。图片不使用邮件地址 |
| 段落和分组 | `p`、`h1` 至 `h6`、`blockquote`、`hr`、`pre`、`ul/ol/li`、`details/summary`。保留 `ol start` 和 `details open`。整体包装 `div/span/section/article/figure/figcaption` 只保留分段与可读内容 |
| 表格 | `table/caption/thead/tbody/tfoot/tr/th/td`，支持合法合并与对齐。推荐用 `align`，兼容单独的 `text-align: left`、`center` 或 `right`。内表按行列转为文字，无法平铺的折叠等内容按行改为有序列表 |
| 媒体 | `audio/video/source` 按本文的媒体规则处理。`iframe` 只为允许的平台重建播放地址。其他嵌入不加载网页 |

不支持任意 CSS、JavaScript、事件属性、动态 JSX、表单逻辑、浏览器布局和任意第三方组件。HTML 的 `class`、样式和事件不会透传。脚本、样式表、模板、文档头及普通注释不作为正文。要展示这些源码，请使用代码围栏或行内代码。请勿在公开原稿或可引用目录存放私密信息，生成器无法判断普通文字的保密性。

### 检查文章

在 `run/server/` 执行 `python -m generator.build --check`。查看命令行或配置编辑器“预览并生成站点”中的“文章诊断”。诊断包含源文件、行号、编号和处理结果，引用片段还显示引用链。同一来源、同一原因的提示合并列出行号。行内错误通常定位到段落或容器起始行。诊断不会写入站点。

- 普通生成遇到可恢复的语法错误时，保留正文、标题、替代文字或链接，无法恢复的内容用局部提示代替。例如 `MD_GRID_MIXED` 表示图组里混有正文，读者仍能按原顺序看到图文。高亮、公式或图表排版失败时保留相应源码。
- 遇到解析器内部异常（`MD_INTERNAL`）、正文协议校验失败、无效配置、发布资格不明或输出路径越界，普通生成也会在写入前停止。报告内部错误时请附上诊断和可公开的最小示例。
- `python -m generator.build --check --strict-markdown` 适合发布检查。任一文章诊断都会使检查失败，单纯的文件差异不会。去掉 `--check` 后，严格检查通过才会写入。

维护者可查阅[渲染架构、协议和验收规则](markdown-contract-proposal.md)。

## 写作和发布

### 导入普通 Markdown

1. 在 `run/server/` 执行 `.\.venv\Scripts\python.exe config_editor.py`，选择“文章管理 → 导入 Markdown…”。支持 UTF-8 的 `.md` 和 `.mdx`。已有属性会预填，缺少标题时使用第一个一级标题或文件名，日期默认为已保存的站点时区当天。
2. 核对文章标识、标题、发布时间、分类、标签、封面和摘要。标识决定文章链接，不能覆盖同名文章。默认勾选草稿。确认清单后，外部原稿保留原位，带 YAML 属性的副本写入 `content/posts/<标识>/index.md` 或 `index.mdx`。今后编辑此副本，外部原稿不会自动同步。
3. 可选复制正文和封面引用的相对路径图片。支持同目录及子目录内的 PNG、JPEG、WebP、GIF、AVIF。图片按相对路径保存在 `content/post-assets/<标识>/`。远程图片不下载，父目录引用及缺失文件需手动调整。只复制确认时检测到的图片，后续新增配图请按原相对路径放入对应私有目录。
4. 双击列表中的文章编辑属性。直接放在 `content/posts/` 的普通文件标为“待补齐”，保存会就地补写属性。保存保留正文及其他 YAML 字段，重新序列化的 YAML 不保留注释和原格式。
5. 取消草稿和隐藏，确认发布时间已到，点击“预览并生成站点”。只有公开且未加密的文章使用的导入图片会生成到 `www/Images/Imported/`，同内容图片共用一份。下架时重新生成，并同步删除远端旧文件。不要将 `content/` 上传到公开站点。

### 手动管理

也可以在 `run/server/content/posts/` 编辑带 frontmatter 的 Markdown 文件。例如 `guide/index.md` 中的 `![预览](./cover.jpeg)` 读取 `run/server/www/Images/Posts/guide/cover.jpeg`。单文件文章 `example.md` 同样以原稿所在目录为基准，对应 `www/Images/Posts/`。生成器优先读取对应的私有 `post-assets` 配图，再查找公开目录。

在 `run/server/` 安装 `requirements-generator.txt`，运行 `python -m generator.build --check` 核对改动，再运行 `python -m generator.build`。配置编辑器的“预览并生成站点”走相同流程。预览服务仍只读取 `www/`，无需运行 Markdown 解析器。编辑原稿后需要重新生成。

- 每篇公开、未加密的文章对应 `www/config/articles/post-<文章标识的哈希前缀>.json`。具体地址以 `www/config/posts.json` 的 `body_url` 为准，其中包含正文版本号。首页只加载摘要。首次升级请同时发布程序、JSON、字体与图片。
- 公开且未加密的正文只展开一次共享片段。未填写 `description` 时，从正文树的标题、段落、列表、表格和静态组件标签等提取最多 160 个字符。剧透用省略号替代，注解弹窗、收起的正文和未选中的选项不进入自动摘要。
- 字数取同一份正文树，计入折叠正文、其他选项的正文和剧透。代码块、预格式文本、公式、网址、弹窗注解和系统占位不计入，行内代码按文字计算。中日韩文字逐字计数，连续的其他字母和数字算一个词。允许显示字数的加密文章沿用原稿清洗计数，不展开片段。
- 草稿、隐藏和未来文章不建立索引。设置 `encrypted: true` 或[配置密码](static-home.md#内容规则)后，文章保留索引，`body_url` 为 `null`。例如 `password: 0` 也会阻止发布正文。设置 `hideHomeContent: true` 可同时隐藏加密文章的摘要、封面和字数。
- 文章下架或改为加密后，重新生成会删除旧正文。部署时请同步删除远端旧文件。`www/` 中手工放入的图片和其他资源始终公开。
- WASM 可用 `?post=markdown#an-h2-header` 直接定位。站内正文可链接到 `/posts/guide/` 或同篇的 `#标题锚点`。导航沿用 `ContentWidget` 和 `TransitionStackedWidget`。

## 排版与交互

正文支持标题、段落、强调、删除线、行内代码、链接、脚注、引用、分隔线、嵌套列表、任务列表、可横向滚动的表格、围栏和缩进代码。代码支持标题、行号、行及片段标记、diff、ANSI、折叠、复制和软换行。示例见 [expressive-code.md](../run/server/content/posts/expressive-code.md)。

Markdown 与 MDX 共用[字体度量](../src/Widgets/Markdown/Typography.h)和[正文布局](../src/Widgets/Markdown/Layout.cpp)。二至四级标题与紧随的段落、列表或 MDX 组件之间保留 8 像素。行内代码在标题中随标题字号缩放。在文章中悬停标题或用 Tab 聚焦时，标题末尾会显示链接按钮，点击可复制章节链接。[ColorProfile.json](../resource/Profiles/Palette/ColorProfile.json) 分别配置明暗主题下的正文、标题与列表标记（`ProseBody`、`ProseHeading`、`ProseMarker`），以及 HTML 表格中预格式文本的前景与背景（`ProsePreText`、`ProsePreBackground`）。链接和组件的主题色继续跟随站点配色。

当表格宽于正文时，悬停或用 Tab 聚焦可在右上角看到“放大表格”，以触摸为主的设备直接显示按钮。点击后表格会在独立弹窗内按列宽折行，列数或行数较多时可继续横向和纵向滚动。按 Esc、点关闭按钮或点遮罩退出，正文保留原来的横向滚动位置。

生成器通过 [highlight.mjs](../run/server/generator/highlight.mjs) 批量调用与参考项目同版本的 Expressive Code 和 Shiki，按 `github-light`、`github-dark` 的顺序保存前景色和背景色。标记上的文字已按背景调整对比度。未知语言以纯文本展示。Qt 根据明暗模式选择颜色，[CodeStyle.h](../src/Widgets/Markdown/CodeStyle.h) 管理标记、行号和分隔线样式，代码框背景、标题栏底色及选区沿用站点调色板。

图片可用 `![示意图 w-50%](./cover.jpeg "图注")` 限制宽度。图组使用 [:::grid](../run/server/content/posts/image-grid-demo/index.md)，支持列数、比例、居中裁剪和等比完整显示。封面与正文散图按文档顺序轮播，每个网格单独分组。单击打开查看器，左右方向键、横向滑动、侧边箭头和缩略图均可切图。到达末尾后循环播放。

正文图片、封面和图组请求失败后保留原有位置，并提供手动重试。查看器内也可单独重试当前图片。重试期间隐藏按钮，加载成功后恢复预览。列表封面保留文章跳转功能，失败时显示提示，再次显示卡片时重新请求。

正文和查看器按图片自身的帧间隔和循环次数播放 GIF 与动态 WebP，写法与静态图相同。正文图片离开可见区域后暂停，离开视口超过一屏时释放原图、缩略图、动画字节和播放器，并撤销未完成的图片请求。查看器只播放当前图片，缩放和旋转时保持播放。桌面发布需保留 Qt 的 `imageformats/qgif` 和 `imageformats/qwebp` 插件。

查看器支持滚轮或双指缩放、拖动平移、原始尺寸、左右旋转、水平和垂直镜像、重置、自动播放、全屏和隐藏缩略图。切图时重置当前变换。单张图片隐藏轮播按钮。按 Esc、Delete、Backspace，点击空白或在适配状态下竖向滑动可关闭。

[Lightbox](../src/Widgets/Markdown/Lightbox.cpp) 管理图集、输入和控件。桌面与 WASM 共用 [PhotoView](../src/Widgets/Markdown/PhotoView.cpp) 的 `QQuickWidget` 视口。背景在打开时截取一次，主图和上一张图片由 Qt Quick 场景图显示。变换时复用纹理，切换动画结束后释放上一张图的纹理。查看器只保留当前及配置的相邻原图，底部预览条只保留可见缩略图，翻页时撤销超出范围的请求。

打开时从正文图片所在的位置等比展开，遮罩与控件在 350 毫秒内淡入。网格裁剪导致宽高比不匹配时，图片改为上移、略微放大并淡入。按钮、快捷键和单击图片触发的缩放具有过渡动画，滚轮和双指缩放即时响应。展开、缩放、旋转和镜像沿用参考项目 Fancybox 6.1.15 的弹簧参数，按 60 Hz 采样后按实际时间插值。开启“减少动态效果”会跳过这些动画和切图过渡。

| 视口宽度 | 正文行为 |
| --- | --- |
| 小于 480px | 图组单列 |
| 480–767px | 图组最多两列，根字号 14px，文章左右各 1.5rem |
| 768px 起 | 图组使用配置列数，根字号 16px，文章左右各 2.25rem |
| 1024px 起 | 显示左侧栏和启用的文章横幅 |
| 1280px 起 | 目录进入右栏并吸顶，窄于该断点使用浮动目录 |

## 目录与阅读模式

普通布局在宽屏右栏显示文章目录。窄屏与阅读模式共用浮动目录，打开时暂停页面滚动，目录内可独立滚动，Tab 在面板内循环。选择章节、点遮罩或按 Esc 关闭目录并将焦点还给入口。开启减少动态效果后直接定位章节。

点击文章页右下方的书本按钮进入阅读模式，隐藏横幅、顶部导航、分类栏、两侧栏和页脚。标准布局最大宽度为 48rem，视口超过 768 个逻辑像素时可以切换到 64rem。切换模式或宽度时按视口上方三分之一处的正文块恢复位置。点击底部关闭按钮或按 Esc 退出，离开文章页也会退出。

## 文章页尾

所有文章共用页尾。打开配置编辑器的“文章详情”或修改 `content/config/article.json`，重新生成站点即可生效。版权、分享、更新提醒可分别开关。两组推荐各设 0 至 6 篇，设为 0 隐藏对应组。默认距更新满 90 天显示提醒，未更新时使用发布日期。距今天数由阅读端按 UTC 日历日计算，静态站点无需每天重新发布。

默认许可协议为 CC BY-NC-SA 4.0，作者取个人资料中的名称。单篇文章可在 YAML 中用 `license: false` 隐藏声明，或用以下字段覆盖站点默认值。作者链接和转载来源均可省略。

```yaml
license:
  name: CC BY 4.0
  url: https://creativecommons.org/licenses/by/4.0/
  author:
    name: 示例作者
    url: https://example.org/
  source: https://example.org/original/
```

站点生成器在筛除草稿、隐藏和未来文章后，把每篇文章的阅读链接写入 `posts.json` 的 `reading`。客户端按标识从同一份索引取标题、分类和日期，点击时才加载目标正文。

- `prev` 指向公开列表中后一篇，`next` 指向前一篇。列表先置顶，再按发布时间倒序。系列内优先按 `seriesOrder` 升序，再按发布日期升序，系列首尾缺少的一侧沿用全站顺序。
- `related` 默认三篇，共享标签越少见，权重越高，同分类额外加分。`random` 默认两篇，用当前和候选文章的标识稳定抽取，排除当前文章和已推荐文章。

分享使用部署目录下的 `?post=文章标识` 链接，保留网站子目录。海报由 Qt 本地绘制，导出宽 1080 像素的 PNG。二维码使用随源码提供的 [Nayuki QR Code generator 1.8.0](https://github.com/nayuki/QR-Code-generator/tree/v1.8.0/c)（MIT）。关闭 `include_cover` 或封面不可用时使用站点标题布局。扫码设备需要能访问该地址，本机预览的回环地址仅供本机使用。Windows（MSVC）和支持 Web Share 的浏览器提供系统分享入口，其他环境仍可复制地址、保存海报。

## 扩展支持

升级时需同时发布客户端、重新生成的文章索引和正文。

### 行内内容与交互

- 中文紧邻全角或半角括号时都可以使用强调，如 `中文**（加粗）**示例` 和 `分别介绍**概念甲(A)**和**概念乙(B)**两种方案`。代码片段和转义字符仍按 Markdown 规则处理。
- `:spoiler[文字和 **强调**]` 内的内容一起显示或隐藏。点击、轻触、回车或空格都可切换。用 `*[API]: Application Programming Interface` 定义缩写，聚焦后按回车或空格查看释义，按 Esc 关闭。术语用字母或数字开头，最长 48 个字符，重复定义保留原文。
- 语义高亮的类型名忽略大小写，例如 `==提示=={.TIP}`。未知类型、空白内容和三等号保持原样。
- 图片可与正文混排，也能放在标题或表格里。复制文字时用替代文字表示图片。一张图片独占一行时保留图注，同一行多图按行内对象排版。图组只接受图片与分隔空白，夹有说明时整组改为普通图文。HTML 图片可指定 `width="45%"`，加上 `data-no-enhance` 会保留原始替代文字，标题只用作提示。标题锚点不包含图片替代文字。
- HTML 支持 `sup`、`sub`、`u`、`ins`、`abbr`、元素 ID 和命名锚点。表格支持 `rowspan`、`colspan` 和单元格对齐，放大预览时保留合并关系。表格内可留空行，单元格中的段落和列表项分块排版。`ul` 显示圆点，`ol` 按 `start` 编号，嵌套列表逐级缩进。`pre` 保留换行和缩进，整块使用同一圆角背景，行内 `code` 仍按文字宽度着色。
- [选项卡](../run/server/content/posts/option-groups.md)用左右方向键循环切换，Home 和 End 跳到首尾，窄屏可横向滑动。用 `tabs#组名` 或 `tabs{sync="组名"}` 按值联动。标题可用 `@tab **标签**#value`，标题与正文之间留空行。紧贴文字的 `#` 指定选项值，空格后的 `#` 属于标题。组内值重复或缺少正文时按普通内容显示。客户端在本机或浏览器中记住手动选择，未命名的组独立使用。已保存的值不存在时采用首个 `@tab:active` 或第一项。
- 提示框、`:::details` 和 HTML `<summary>` 标题支持行内格式。在 `<details>` 中用空行分隔标签和 Markdown 正文。按 Tab 聚焦折叠标题，按回车或空格切换。
- [折叠面板](../run/server/content/posts/collapse-panels.md)使用无序列表，标题和正文之间留一行。标题保留行内样式。`expand` 默认展开，`:+` 指定展开，`:-` 指定收起。手风琴模式优先展开第一个 `:+`，没有指定项时才由 `expand` 决定是否展开第一项。

### 文件引用

单独一行写入 `<!-- @include: src/content/snippets/include-example.md#public-api -->`。可以把区域名换成行号范围 `{2-5}`、`{-5}` 或 `{2-}`，行号从 1 开始且包含两端。区域使用 `# region 名称` 和 `# endregion`，也可使用 `//` 或 HTML 注释。

生成器在解析 Markdown 前展开引用，嵌套路径相对当前片段所在目录解析。仅允许引用 `content/` 下的 `snippets`、`includes`、`code-trees` 和 `post-assets` 中的 UTF-8 文件，请只在这些目录放置可公开引用的内容。围栏示例保留原文。每篇最多 512 次、32 层，累计读取 2 MiB。缺失、越界、循环、范围无效或超限时显示 `〔引用片段不可用〕`，诊断定位到原文件。

### MDX 原生组件

桌面端和 WASM 使用相同的 Qt 控件渲染 [mdx-showcase.mdx](../run/server/content/posts/mdx-showcase.mdx)。已有生成环境需在 `run/server/` 执行 `python -m pip install -r requirements-generator.txt` 更新依赖，然后运行 `python -m generator.build`。Tree-sitter 及其 TSX 语法包仅用于构建。客户端不需要 WebView、WebEngine 或 Svelte 运行时。

| 用途 | 支持的组件 |
| --- | --- |
| 卡片与装饰 | `Card`、`AccentBar`、`Badge`、`Divider`、`Skeleton` |
| 加载与进度 | `LoadingIndicator`、`ProgressIndicator`（线性进度） |
| 按钮与选择 | `Button`、`Chips`、`SegmentedButton`、`Switch`、`Checkbox` |
| 输入 | `Slider`、`TextField` |

在文件开头按示例路径导入组件。在正文中单独成块书写 JSX，或用 `div` 组合多个控件。例如下面的两个控件在窄屏下纵向排列。

```mdx
import Switch from "@components/atoms/selection/Switch.svelte";
import Slider from "@components/atoms/selection/Slider.svelte";

export const defaults = { enabled: true, level: 60 };

初始值为 {defaults.level}。

<div class="grid grid-cols-1 md:grid-cols-2 gap-4 my-6">
  <Switch client:visible checked={defaults.enabled} icons label="启用通知" />
  <Slider client:visible value={defaults.level} label="音量" />
</div>
```

[生成器](../run/server/generator/mdx.py)按导入路径识别组件，支持常量、对象属性、数组、整数或字符串加法，以及示例中的 `数组.map((项, 索引) => JSX)`。它将结果写入正文的 `mdx` 块，保留显示属性和子节点，不加载作者模块或执行事件脚本。未适配的组件保留正文、标签或替代文字，无法静态解析的内容显示为 `〔动态内容〕`。代码示例和公式沿用原有处理流程。

导入路径、组件属性与布局类以[静态清单](../run/server/generator/mdx_props.py)为准。`client:visible` 在示例中仅作兼容标记。模板函数体限单个 JSX 元素，每篇最多展开 256 个数组项和 2048 个组件节点。按钮需有可读标签，选择控件需有有效选项。依赖事件的操作可能只保留静态说明。声明应集中在文件开头并与正文空一行。声明破损时会隐藏边界不明的区域，遇到空行后的井号标题才恢复正文。请检查诊断，补全声明。

[原生布局](../src/Widgets/Markdown/Mdx/Block.cpp)支持示例用到的网格、横纵排列、换行、间距与主题色类。筛选、选择、拖动和输入只更新当前文章内的控件状态，调整宽度或主题时保留状态，重新加载正文时恢复初始值。加载动画和骨架屏在离开可见区域时暂停，并遵循“减少动效”设置。支持范围限于示例使用的属性和布局方式，不提供通用 CSS、任意 JSX 或跨组件脚本绑定。

### 文件树和代码树

文件树支持嵌套列表和语言为 `file-tree` 的终端输出围栏。带子项的目录默认展开，名称末尾加 `/` 让目录初始折叠。点击目录或聚焦后按空格可切换状态。用 `++` 和 `--` 标记增删，名称后接 ` # ` 和注释，`icon="simple"` 可切换到简洁图标。

```markdown
:::file-tree{title="目录结构"}
- src
  - widgets/
    - ++ Viewer.ts # 新增预览
    - -- Legacy.ts # 已移除
  - **index.ts**
:::
```

在 `:::code-tree` 内放多段代码围栏，用每段的 `title` 指定路径。用容器的 `entry` 或围栏的 `:active` 指定初始文件。宽屏左右分栏，窄屏目录移到代码上方。右上角可放大查看，返回后保留当前文件。

````markdown
:::code-tree{title="示例" entry="src/index.ts" height="380px"}
```ts title="src/index.ts"
export const title = "Shirone"
```

```json title="package.json"
{ "name": "demo" }
```
:::
````

要在构建时导入目录，将要公开的源文件放进 [`content/code-trees/`](../run/server/content/code-trees/)。下例读取该目录下的 `src/config/`，首屏展示 `siteConfig.ts`。

```markdown
@[code-tree title="Site Configuration" entry="siteConfig.ts"](/src/config)
```

路径有无前导斜杠均以 `code-trees/` 为根。生成器递归读取 UTF-8 文本，跳过隐藏项、符号链接、`node_modules`、`dist`、`__pycache__`、二进制文件和大于 256 KiB 的文件。每次导入最多 512 份、合计 4 MiB。目录不可读、越界、为空或超限时显示 `〔代码目录不可用〕`。被引用的文件全文会随公开文章发布，源文件变化后需重新生成。更多示例见 [markdown-enhancements.md](../run/server/content/posts/markdown-enhancements.md)。

### 字段卡片和注解

把同组参数写在 `:::: field-group` 中，也可以单独使用 `::: field`。字段名写在起始行，类型、默认值及状态逐行标注，用空行分隔 Markdown 描述。状态可选 `@required`、`@optional` 或 `@deprecated`。

```markdown
:::: field-group
::: field retries
@type number
@default `3`
@optional

请求失败后允许的重试次数。
:::
::::
```

用 `[+标签]` 引用定义，后续段落缩进两个空格。点击加号或聚焦后按回车打开注解，支持链接、列表、行内代码和围栏代码。同名定义按顺序编号。按 Esc 或点击外部可关闭。示例见 [markdown-fields.md](../run/server/content/posts/markdown-fields.md) 与 [content-annotations.md](../run/server/content/posts/content-annotations.md)。

```markdown
构建时会高亮源码 [+highlight]。

[+highlight]:
  **支持两种主题**

  - 高亮结果保存在文章 JSON 中。
  - 参见 [Shiki](https://shiki.style/) 和 `github-dark`。
```

## 生成依赖、数学公式与 Mermaid

要启用代码高亮和公式、图表排版，在 `run/server` 使用 Node.js 24 执行 `npm ci --ignore-scripts` 安装锁定的排版依赖。仅首次排版或缓存失效的公式和图表需要本机浏览器，Windows 默认使用 Edge，其他系统默认使用 Chrome。可用环境变量 `SHIRONE_BROWSER` 指定 Playwright 的浏览器通道，例如 `chrome` 或 `msedge`。工具缺失、超时或某项转换失败时会报告诊断，并为受影响的内容保留普通代码、LaTeX 或 Mermaid 源码。预览和发布已生成的静态站点无需 Node.js。

- 用 `$E=mc^2$` 或句中的 `$$E=mc^2$$` 插入行内公式，独占一段的 `$$...$$` 为块公式。价格里的美元符号可写成 `\$`。普通公式使用双倍分辨率蒙版。指定颜色的公式额外保存白色前景采样，Qt 只调整继承自正文的颜色，保留作者指定的文字和背景颜色。宽块公式可横向滚动。复制行内公式时保留 LaTeX 文本。
- 静态生成器用 `maskStamp` 校验已发布的公式蒙版。校验覆盖公式源码、排版模式、渲染脚本、KaTeX 与 Playwright 锁定依赖、公式字体和采样图。只更新浏览器时沿用原图，删除对应正文 JSON 再生成可强制重新排版。
- 围栏语言为 `mermaid` 时，生成器使用与参考项目相同的 Mermaid 12.3.0、dagre 布局和 classic 外观。浏览器负责测量文字和断行，[diagram.js](../run/server/generator/diagram.js) 将 HTML 标签、样式和几何图形转换成 QtSvg 可绘制的 SVG 模板。主题角色由 [DiagramTheme.cpp](../src/Widgets/Markdown/DiagramTheme.cpp) 根据当前调色板和对比度解析。切换明暗、色相或配色风格时无需重新下载。
- 图表右上角的省略号展开缩放、重置和全屏按钮。行内滚轮滚动文章，按住 Ctrl 或 Meta 滚轮缩放，放大后可拖动。全屏图表在独立弹窗中适配视口，可直接滚轮缩放和拖动。两处都支持双指缩放，范围为适配比例的 0.5 至 8 倍。关闭弹窗保留行内视图。
- 图表按源码、依赖锁文件、字体和转换脚本缓存到 `www/Images/Diagrams/*.json`。升级后重新安装锁定依赖，生成站点并同步客户端、正文、文章索引及图表目录。旧版成对 PNG 会在生成时清理。
- Mermaid 围栏的语言名忽略大小写，后面允许附加参数。语法错误时保留对应源码并输出警告。图片资源缺失或 SVG 解析失败时显示可复制的源码。模板保留静态矢量内容，不执行图内脚本。复杂 HTML 样式、外部嵌入资源及浏览器专用 SVG 特效可能无法保留。

## 仓库卡片

单独一行的 `::github{repo="LyraVoid/Shirone"}` 生成 GitHub 卡片。静态生成不需要访问 GitHub。卡片首次绘制时请求公开仓库 API，成功结果在当前阅读页会话内复用，头像沿用文章图片加载流程。接口不可用时仍可点击仓库名打开来源。行内指令仍显示为普通链接。

## 行内语音

用 `:audio-reader[片段名]{src="/assets/audio/Baka.wav"}` 或带 `src` 的 HTML `audio` 插入语音。播放器接受站点根路径和 HTTPS，站点子目录由客户端补齐。点击标签旁的扬声器播放、暂停或重试。同一篇文章只播放一段，换文或退出阅读会停止播放。表格单元格中保留来源链接。

桌面和 WebAssembly 都使用 Qt Multimedia 的 `QMediaPlayer` 和 `QAudioOutput`。语音按钮跟随播放状态更新，切换视频或离开文章时自动释放当前播放器。

## 视频

每个视频单独占一行。支持以下指令，也可以使用同平台的 HTML 嵌入地址或 `<video>` 与 `<source>`。

```markdown
::youtube{id="5gIf0_xpFPI" title="YouTube video" preload="auto"}
::bilibili{bvid="BV1fK4y1s7Qf" p=1 title="Bilibili video" preload="auto"}
::acfun{acid="ac48649632" title="AcFun video" preload="auto"}
::artplayer{src="/videos/example.mp4" title="站内视频"}
```

### 平台视频

YouTube、Bilibili 和 AcFun 共享同一份文章配置，客户端决定打开方式。

桌面端将平台视频显示为外链卡片。点击卡片，或聚焦后按回车、空格，系统默认浏览器会打开视频原页，保留 Bilibili 分 P 等参数。打开链接不会中断正文中的音视频。

视频指令需要非空 `title`。音频指令需要文字标签和 HTTPS 或站点根路径。无效的音视频指令保留原文。

[静态生成器](../run/server/generator/directives.py) 将 Markdown 指令和 HTML 嵌入转换为同一种视频块。平台视频的 `href` 指向观看页，`src` 指向嵌入页，`logo_url` 来自平台官方图标地址表。更新地址后重新导出文章和索引即可，无需重新编译客户端。

桌面端忽略平台视频的 `preload`，显示卡片时仅请求 `logo_url` 指向的图片。同一篇文章中的同平台卡片复用图片。旧文章缺少图标地址、图片加载中或加载失败时显示通用视频图标。站点和 Qt 资源文件均无需保存 Logo。

WASM 使用 16∶9 的官方嵌入页，封面和播放控件由平台提供。请将 `www/player.html` 与站点一起部署。

- 设置 `preload="auto"` 后，视频进入视口上下各 240 个逻辑像素的范围时就会请求平台页面，预览阶段不请求自动播放。点击封面即可在正文中操作播放器。滚出视口时保留播放器，滚回后无需重新加载。
- 省略 `preload` 或设置为 `"none"` 时，读者点击卡片后才会连接第三方平台并请求播放。平台或浏览器可能要求再次点击播放键。
- 浏览器不支持嵌入时显示外链卡片。平台拒绝嵌入或加载失败时，可以点击右下方的来源链接。离开文章时释放播放器。跨源隔离的限制见 [WASM 平台视频](wasm.md#平台视频)。

### 直链视频

生成站点时，文章和动态中的本地视频默认使用首帧作为封面，即使首帧是纯黑也保留。可在每个视频上分别设置截帧时间和是否跳过纯色画面。

```markdown
::artplayer{src="/videos/example.mp4" title="默认首帧"}

::artplayer{src="/videos/example.mp4" title="从 3.5 秒起跳过纯色" poster_time="3.5" poster_skip_solid="true"}

::artplayer{src="/videos/example.mp4" title="手动封面" poster="/Images/example.webp"}

<video title="跳过片头纯色" data-poster-skip-solid="true"><source src="/videos/example.mp4"></video>
```

| 指令属性 | HTML 属性 | 作用 |
| --- | --- | --- |
| `poster` | `poster` | 使用正文图片地址，优先于自动截帧。HTTPS 直链也可指定封面 |
| `poster_time` | `data-poster-time` | 以秒为单位，最多三位小数。默认 `0`，截取该时刻正在显示的帧。时间无效或超出已知时长时提示并从首帧开始 |
| `poster_skip_solid` | `data-poster-skip-solid` | 默认 `false`。设为 `true` 后，从选定帧开始逐帧查找第一张非纯色画面。若直到片尾仍全是纯色，保留选定帧 |

生成器比较画面中红、绿、蓝各通道的最大和最小值。三个通道的差值都不超过 4（范围 0 到 255）时视为纯色，以容忍轻微的压缩误差。第一次处理长段纯色视频可能较慢。

- [截帧模块](../run/server/generator/video_frames.py) 只读取公开目录中的本地视频。远程视频、播放列表和第三方平台不会触发自动截帧。旧版生成环境在 `run/server/` 执行 `python -m pip install -r requirements-generator.txt` 安装 PyAV。官方二进制包随附 FFmpeg 库，生成器无需单独的 `ffmpeg` 命令或 Qt 多媒体模块。专用虚拟环境中的旧依赖可用 `python -m pip uninstall imageio-ffmpeg` 移除。静态托管和阅读端无需安装截帧工具。
- [发布器](../run/server/generator/video_posters.py) 按原比例生成长边不超过 1280 像素的 WebP。同一视频使用相同选项时跨文章和动态复用封面。原视频、截帧时间或跳过纯色设置变化后生成新地址。发布时同步 `www/Images/video-posters/`、对应正文、文章索引和动态配置。生成器会清理不再引用的自动封面，手动封面请放在其他目录。
- 本地视频即使使用手动封面也会读取时长，正文中的 `duration_seconds` 为正整数秒，不足一秒显示为一秒。卡片右下角显示 `00:06` 或 `1:02:03`。时长未知或旧正文没有该字段时不显示标识。
- 视频卡片进入视口才请求封面，点击播放才加载视频，关闭后恢复封面。旧正文没有封面、截帧失败或图片加载失败时仍显示播放按钮。生成器用 `MD_VIDEO_POSTER` 提示作者检查视频、截帧选项或手动封面，严格检查会阻止带诊断的发布。
- 直链视频采用 16∶9 卡片，右下方可单独打开来源。关闭视频、启动其他内嵌播放器、播放语音或离开文章会停止当前直链视频。
- 原生视频接受 HTTPS 地址和从站点根目录开始的路径。示例中的 `/videos/example.mp4` 需自行放入 `www/videos/`。导入文章不会自动复制音视频。资源会公开发布。
- `artplayer` 是兼容已有文章的指令名。正文直链和 HTML 视频都由 Qt Multimedia 加载，`QVideoSink` 将视频帧交给正文卡片绘制。已有 `preload` 字段可以保留，客户端在用户点击时才创建播放器。
- 视频可随正文滚动，支持暂停、跳转、静音、重试和窗口内全屏。视频获得焦点后，按空格切换播放，按 Esc 退出全屏或关闭视频。
- 使用 URL 按需读取媒体。建议服务器支持 HTTP Range。WASM 的格式支持受浏览器限制，跨站视频需要对当前站点开放 CORS，多线程部署还需满足跨源隔离要求。详见 [WASM 音视频](wasm.md#正文音视频)。

## 嵌入其他 Qt 程序

[Markdown](../src/Widgets/Markdown/) 依赖 Qt Core、Gui、Widgets、QuickWidgets 和 Svg，启用 CMake AUTOMOC，并一同编译共用的 [ImageViewport](../src/Widgets/ImageViewport.cpp)。宿主按以下顺序组装。

1. 创建 `Markdown::View`，放进由外部滚动的纵向布局。`setStyle` 传入字体、颜色、绘制图标的回调和视口状态。主题或断点变化时重新传入样式。
2. 连接 `imageRequested(url, request)`，将异步任务绑定到 `request` 的生命周期。它销毁时取消本次订阅并忽略后续结果。成功时用相同地址调用 `setImage(url, image)`，多帧图片用 `setImage(url, 首帧, 原始编码字节)`，失败时传空图。连接 `diagramRequested`，读取对应 JSON 后用 `setDiagram(url, svg)` 传入 `svg` 字段的 UTF-8 字节。标准滚动区自动回收远处图片。自定义视口仍可通过 `retainImagesAround` 主动释放。连接 `repositoryRequested` 并通过 `setRepository(repo, details)` 回填公开仓库数据。宿主处理 `linkActivated`。对纯片段地址，在所属视图中调用 `revealAnchor` 展开目标并获取相对正文顶部的位置。支持分享章节的宿主需在 `setDocument` 或 `setBlocks` 之前连接 `anchorCopyRequested`，未连接时不创建标题复制按钮。
3. 平台视频默认通过 `linkActivated` 打开。支持平台嵌入的宿主可在解析文章前调用 `setPlatformVideoEmbedding(true)`，在 `videoCardCreated(block, card)` 中绑定平台播放器。连接 `audioRequested` 和 `videoRequested(block, card)` 处理正文播放请求，通过 `setAudioState` 回填语音状态，收到 `playbackStopped` 时停止播放。
4. 用完整的正文 JSON 对象构造 [Markdown::Document](../src/Widgets/Markdown/Document.cpp)，检查 `isValid()` 后调用 `setDocument`。只持有旧版块数组时仍可调用 `setBlocks`。`Document` 处理版本、封面和运行预算，正文结构与语义由[生成器](../run/server/generator/contract.py)校验。`isValid()` 为真时仍可能显示升级或超限提示。

文章和动态共用 [MarkdownHost](../src/Widgets/MarkdownHost/MarkdownHost.cpp) 接入主题、图片、图表、仓库信息及音视频播放。[ArticlePage](../src/Widgets/ArticlePage/ArticlePage.cpp) 负责目录与章节分享。[MomentCard](../src/Widgets/MomentsPage/MomentCard.cpp) 把脚注和回链限制在当前动态内。单条动态没有独立的分享地址，因此不显示章节复制按钮。页面尺寸在 `UiMetrics::Article`，组件内部的排版及高亮参数在 `Style.h` 和 `CodeStyle.h`。
