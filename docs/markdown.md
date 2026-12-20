# 文章阅读页

## 写作和发布

在 `run/server/content/posts/` 编辑带 frontmatter 的 Markdown 文件。例如 `guide/index.md` 中的 `![预览](./cover.jpeg)` 读取 `run/server/www/Images/Posts/guide/cover.jpeg`。单文件文章 `example.md` 同样以原稿所在目录为基准，对应 `www/Images/Posts/`。生成器只读取已放入公开目录的资源，不自动复制私有文件。

在 `run/server/` 安装 `requirements-generator.txt`，运行 `python -m generator.build --check` 核对改动，再运行 `python -m generator.build`。配置编辑器的“预览并生成站点”走相同流程。预览服务仍只读取 `www/`，无需运行 Markdown 解析器。编辑原稿后需要重新生成。

- 每篇公开、未加密的文章对应 `config/articles/post-<标识>.json`。`posts.json` 的 `body_url` 带内容版本，首页只加载摘要。首次升级请同时发布程序、JSON、字体与图片。
- 草稿、隐藏和未来文章不建立索引。设置 `encrypted: true` 或非空 `password` 的文章仅保留摘要信息，正文地址为 null。生成器会删除已下架的同格式正文文件。发布到远端时也要同步删除旧文件，`www/` 中手工放入的图片和其他资源始终公开。
- WASM 可用 `?post=markdown#an-h2-header` 直接定位。站内正文可链接到 `/posts/guide/` 或同篇的 `#标题锚点`。导航沿用 `ContentWidget` 和 `TransitionStackedWidget`。

## 排版与交互

正文支持标题、段落、强调、删除线、行内代码、链接、脚注、引用、分隔线、嵌套列表、任务列表、可横向滚动的表格、围栏和缩进代码。高亮器按语言产生语义片段，未知语言保留原文。代码支持标题、行号、行及片段标记、diff、ANSI、折叠、复制和软换行。示例见 [expressive-code.md](../run/server/content/posts/expressive-code.md)。

图片可用 `![示意图 w-50%](./cover.jpeg "图注")` 限制宽度。图组使用 [:::grid](../run/server/content/posts/image-grid-demo/index.md)，支持列数、比例、居中裁剪和等比完整显示。单击可看大图，用左右方向键或滑动切图，Esc 关闭。图组之间独立。

| 视口宽度 | 正文行为 |
| --- | --- |
| 小于 480px | 图组单列 |
| 480–767px | 图组最多两列，根字号 14px，文章左右各 1.5rem |
| 768px 起 | 图组使用配置列数，根字号 16px，文章左右各 2.25rem |
| 1024px 起 | 显示左侧栏和启用的文章横幅 |
| 1280px 起 | 目录进入右栏并吸顶，窄于该断点使用浮动目录 |

提示块、步骤、折叠面板、同一篇内的联动选项卡、标记、剧透、缩写和片段引用由生成器转换。MDX 不执行脚本或交互组件。数学表达式与 Mermaid 目前保留源码，文件树按列表或代码展示，多文件代码用选项卡展示，视频与仓库链接不加载第三方播放器或实时信息。参考项目的系列导航、评论和分享面板不属于正文组件。

## 嵌入其他 Qt 程序

[Markdown](../src/Widgets/Markdown/) 只依赖 Qt Core、Gui 和 Widgets，启用 CMake AUTOMOC。宿主按以下顺序组装。

1. 创建 `Markdown::View`，放进由外部滚动的纵向布局。`setStyle` 传入字体、颜色、绘制图标的回调和视口状态。主题或断点变化时重新传入样式。
2. 连接 `imageRequested`，用相同地址调用 `setImage(url, image)`，失败时传空图。按需在滚动时调用 `retainImagesAround` 释放远处原图。宿主处理 `linkActivated`，通过 `anchorY` 取得相对正文顶部的锚点位置。
3. 将文章 JSON 的 `blocks` 数组传给 `setBlocks`。文本块使用 `spans`，嵌套容器使用 `blocks` 或 `items`，代码块使用按行的 `lines[].spans`。结构可对照 [article.py](../run/server/generator/article.py) 和 [code_blocks.py](../run/server/generator/code_blocks.py)。

站点适配集中在 [ArticlePage](../src/Widgets/ArticlePage/ArticlePage.cpp)，负责将 `Palette`、`UiFont`、`SvgIcon` 和 `AppResources` 接入正文。页面尺寸在 `UiMetrics::Article`，组件内部的排版及高亮参数在 `Style.h` 和 `CodeStyle.h`。
