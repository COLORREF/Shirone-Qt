# 首页示例内容集

此目录是部署前的私有内容源，可能含有密码、未公开照片和草稿。请仅部署[生成器](../generator/build.py)输出的 [www/](../www/) 目录。来源及逐文件 SHA-256 见[迁移清单](../archive/manifest.json)。上游代码许可副本见 `UPSTREAM-LICENSE`。图片等第三方素材的权利归其原作者，仓库代码许可证不代表单独授予所有素材的再分发权。

## 目录与用途

- `post-assets/` 保存[文章管理](../../../docs/markdown.md)导入的私有配图，按文章标识和原相对路径组织。发布时仅将公开、未加密文章引用的导入图片复制到 `www/Images/Imported/`。
- `code-trees/` 保存允许通过 [`@[code-tree]`](../../../docs/markdown.md#文件树和代码树) 公开的示例源码。构建时会递归读取指令指定的目录，把文件内容写进正文 JSON。请勿放入密钥或私有源码。
- `posts/` 中有 22 篇迁移原稿和 1 篇本地编写的[中文渲染全览](posts/markdown-gallery/index.mdx)，包含草稿和加密演示。不能通过静态文件服务公开此目录。
- `series/`：2 个系列定义，用于标题、默认分类与统计。
- `moments/` 中的 6 条 Markdown 原稿用于[动态页](../../../docs/static-home.md#动态)和站点统计。
- `about.md` 是关于页的 Markdown 正文，与文章、动态共用排版流程，不进入文章索引和站点统计。
- `config/` 中的 `timeline.json`、`projects.json`、`devices.json`、`games.json` 和 `skills.json` 分别维护时间线、项目、设备、游戏和技能。项目与游戏的示例封面位于 `www/Images/Projects/` 和 `www/Images/Games/`，取自 Shirone 的开发测试素材。发布前请换成有权使用的图片。
- `albums/` 按目录存放[相册](../../../docs/static-home.md#相册)的 `info.json` 与本地照片。示例沿用 Shirone 的开发测试素材，未获统一的再分发授权，公开部署前请替换为有权使用的图片。受保护的示例只保留公开说明。
- `snippets/`：文章引用的片段，不是独立文章，不计入统计。
- `config/` 由[站点编辑器](../../../docs/static-home.md)维护，含站点、横幅、字体、导航、侧栏、动态等配置。音乐曲目通过 [music.json](config/music.json) 的 `audio_url` 引用公开音频。
- [迁移清单](../archive/manifest.json)：复制来源、目标路径、大小和校验值；目标路径相对于 `run/server`。增补资源使用条目内的 `source_commit` 标注来源版本，其余条目使用清单顶层版本。由参考配置派生的 `config/` 不属于逐字节复制文件。

文章、动态和相册共用[密码判断规则](../../../docs/static-home.md#内容规则)。数字 `0` 也算已设置密码。加密文章只保留索引，加密动态不发布，受保护相册只发布公开元数据。切换保护状态后，重新生成并同步删除远端旧文件。

手工放在 [www/Images/](../www/Images/) 下的资源始终公开。文章配图按 `Posts/<文章目录>/<原文件名>` 组织，例如 `Posts/guide/cover.jpeg`。动态配图位于 `moments/`，音乐封面位于 `Music/`，头像和移动抽屉插画位于 `Profile/`。

文章原稿中的 `./cover.jpeg` 等相对路径未重写。导出脚本以文章所在目录为基准映射到公开图片路径，不把私有磁盘路径直接返回客户端。正文中的外链按需加载。MDX 支持 [Shirone 示例](posts/mdx-showcase.mdx)中的静态表达式和 14 种原生组件，其他组件保留可见文字或静态占位。正文发布规则和支持范围见[文章阅读页](../../../docs/markdown.md#mdx-原生组件)。

复制范围覆盖已实现页面的数据来源、文章随附图片与 Audio Reader 示例引用的五段语音（公开路径为 `assets/audio/`）。未复制 Live2D 等未实现功能的专用资源。已有字体和 Qt SVG 继续沿用原路径。

## 中文渲染全览

本地预览打开 `/?post=markdown-gallery`。文章按置顶和发布日期排序，使用 `snippets/cinema-*.md` 演示整篇引用、行号范围和命名区域。封面、两张动图和 6 秒无声片头位于 [Images/Posts/markdown-gallery/](../www/Images/Posts/markdown-gallery/)。这些本地示例未列入上游迁移清单。图集、语音和站点配置代码树复用仓库已有资源。外部仓库卡片与平台视频需要网络。

生成流程见[静态站点说明](../../../docs/static-home.md)。
