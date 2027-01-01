# Shirone 资源映射

- 音乐卡片的单曲循环和随机播放图标来自 @iconify-json/material-symbols 1.2.102（Apache-2.0）。试听曲《晨光 · Daybreak》和《月色 · Moonlit》由 Sound 生成，经过音量调整、尾音整理和 MP3 编码，封面为本站绘制的 SVG。

- 时间线、项目、设备、游戏和技能新增 30 枚 Material Symbols（Apache-2.0）和 13 枚 Simple Icons（CC0 1.0），来自参考项目 `15242f73` 锁定的 `@iconify-json/material-symbols` 1.2.102 与 `@iconify-json/simple-icons` 1.2.106，已对照锁文件校验包摘要。图标沿用上游路径，品牌商标归各自权利人。

- 友链示例取自参考项目 `15242f73` 的 `src/data/friends.ts`。站点名称、链接和说明保留原文。`run/server/www/Images/Friends/` 中的 [Mizuki](https://avatars.githubusercontent.com/u/225602409?v=4&s=192)、[Astro](https://avatars.githubusercontent.com/u/44914786?v=4&s=192) 和 [Material 3](https://avatars.githubusercontent.com/u/19478152?v=4&s=192) 头像取自该文件指定的 GitHub 头像地址，按 192 像素保存。

- 文章页尾使用参考项目 `15242f73` 的 Iconify 依赖。版权水印 `creative-commons` 取自 `@iconify-json/fa7-brands` 1.2.4（Fonticons, Inc.，CC BY 4.0）。分享、图片、推荐、历史、下载和重试图标取自 `@iconify-json/material-symbols` 1.2.102（Apache-2.0）。图形保留原始路径，颜色随 Qt 主题变化。

- MDX 加载指示器的[形状数据](../src/Widgets/Markdown/Mdx/LoadingShapes.h)来自 Shirone `15242f73` 的 `src/components/atoms/feedback/loadingShapes.ts`。保留上游通过 `androidx.graphics.shapes` 匹配的三次贝塞尔曲线坐标，Qt 在本地完成形状插值。按钮、开关与复选框复用资源文件中的勾选和关闭图标。

- `icons/FontAwesomeBrands/{x-twitter,steam,github}.svg`：从参考环境
  `@iconify-json/fa7-brands` 1.2.4 提取，供资料卡三个社交按钮使用。
  作者、上游和 CC BY 4.0 许可链接见该目录的 README.md；保留原始路径，统一由 SvgIcon 着色。

- `icons/MaterialSymbols/keyboard-arrow-down.svg` 从参考项目锁定的 `@iconify-json/material-symbols` 1.2.102 提取，用于归档分组，遵循 Apache-2.0 许可。
- `icons/FontAwesomeSolid/arrow-rotate-left.svg` 和 `address-card.svg` 由参考项目依赖 `@iconify-json/fa7-solid` 1.2.5 提取，保留原始路径并由 SvgIcon 着色。[Font Awesome Free](https://fontawesome.com/) 由 Fonticons, Inc. 制作，图标使用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 许可。

- `textures/` 下的五种页面 SVG 蒙版对应参考项目 `15242f73` 的 `src/styles/textures.css`。PageTexture 将蒙版按设备像素比栅格化一次，使用主题色渐变合成固定在视口上的背景。正文与页脚共用同一份缓存。三个 `preview-*.svg` 来自参考项目的 `DisplaySettings.svelte`，等高线和波浪线预览直接复用页面蒙版。

- `waves/shirone-css.svg`、`waves/shirone.svg`、`waves/shirone-compact.svg`：从参考
  `src/components/molecules/BannerWaves.astro` 提取的波浪路径和动画参数；CSS 提取候选
  与 Qt SMIL 适配的差异见 `docs/banner-waves.md`。

以下资源来自 LyraVoid/Shirone `97d62800d44c45b2e6fe534f55ba7fe5537de80b`。

- `Images/Homepage/1.webp`：`src/assets/images/banner/desktop/1.webp`，桌面 Banner。
- `Images/MobileBanner/1.webp`：`src/assets/images/banner/mobile/1.webp`，移动 Banner 资源，客户端按断点请求对应清单。
- `Images/Profile/avatar.webp`：`src/assets/images/demo-avatar.webp`，静态头像资源。
- `font/Shirone/Yozai-Medium.ttf`：上游本地字体，用于 CJK 字形；Outfit 400/500/700 来自上游锁定的 @fontsource/outfit 包，将 WOFF 容器解压还原为 Qt 桌面支持的 TrueType 格式（字形及字体表不变），应用默认字体为 Outfit。
- 标题和资料卡对应 siteConfig/profileConfig；打字机内容经核对与新参考一致。

当前轮播清单使用的分组图片见[轮播图片来源](BANNER-ASSETS.md)。Qt 按字重选择实际注册的 Outfit / Outfit Medium 字族，CJK 字形回退到 Yozai；轮播标题使用 Outfit 700，副标题使用 400 字重请求并回退到 Yozai。轮播字号、行高、间距和留白由 ResponsiveLayout / UiMetrics 管理，手机端保留小数字号。Qt 与浏览器的字体栅格化仍可能存在细微差异。

Banner、头像与资料文案从静态 JSON 读取，Qt 资源包仅保留配色与图标资源。资料源配置位于 `content/config/profile.json`，发布文件为 `www/config/profile.json`。

- 文章封面来自内容集：`run/server/content/posts/guide/index.md` 的 `./cover.jpeg` 由导出脚本解析为 `Images/Posts/guide/cover.jpeg?v=...`（文件位于 `run/server/www/Images/Posts/guide/cover.jpeg`），写入 `www/config/posts.json` 的 `cover_url`；旧的原型兼容副本 `www/Images/Posts/guide-cover.jpeg` 与临时接口 `/api/demo/post-cover` 已删除。

- 音乐封面与曲目元数据来自 `run/server/content/config/music.json`，发布为 `www/config/music.json`（`www/Images/Music/*.webp`），临时接口 `/api/demo/music-cover` 已删除；仅保留参考项目的曲目资料，没有复制其音乐录音。

- Qt 内置图标位于 `resource/icons/MaterialSymbols`，取自参考环境 `@iconify-json/material-symbols` 1.2.101。文章的字数、时间、更新、链接和目录图标沿用这套资源。代码复制图标保留参考项目 `src/plugins/expressive-code/custom-copy-button.ts` 的路径和 viewBox。Google Material Symbols 使用 Apache-2.0，许可副本位于 `resource/licenses/MaterialSymbols/LICENSE`，映射见 `src/Core/Defs.h` 的 `IconPaths`。
- 图表与图片查看器的更多、缩放、适配、全屏、旋转、镜像、原始尺寸和重置图标同样提取自 @iconify-json/material-symbols 1.2.101。垂直镜像图标将 flip-rounded 旋转 90°，播放、暂停、缩略图及翻页复用已有资源。
- 文章等宽字体沿用参考项目的 JetBrains Mono 字族。静态版 2.304 Regular 和 SemiBold 来自本机 JetBrains Runtime 的 `lib/fonts/`，未修改字形。代码块使用 SemiBold 补偿 Qt 在小字号下较细的笔画。[字体与 OFL 1.1 许可](../run/server/www/font/Shirone/JetBrainsMono-LICENSE.txt)随站点发布。
- 文件树和代码树按 Shirone `15242f73` 的 `src/plugins/markdown/core/file-tree-icons.mjs` 选择图标与颜色。新增的 6 枚 Material Symbols 和 17 枚 Simple Icons 分别取自该项目锁定的 `@iconify-json/material-symbols` 1.2.102 和 `@iconify-json/simple-icons` 1.2.106，随 `rcc.qrc` 打包。Simple Icons 图标集采用 CC0 1.0，各商标归原权利人。目录导入示例的 3 个配置文件来自相同版本的 `src/config/`，逐项记录在[迁移清单](../run/server/archive/manifest.json)。
- 顶部栏与抽屉使用 `TopAppBar.astro` 和 `navBarConfig.ts` 的图标，按参考项目 `pnpm-lock.yaml` 的完整性摘要校验后提取 21 个 SVG，复用现有的 GitHub 和外链图标。

- CategoryBar 的首页图标提取为 `home.svg`，对应参考 `CategoryBar.astro` 中的 `material-symbols:home`。

- 动态沿用 Shirone `15242f73` 的 6 条示例原稿。15 张配图和对应的 384 像素缩略图来自 `public/images/moments/` 和 `public/assets/moments/thumbnails/`，保留文件内容并放在 `www/Images/moments/` 下。地点、代码、桌面和笑脸图标取自 `@iconify-json/material-symbols` 1.2.101，沿用上述 Apache-2.0 许可。

- 番剧示例清单来自 Shirone `15242f73` 的 `src/data/anime.ts`。5 张 WebP 封面原样取自 `public/assets/anime/`，部署在 `www/Images/Anime/`。星标、书签、列表和空态图标取自同一套 `@iconify-json/material-symbols` 1.2.101，沿用上述 Apache-2.0 许可。

- 站点罗盘的 4 个分组和 11 条站点记录沿用 Shirone `15242f73` 的 `src/data/compass.ts`。文档和工具图标取自 `@iconify-json/material-symbols` 1.2.101，沿用上述 Apache-2.0 许可。其他图标复用现有资源，其中调色板使用 `palette-outline-rounded` 指向的原图标 `palette-outline`。

- 相册示例取自 Shirone `15242f73` 的 `public/images/albums/`。本地原件和外链清单位于 `run/server/content/albums/`，受保护示例只保留公开说明。生成器将本地照片和缩略图发布到 `www/Images/albums/`。图片版权归原作者所有，示例仅供开发测试，公开部署前请替换为有权使用的素材。

- 移动抽屉插画原样取自参考项目 `src/assets/images/drawer.png`，放在站点 `Images/Profile/` 下。搜索使用同一锁定版本的 Material Symbols 图标 `arrow-back`、`search-off-rounded`、`search-rounded`。

## 首页数据接入准备（2026-12-09）

已复制22篇文章、6条瞬间、2个系列和1个片段到 `run/server/content`，原稿保持非公开；文章随附图片按原目录映射至 `www/Images/Posts`，补全4首曲目的封面（保留已有 dazbee），复用现有 Banner、头像和字体。未复制音频及未实现页面的专用素材，外链也未下载。

逐文件来源、目标路径和 SHA-256 见 [manifest.json](../run/server/archive/manifest.json)，上游 MIT 许可副本见 [UPSTREAM-LICENSE](../run/server/content/UPSTREAM-LICENSE)；第三方图片版权仍归其原作者。兼容封面和私有目录的说明见[内容集说明](../run/server/content/README.md)。静态生成和部署见[静态首页说明](../docs/static-home.md)。
