//
// Created by TX on 2026/6/25.
//

#ifndef SHIRONE_QT_DEFS_H
#define SHIRONE_QT_DEFS_H

#include <QObject>
#include <QFont>
#include <QColor>
#include <QPointF>
#include <QVariantMap>
#include <array>

enum class Theme
{
    Light, // 浅色主题
    Dark   // 深色主题
};

enum class ColorGroups
{
    Default, // 默认配色方案：采用 Shirone 配置的默认色相
    Custom   // 自定义配色方案：由用户指定色相（0~359°），亮度和饱和度保持默认
};

// ColorProfile.json 中注册的 Material 颜色角色与应用配色别名
namespace ColorRoles
{
    Q_NAMESPACE

    enum class ColorRole
    {
        Primary,                 // 主色
        OnPrimary,               // 主色上的文字和图标
        PrimaryContainer,        // 主色容器背景
        OnPrimaryContainer,      // 主色容器前景
        InversePrimary,          // 反色表面上的主色
        PrimaryFixed,            // 跨主题固定主色
        PrimaryFixedDim,         // 较暗的固定主色
        OnPrimaryFixed,          // 固定主色前景
        OnPrimaryFixedVariant,   // 固定主色次要前景
        Secondary,               // 辅助色
        OnSecondary,             // 辅助色前景
        SecondaryContainer,      // 辅助色容器背景
        OnSecondaryContainer,    // 辅助色容器前景
        SecondaryFixed,          // 跨主题固定辅助色
        SecondaryFixedDim,       // 较暗的固定辅助色
        OnSecondaryFixed,        // 固定辅助色前景
        OnSecondaryFixedVariant, // 固定辅助色次要前景
        Tertiary,                // 第三强调色
        OnTertiary,              // 第三强调色前景
        TertiaryContainer,       // 第三强调色容器背景
        OnTertiaryContainer,     // 第三强调色容器前景
        TertiaryFixed,           // 跨主题固定第三强调色
        TertiaryFixedDim,        // 较暗的固定第三强调色
        OnTertiaryFixed,         // 固定第三强调色前景
        OnTertiaryFixedVariant,  // 固定第三强调色次要前景
        Error,                   // 错误提示色
        OnError,                 // 错误提示前景
        ErrorContainer,          // 错误提示容器背景
        OnErrorContainer,        // 错误提示容器前景
        Surface,                 // 基础表面背景
        SurfaceDim,              // 较暗表面背景
        SurfaceBright,           // 较亮表面背景
        SurfaceContainerLowest,  // 最低层容器背景
        SurfaceContainerLow,     // 低层容器背景
        SurfaceContainer,        // 普通容器背景
        SurfaceContainerHigh,    // 高层容器背景
        SurfaceContainerHighest, // 最高层容器背景
        OnSurface,               // 表面主要前景
        SurfaceVariant,          // 变体表面背景
        OnSurfaceVariant,        // 表面次要前景
        Outline,                 // 轮廓线
        OutlineVariant,          // 弱化轮廓线
        InverseSurface,          // 反色表面背景
        InverseOnSurface,        // 反色表面前景
        Shadow,                  // 投影颜色
        Scrim,                   // 遮罩颜色
        SurfaceTint,             // 表面着色基色
        PrimaryDim,              // 暗主色
        SecondaryDim,            // 暗辅助色
        TertiaryDim,             // 暗第三强调色
        ErrorDim,                // 暗错误提示色
        PageBg,                  // 页面底色
        CardBg,                  // 卡片底色
        FloatPanelBg,            // 浮层面板背景
        DeepText,                // 深色文本
        TitleActive,             // 激活标题
        BtnContent,              // 按钮文字和图标
        BtnRegularBg,            // 常规按钮背景
        BtnRegularBgHover,       // 常规按钮悬停背景
        BtnRegularBgActive,      // 常规按钮按下背景
        BtnPlainBgHover,         // 朴素按钮悬停背景
        BtnPlainBgActive,        // 朴素按钮按下背景
        BtnCardBgHover,          // 卡片按钮悬停背景
        BtnCardBgActive,         // 卡片按钮按下背景
        LineDivider,             // 分隔线
        LineColor,               // 普通线条
        ContentMeta,             // 内容元信息
        SelectionBg,             // 选区背景
        LinkUnderline,           // 链接下划线
        CardBgTransparent,       // 半透明卡片背景
        ScrollbarBg,             // 滚动条背景
        BannerText,              // 横幅文字
        BannerShadow,            // 横幅文字阴影
        ProseBody,               // Markdown 正文与未显式设色的 MDX 文字
        ProseHeading,            // 标题、强调文字及行内代码
        ProseMarker,             // 无序列表标记

        ProsePreBackground,      // 正文预格式文本背景
        ProsePreText,            // 正文预格式文本前景

        Last // 颜色角色遍历边界
    };

    Q_ENUM_NS(ColorRole)
} // namespace ColorRoles

using ColorRoles::ColorRole;

// 手动维护运行时配置清单，成员名对应 www/config/ 下的 JSON 文件名。
namespace ResourcePath::Server
{
    Q_NAMESPACE

    enum class ConfigId
    {
        about,        // 关于页正文
        albums,       // 相册索引和筛选标签
        announcement, // 公告内容
        anime,        // 番剧收藏和筛选状态
        archive,      // 归档分组索引
        banner,       // 横幅配置
        calendar,     // 日历数据
        categories,   // 分类列表
        compass,      // 站点罗盘分组和外链
        devices,      // 我的设备
        display,      // 本次浏览的显示默认值
        fonts,        // 字体配置
        footer,       // 页脚信息
        friends,      // 友链名片和筛选标签
        games,        // 游戏
        home_text,    // 首页文案
        moments,      // 动态流与筛选标签
        music,        // 音乐配置
        post_list,    // 文章展示选项
        posts,        // 文章列表
        profile,      // 个人资料
        projects,     // 项目
        series,       // 系列列表
        sidebar,      // 侧栏布局
        skills,       // 技能
        stats,        // 站点统计
        tags,         // 标签列表
        timeline,     // 时间线
        top_bar,      // 顶部导航
    };

    Q_ENUM_NS(ConfigId)
} // namespace ResourcePath::Server

#ifdef Q_OS_WIN
/**
 * 系统主题色及其衍生色，命名采用与 WinRT 一致的方式
 * 值从小到大的顺序对应颜色由浅到深
 * ！不要修改顺序，sysAccentColors 实现函数依赖此顺序
 */
enum class SysAccentPalette
{
    AccentLight3, // 最浅的主题色  场景：1、深色模式下鼠标悬浮在控件（如右下角面板打开后的WiFi按钮）上时使用的颜色
                  // 2、深色模式下系统超链接标签文字颜色
    AccentLight2, // 较浅的主题色
                  // 场景：1、深色模式下系统控件的默认颜色（如系统设置界面侧边栏指示器的颜色、单选框内部背景色）2、浅色模式下系统超链接标签文字颜色
    AccentLight1, // 浅色主题色
    Accent,       // 个性化设置中实际设置显示的颜色
    AccentDark1,  // 深色主题色   场景：1、浅色模式下系统控件的默认颜色
    AccentDark2,  // 较深的主题色  场景：1、系统底部任务栏颜色（需要开启深色模式以及"在开始和任务栏显示重点颜色"）
                  //              2、浅色模式下鼠标悬浮在控件（如右下角面板打开后的WiFi按钮）上时使用的颜色
                  //              3、浅色模式下用于突出重要内容的超链接标签颜色（如任务管理器设置中相关超链接标签）
    AccentDark3,  // 最深的主题色
                 // 场景：深色模式下系统列表控件选中时的颜色（如任务管理器中内存或cpu消耗占比较高的单元格颜色与之非常接近）
};
#endif

namespace ImageScaler
{
    enum class Fit
    {
        Cover,  // 等比填满并裁剪超出部分
        Contain // 等比缩放以完整显示图片
    };
} // namespace ImageScaler

namespace ResourcePath
{
    namespace Local
    {
        // 内置动态 SVG 波浪（原始 CSS 提取版用于兼容性测试）。
        inline constexpr auto BannerWave = ":/waves/shirone.svg";                // 常规横幅波浪
        inline constexpr auto BannerWaveCompact = ":/waves/shirone-compact.svg"; // 紧凑横幅波浪
        inline constexpr auto BannerWaveCss = ":/waves/shirone-css.svg";         // 兼容性测试用波浪

        inline constexpr auto Texture = ":/textures/%1.svg"; // 全页背景纹理蒙版

        // 调色板 JSON 配置
        inline constexpr auto ColorProfile = ":/Profiles/Palette/ColorProfile.json"; // 颜色角色配置
    } // namespace Local
} // namespace ResourcePath

enum class InitializationState
{
    Idle,           // 尚未开始初始化
    LoadingConfigs, // 正在加载和解析配置
    LoadingFonts,   // 正在加载和注册字体
    Ready,          // 应用资源已就绪
    Failed          // 初始化失败，可重新加载
};

namespace ResourceDefaults
{
    inline constexpr int TimeoutMs = 10000;                      // 资源请求超时（毫秒）
    inline constexpr double MusicVolume = 0.7;                   // 默认播放音量（0～1）
    inline constexpr auto PreviewUrl = "http://localhost:8000/"; // 本地预览服务地址
} // namespace ResourceDefaults

namespace ImageDefaults
{
    inline constexpr QPointF Center{0.5, 0.5};              // 归一化图像中心
    inline constexpr int BlurRadius = 30;                   // 模糊半径
    inline constexpr double NoiseRatio = 0.3;               // 噪点比例
    inline constexpr qsizetype BytesPerPixel = 4;           // 每像素占用字节数
    inline constexpr QRgb NoiseWhite = qRgb(255, 255, 255); // 白色噪点色值
    inline constexpr QRgb NoiseBlack = qRgb(0, 0, 0);       // 黑色噪点色值
} // namespace ImageDefaults

namespace UiMetrics
{
    // 页面和共享布局，单位为 Qt 逻辑像素。控件专用值按控件分组，时间单位为毫秒。
    inline constexpr int PageWidth = 1536;   // 页面主体宽度
    inline constexpr int SidebarWidth = 280; // 侧栏宽度
    inline constexpr int Gap = 16;           // 页面区块间距

    // 控件枚举及图标映射
    enum class IconKind
    {
        Article,        // 文章
        Forum,          // 讨论
        Folder,         // 分类目录
        Tag,            // 标签
        Book,           // 书籍
        Stories,        // 故事
        Edit,           // 编辑
        Calendar,       // 日历
        CalendarMonth,  // 月历
        Update,         // 更新时间
        Chevron,        // 展开箭头
        ChevronLeft,    // 向左箭头
        Pin,            // 置顶
        Lock,           // 加锁
        Play,           // 播放
        Pause,          // 暂停
        Previous,       // 上一曲
        Next,           // 下一曲
        Repeat,         // 循环播放
        RepeatOne,      // 单曲循环
        Shuffle,        // 随机播放
        Playlist,       // 播放列表
        Volume,         // 音量
        Muted,          // 静音
        Close,          // 关闭
        Outward,        // 外部链接
        Home,           // 首页
        XTwitter,       // X平台
        Steam,          // Steam平台
        GitHub,         // GitHub平台
        HomeOutline,    // 主页
        Archive,        // 归档
        Friends,        // 友链
        Moments,        // 动态
        Anime,          // 番剧
        Compass,        // 站点罗盘
        Albums,         // 相册
        Timeline,       // 时间线
        Projects,       // 项目
        Devices,        // 我的设备
        Games,          // 游戏
        Skills,         // 技能
        About,          // 关于
        Apps,           // 更多
        Menu,           // 菜单
        ArrowDown,      // 下拉
        Search,         // 搜索
        PaletteOutline, // 显示设置
        Sun,            // 浅色
        Moon,           // 深色
        AutoTheme,      // 跟随系统
        Block,
        GridView,
        Waves,
        Geometric,
        Flower,
        MotionOff,
        Check,
        Reset,
        Notes,
        Schedule,
        Link,
        EditCalendar,
        Copy,
        Toc,
        More,
        ZoomIn,
        ZoomOut,
        FitScreen,
        Fullscreen,
        FullscreenExit,
        RotateLeft,
        RotateRight,
        FlipX,
        FlipY,
        Restart,
        ActualSize,
        Style,
        Contrast,
        Wallpaper,
        Texture,
        OpenInFull,
        InvertColors,
        ViewAgenda,
        PreviewStarlight,
        PreviewCyberDots,
        PreviewSakura,
        AddressCard,
        ArrowBack,
        SearchOff,
        SearchRounded,
        ArchiveChevron,
        RepoStar,
        RepoFork,
        FileTree,
        CodeTree,
        TreeFolder,
        TreeFile,
        DataObject,
        MarkdownFile,
        Npm,
        Git,
        Docker,
        TypeScript,
        JavaScript,
        Svelte,
        Astro,
        Vue,
        Css,
        Stylus,
        Html5,
        Python,
        Go,
        Rust,
        Bash,
        Yaml,
        Svg,
        RepoLicense,
        ShareOutline,
        Share,
        ShareImage,
        Hub,
        ExploreOutline,
        History,
        Download,
        Refresh,
        CreativeCommons,
        Location,
        CodeBlocks,
        DesktopWindows,
        Excited,
        Star,
        Bookmark,
        ViewList,
        TvOff,
        MenuBook,
        BuildOutline,
        Android,
        CheckCircle,
        Construction,
        Dns,
        Domain,
        EditNote,
        EventBusy,
        Extension,
        Favorite,
        Flag,
        Headphones,
        Hourglass,
        Inventory,
        Keyboard,
        LaptopMac,
        OpenInNew,
        PaletteRounded,
        PhoneIphone,
        PlayCircle,
        RocketLaunch,
        School,
        Shield,
        Swords,
        TabletMac,
        Terminal,
        Timer,
        Trophy,
        Web,
        Widgets,
        Work,
        LanguageC,
        Cpp,
        Kotlin,
        NodeJs,
        OpenJdk,
        Php,
        Playwright,
        PostgreSql,
        React,
        Ruby,
        Sass,
        Swift,
        TailwindCss,
        Count // 校验图标路径数量
    };

    enum class ButtonStyle
    {
        Plain, // 朴素按钮
        Filled // 填充背景按钮
    };

    enum class TypingState
    {
        Type,  // 逐字输入
        Pause, // 输入后停留
        Delete // 逐字删除
    };

    enum class PageButtonKind
    {
        Previous, // 上一页
        Next,     // 下一页
        Number,   // 指定页码
        Jump      // 跳页入口
    };

    // 按 IconKind 枚举顺序索引图标资源路径
    inline constexpr std::array IconPaths = {
        "MaterialSymbols/article-outline-rounded",
        "MaterialSymbols/forum-outline-rounded",
        "MaterialSymbols/folder-outline-rounded",
        "MaterialSymbols/tag-rounded",
        "MaterialSymbols/book-2-outline-rounded",
        "MaterialSymbols/auto-stories-outline-rounded",
        "MaterialSymbols/edit-note-outline-rounded",
        "MaterialSymbols/calendar-today-outline-rounded",
        "MaterialSymbols/calendar-month-outline-rounded",
        "MaterialSymbols/update-rounded",
        "MaterialSymbols/chevron-right-rounded",
        "MaterialSymbols/chevron-left-rounded",
        "MaterialSymbols/keep-rounded",
        "MaterialSymbols/lock-rounded",
        "MaterialSymbols/play-arrow-rounded",
        "MaterialSymbols/pause-rounded",
        "MaterialSymbols/skip-previous-rounded",
        "MaterialSymbols/skip-next-rounded",
        "MaterialSymbols/repeat-rounded",
        "MaterialSymbols/repeat-one-rounded",
        "MaterialSymbols/shuffle-rounded",
        "MaterialSymbols/queue-music-rounded",
        "MaterialSymbols/volume-up-rounded",
        "MaterialSymbols/volume-off-rounded",
        "MaterialSymbols/close-rounded",
        "MaterialSymbols/arrow-outward-rounded",
        "MaterialSymbols/home",
        "FontAwesomeBrands/x-twitter",
        "FontAwesomeBrands/steam",
        "FontAwesomeBrands/github",
        "MaterialSymbols/home-outline-rounded",
        "MaterialSymbols/archive-outline-rounded",
        "MaterialSymbols/handshake-outline-rounded",
        "MaterialSymbols/auto-awesome-outline-rounded",
        "MaterialSymbols/live-tv-outline-rounded",
        "MaterialSymbols/explore-rounded",
        "MaterialSymbols/photo-library-outline-rounded",
        "MaterialSymbols/timeline-rounded",
        "MaterialSymbols/deployed-code-outline-rounded",
        "MaterialSymbols/devices-rounded",
        "MaterialSymbols/sports-esports-outline-rounded",
        "MaterialSymbols/workspaces-outline-rounded",
        "MaterialSymbols/info-outline-rounded",
        "MaterialSymbols/apps-rounded",
        "MaterialSymbols/menu-rounded",
        "MaterialSymbols/keyboard-arrow-down-rounded",
        "MaterialSymbols/search",
        "MaterialSymbols/palette-outline",
        "MaterialSymbols/wb-sunny-outline-rounded",
        "MaterialSymbols/dark-mode-outline-rounded",
        "MaterialSymbols/radio-button-partial-outline",
        "MaterialSymbols/block-rounded",
        "MaterialSymbols/grid-view-rounded",
        "MaterialSymbols/waves-rounded",
        "MaterialSymbols/category-outline-rounded",
        "MaterialSymbols/local-florist-outline-rounded",
        "MaterialSymbols/motion-photos-off",
        "MaterialSymbols/check-rounded",
        "FontAwesomeSolid/arrow-rotate-left",
        "MaterialSymbols/notes-rounded",
        "MaterialSymbols/schedule-outline-rounded",
        "MaterialSymbols/link-rounded",
        "MaterialSymbols/edit-calendar-outline-rounded",
        "MaterialSymbols/content-copy-rounded",
        "MaterialSymbols/format-list-bulleted-rounded",
        "MaterialSymbols/more-horiz",
        "MaterialSymbols/zoom-in-rounded",
        "MaterialSymbols/zoom-out-rounded",
        "MaterialSymbols/fit-screen-rounded",
        "MaterialSymbols/fullscreen-rounded",
        "MaterialSymbols/fullscreen-exit-rounded",
        "MaterialSymbols/rotate-left-rounded",
        "MaterialSymbols/rotate-right-rounded",
        "MaterialSymbols/flip-rounded",
        "MaterialSymbols/flip-vertical-rounded",
        "MaterialSymbols/restart-alt-rounded",
        "MaterialSymbols/1x-mobiledata-rounded",
        "MaterialSymbols/style-rounded",
        "MaterialSymbols/contrast",
        "MaterialSymbols/wallpaper-rounded",
        "MaterialSymbols/texture",
        "MaterialSymbols/open-in-full-rounded",
        "MaterialSymbols/invert-colors",
        "MaterialSymbols/view-agenda-outline-rounded",
        "TexturePreview/starlight",
        "TexturePreview/cyber-dots",
        "TexturePreview/sakura",
        "FontAwesomeSolid/address-card",
        "MaterialSymbols/arrow-back",
        "MaterialSymbols/search-off-rounded",
        "MaterialSymbols/search-rounded",
        "MaterialSymbols/keyboard-arrow-down",
        "Octicons/star",
        "Octicons/repo-forked",
        "MaterialSymbols/account-tree-outline-rounded",
        "MaterialSymbols/code-rounded",
        "MaterialSymbols/folder-rounded",
        "MaterialSymbols/draft-outline-rounded",
        "MaterialSymbols/data-object-rounded",
        "MaterialSymbols/markdown-outline-rounded",
        "SimpleIcons/npm",
        "SimpleIcons/git",
        "SimpleIcons/docker",
        "SimpleIcons/typescript",
        "SimpleIcons/javascript",
        "SimpleIcons/svelte",
        "SimpleIcons/astro",
        "SimpleIcons/vuedotjs",
        "SimpleIcons/css",
        "SimpleIcons/stylus",
        "SimpleIcons/html5",
        "SimpleIcons/python",
        "SimpleIcons/go",
        "SimpleIcons/rust",
        "SimpleIcons/gnubash",
        "SimpleIcons/yaml",
        "SimpleIcons/svg",
        "Octicons/law",
        "MaterialSymbols/share-outline-rounded",
        "MaterialSymbols/share-rounded",
        "MaterialSymbols/image-outline-rounded",
        "MaterialSymbols/hub-outline-rounded",
        "MaterialSymbols/explore-outline-rounded",
        "MaterialSymbols/history-rounded",
        "MaterialSymbols/download-rounded",
        "MaterialSymbols/refresh-rounded",
        "FontAwesomeBrands/creative-commons",
        "MaterialSymbols/location-on-outline-rounded",
        "MaterialSymbols/code-blocks-outline-rounded",
        "MaterialSymbols/desktop-windows-outline-rounded",
        "MaterialSymbols/sentiment-excited-outline-rounded",
        "MaterialSymbols/star-rounded",
        "MaterialSymbols/bookmark-outline-rounded",
        "MaterialSymbols/view-list-rounded",
        "MaterialSymbols/tv-off-outline-rounded",
        "MaterialSymbols/menu-book-rounded",
        "MaterialSymbols/build-outline-rounded",
        "MaterialSymbols/android-rounded",
        "MaterialSymbols/check-circle-outline-rounded",
        "MaterialSymbols/construction-rounded",
        "MaterialSymbols/dns-rounded",
        "MaterialSymbols/domain-rounded",
        "MaterialSymbols/edit-note-rounded",
        "MaterialSymbols/event-busy-outline-rounded",
        "MaterialSymbols/extension-outline-rounded",
        "MaterialSymbols/favorite-rounded",
        "MaterialSymbols/flag-rounded",
        "MaterialSymbols/headphones-rounded",
        "MaterialSymbols/hourglass-empty-rounded",
        "MaterialSymbols/inventory-2-outline-rounded",
        "MaterialSymbols/keyboard-outline-rounded",
        "MaterialSymbols/laptop-mac-rounded",
        "MaterialSymbols/open-in-new-rounded",
        "MaterialSymbols/palette-outline-rounded",
        "MaterialSymbols/phone-iphone",
        "MaterialSymbols/play-circle-outline-rounded",
        "MaterialSymbols/rocket-launch-rounded",
        "MaterialSymbols/school-rounded",
        "MaterialSymbols/shield-outline-rounded",
        "MaterialSymbols/swords-outline-rounded",
        "MaterialSymbols/tablet-mac-rounded",
        "MaterialSymbols/terminal-rounded",
        "MaterialSymbols/timer-outline-rounded",
        "MaterialSymbols/trophy-outline-rounded",
        "MaterialSymbols/web-rounded",
        "MaterialSymbols/widgets-rounded",
        "MaterialSymbols/work-rounded",
        "SimpleIcons/c",
        "SimpleIcons/cplusplus",
        "SimpleIcons/kotlin",
        "SimpleIcons/nodedotjs",
        "SimpleIcons/openjdk",
        "SimpleIcons/php",
        "SimpleIcons/playwright",
        "SimpleIcons/postgresql",
        "SimpleIcons/react",
        "SimpleIcons/ruby",
        "SimpleIcons/sass",
        "SimpleIcons/swift",
        "SimpleIcons/tailwindcss",
    };
    static_assert(IconPaths.size() == static_cast<int>(IconKind::Count));

    // 视口断点以窗口逻辑宽度判断，分页单独使用控件宽度。
    namespace Viewport
    {
        inline constexpr int Small = 480;         // 小屏断点
        inline constexpr int Medium = 768;        // 中屏断点
        inline constexpr int Large = 1024;        // 大屏断点
        inline constexpr int ExtraLarge = 1280;   // 超大屏断点
        inline constexpr int AlbumColumns = 1200; // 相册切为三列
        inline constexpr int AnimeListColumns = 1408; // 番剧横排卡片切为双列
        inline constexpr int CompactRem = 14;     // 紧凑布局每rem像素数
        inline constexpr int NormalRem = 16;      // 常规布局每rem像素数
        inline constexpr int CompactMargin = 7;   // 紧凑页面外边距
        inline constexpr int Margin = 16;         // 常规页面外边距
        inline constexpr int InitialWidth = 640;  // 初始视口宽度
        inline constexpr int InitialHeight = 480; // 初始视口高度
    } // namespace Viewport

    namespace Article
    {
        inline constexpr qreal PaddingRem = 2.25;
        inline constexpr qreal CompactPaddingRem = 1.5;
        inline constexpr qreal TitleRem = 2.25;
        inline constexpr qreal CompactTitleRem = 1.875;
        inline constexpr qreal TitleLineRem = 2.75;
        inline constexpr qreal CompactTitleLineRem = 2.25;
        inline constexpr int ReadingWordsPerMinute = 200;
        inline constexpr int TocRow = 40;
        inline constexpr int TocGap = 4;
        inline constexpr int TocReservedHeight = 15 * Viewport::NormalRem; // 目录上、下预留空间
        inline constexpr int TocDepth = 2;
        inline constexpr int TocIndent[] = {0, 12, 16, 24, 36, 48, 48};
        inline constexpr int TocMark = 24;
        inline constexpr int TocDot = 6;
        inline constexpr int TocActiveDot = 8;
        inline constexpr int TocFont = 14;
        inline constexpr int TocNumberFont = 11;
        inline constexpr int TocLine = 20;
        inline constexpr int TocPadding = 4;
        inline constexpr int TocPopupRadius = 28;
        inline constexpr int TocHeaderPadding = 12;
        inline constexpr int TocPopupWidthRem = 20;
        inline constexpr int ReadingWidthRem = 48;
        inline constexpr int WideReadingWidthRem = 64;
        inline constexpr int ReadingBottomRem = 6;
        inline constexpr int ReadingInset = 16;
        inline constexpr int ControlPadding = 8;
        inline constexpr int ControlSize = 48;
        inline constexpr int ControlGap = 4;
        inline constexpr int TocPopupHeightRem = 28;
        inline constexpr qreal TocPopupRatio = .65;
    }

    namespace Font
    {
        inline constexpr int DefaultSize = 16;                         // 默认字号
        inline constexpr QFont::Weight DefaultWeight = QFont::Normal;  // 默认字重
        inline constexpr qreal PointsPerInch = 72.0;                   // 每英寸的排版点数，用于字号换算
        inline const QString RegularStyle = QStringLiteral("Regular"); // 常规字形名称
    } // namespace Font

    namespace ThemeColors
    {
        inline constexpr int HueCount = 360;   // 色相循环范围（度）
        inline constexpr int DefaultHue = 315; // 默认主题色相（度）
    } // namespace ThemeColors

    // 以下各组按使用方独立维护。相同数值不代表需要联动。
    namespace TopBar
    {
        // 参考布局中的 rem 随根字号变化，滚动阈值则始终使用逻辑像素。
        inline constexpr int HeightRem = 4;
        inline constexpr int BannerInset = 64;
        inline constexpr int ScrolledOffset = 16;
        inline constexpr qreal CompactPaddingRem = .75;
        inline constexpr qreal PaddingRem = 1.25;
        inline constexpr qreal ButtonRem = 2.5;
        inline constexpr qreal GapRem = .25;
        inline constexpr qreal BrandFontRem = 1.125;
        inline constexpr qreal LabelRem = .875;
        inline constexpr qreal ActionIconRem = 1.25;
        inline constexpr qreal LinkIconRem = 1.1;
        inline constexpr qreal LinkPaddingRem = .75;
        inline constexpr qreal MarkHeightRem = 1.25;
        inline constexpr qreal MarkHoverRem = 1.75;
        inline constexpr qreal ActiveBannerOpacity = .22;
        inline constexpr qreal BannerVariantOpacity = .9;
        inline constexpr qreal HoverOpacity = .08;
        inline constexpr qreal PressedOpacity = .12;
        inline constexpr QFont::Weight NavWeight = QFont::Bold;     // 站名
        inline constexpr QFont::Weight LabelWeight = QFont::Medium; // 菜单 label-large
        inline constexpr QFont::Weight BodyWeight = QFont::Normal;  // 抽屉子项与输入框
        inline constexpr int ThemeMinWidthRem = 7;
        inline constexpr qreal ThemeMaxWidthRem = 17.5;
        inline constexpr int ThemePaddingX = 4;
        inline constexpr int ThemePaddingY = 8;
        inline constexpr int ThemeRowRem = 3;
        inline constexpr int MenuMinWidthRem = 12;
        inline constexpr int MenuPadding = 8;
        inline constexpr qreal MenuRowRem = 2.75;
        inline constexpr qreal MenuItemPaddingRem = 1;
        inline constexpr int MenuShadowOffset = 2;
        inline constexpr int MenuShadowBlur = 6;
        inline constexpr qreal MenuShadowOpacity = .12;
        inline constexpr int TransitionMs = 250; // M3 medium
        inline constexpr int ShortMs = 150;      // M3 short
        inline constexpr qreal ThemeClosedScale = .8;
        inline constexpr qreal PanelOffsetRem = .25;
        // CSS cubic-bezier 的两个控制点，起点和终点分别为 (0,0)、(1,1)。
        inline constexpr std::array<QPointF, 2> Standard = {QPointF(.2, 0), QPointF(0, 1)};
        inline constexpr std::array<QPointF, 2> Decelerate = {QPointF(.05, .7), QPointF(.1, 1)};
        inline constexpr std::array<QPointF, 2> Accelerate = {QPointF(.3, 0), QPointF(.8, .15)};
        inline constexpr std::array<QPointF, 2> Ease = {QPointF(.25, .1), QPointF(.25, 1)};
        inline constexpr int CloseDelayMs = 160;
        inline constexpr int SettingsWidthRem = 20;
        inline constexpr int MenuRadius = 24;
        inline constexpr int MenuFocus = 2;
        inline constexpr int SearchDelayMs = 200;
        inline constexpr int SearchWidthRem = 12;
        inline constexpr int ResultsWidthRem = 30;
        inline constexpr int ResultsHeightRem = 36;
        inline constexpr int ResultsTopRem = 5;
        inline constexpr int SearchInset = 12;
        inline constexpr int SearchPad = 8;
        inline constexpr int ResultInset = 16;
        inline constexpr int ResultGap = 4;
        inline constexpr int ResultCountHeight = 32;
        inline constexpr int ResultHeight = 76;
        inline constexpr int ResultRadius = 16;
        inline constexpr int SearchIdleHeight = 172;
        inline constexpr qreal MobileFieldRem = 3.5;
        inline constexpr int MobileAction = 48;
        inline constexpr int DrawerWidth = 360;
        inline constexpr int DrawerEdge = 56;
        inline constexpr int DrawerInset = 16;
        inline constexpr int DrawerTop = 24;
        inline constexpr int DrawerSpace = 12;
        inline constexpr int DrawerGap = 8;
        inline constexpr int SocialGap = 4;
        inline constexpr int Portrait = 104;
        inline constexpr int PortraitRing = 4;
        inline constexpr int DrawerName = 22;
        inline constexpr int DrawerRadius = 28;
        inline constexpr qreal IllustrationRatio = .28;
        inline constexpr int GroupInset = 8;
        inline constexpr int DrawerIcon = 24;
        inline constexpr int ChildIcon = 20;
        inline constexpr int DrawerFont = 16;
        inline constexpr int ChildFont = 14;
        inline constexpr int PressRadius = 12;
        inline constexpr int DrawerRow = 56;
        inline constexpr int ChildRow = 48;
        inline constexpr qreal ScrimOpacity = .32;
        inline constexpr int Divider = 1;
    } // namespace TopBar

    // FooterBar.astro 的间距以根字号为基准，分隔线和纹理使用逻辑像素。
    namespace Footer
    {
        inline constexpr qreal DividerTopRem = 2.5;
        inline constexpr qreal DividerInsetRem = 2;
        inline constexpr int DividerWidth = 1;
        inline constexpr qreal PaddingRem = 1.5;
        inline constexpr qreal BottomRem = 3;
        inline constexpr qreal RowGapRem = .375;
        inline constexpr qreal SeparatorGapRem = .5;
        inline constexpr qreal FontRem = .75;
        inline constexpr qreal LineHeight = 1.7;
        inline constexpr QFont::Weight TextWeight = QFont::Normal;
        inline constexpr QFont::Weight LinkWeight = QFont::Medium;
        inline constexpr qreal HoverOpacity = .8;
    } // namespace Footer

    namespace Motion
    {
        inline constexpr int ShortMs = 150;
        inline constexpr int MediumMs = 250;
        inline constexpr std::array<QPointF, 2> Emphasized = {QPointF(.2, 0), QPointF(0, 1)};
        inline constexpr std::array<QPointF, 2> Decelerate = {QPointF(.05, .7), QPointF(.1, 1)};
    }

    namespace Display
    {
        inline constexpr qreal TextureOpacity = .12;
        inline constexpr qreal SolidTopRem = 5.5;
        inline constexpr int GridMinWidth = 384; // regular 24rem
        inline constexpr int GridRowUnit = 8;
        inline constexpr qreal TextureScaleMin = .5;
        inline constexpr qreal TextureScaleMax = 8.;
        inline constexpr int SheetBreakpoint = 640;
        inline constexpr qreal SheetHeight = .85;
        inline constexpr int SectionInset = 16;
        inline constexpr int SectionRadius = 16;
        inline constexpr int SectionGap = 2;
        inline constexpr int OptionGap = 8;
        inline constexpr int LabelHeight = 20;
        inline constexpr int HeadingHeight = 40;
        inline constexpr int TrackHeight = 28;
        inline constexpr int SegmentHeight = 48;
        inline constexpr int StyleHeight = 70;
        inline constexpr int TextureHeight = 84;
        inline constexpr int SwitchHeight = 32;
        inline constexpr int SwitchWidth = 52;
        inline constexpr int LayoutDurationMs = 400;
        inline constexpr auto LayoutEasing = Motion::Emphasized;
        inline constexpr int StarlightMs = 16000;
        inline constexpr int SakuraMs = 28000;
        inline constexpr QPointF StarlightTravel{14, -18};
        inline constexpr int TextureFps = 30;
        inline constexpr qreal TextureMinStep = 1. / 16; // 物理像素
        inline constexpr int TitleFont = 16;
        inline constexpr int LabelFont = 14;
        inline constexpr int OptionFont = 11;
        inline constexpr int SymbolSize = 20;
        // 显示面板以 NormalRem 为基准，触控标题栏保留最小高度。
        inline constexpr int PanelInset = 12;
        inline constexpr int PanelGap = 8;
        inline constexpr int PanelTop = TopBar::HeightRem * Viewport::NormalRem + PanelGap;
        inline constexpr int SheetHeading = 48;
        inline constexpr int SheetTitleFont = 22;
        inline constexpr int SheetHandleWidth = 32;
        inline constexpr int SheetHandleHeight = 4;
        inline constexpr qreal HandleOpacity = .4;
        inline constexpr qreal ShadowOpacity = .2;
        inline constexpr int LargeRadius = 28;
        inline constexpr int InnerRadius = 4;
        inline constexpr int LabelGap = 12;
        inline constexpr int TabGap = 4;
        inline constexpr int TabHeight = 32;
        inline constexpr int TabRadius = 12;
        inline constexpr int FooterTop = 20;
        inline constexpr int FooterBottom = 24;
        inline constexpr int DialogWidth = 360;
        inline constexpr int DialogHeight = 208;
        inline constexpr int DialogInset = 24;
        inline constexpr int DialogTitleFont = 24;
        inline constexpr int DialogTextTop = 74;
        inline constexpr int ActionWidth = 68;
        inline constexpr int ActionHeight = 44;
        inline constexpr int ActionBottom = 20;
        inline constexpr int ActionArea = ActionHeight + ActionBottom;

        // 滑块的绘制坐标随控件高度等比缩放。
        inline constexpr int ScaleUnits = 10;
        inline constexpr int MinOpacityPercent = 5;
        inline constexpr int MaxOpacityPercent = 25;
        inline constexpr qreal RailHeight = 16;
        inline constexpr qreal RailRadius = RailHeight / 2;
        inline constexpr qreal RailInnerRadius = 2;
        inline constexpr qreal ThumbRadius = 2;
        inline constexpr qreal ActiveThumbRadius = 1;
        inline constexpr qreal ThumbGap = 6;
        inline constexpr qreal StopRadius = 2;

        // 选项、开关与预览。
        inline constexpr int Columns = 3;
        inline constexpr int CellRadius = 16;
        inline constexpr int PressedRadius = 8;
        inline constexpr int SegmentRadius = 8;
        inline constexpr int SegmentPressedRadius = 4;
        inline constexpr int LabelInset = 2;
        inline constexpr int SwitchStroke = 2;
        inline constexpr int SwitchKnobRadius = 12;
        inline constexpr int CheckIcon = 16;
        inline constexpr int ResetIcon = 18;
        inline constexpr int ActionIcon = 24;
        inline constexpr int CheckGap = 4;
        inline constexpr qreal HoverOpacity = .08;
        inline constexpr qreal PressedOpacity = .12;
        inline constexpr qreal DisabledFill = .1;
        inline constexpr qreal DisabledInk = .38;
        inline constexpr int StylePreviewWidth = 44;
        inline constexpr int StylePreviewHeight = 22;
        inline constexpr int StylePreviewTop = 12;
        inline constexpr int TexturePreviewHeight = 44;
        inline constexpr int TexturePreviewInset = 4;
        inline constexpr int TexturePreviewRadius = 12;
        inline constexpr int TextureArtWidth = 130;
        inline constexpr int TextureArtHeight = 56;
        inline constexpr int TextureTileSize = 64;
        inline constexpr int WaveTileHeight = 13;
        inline constexpr qreal PreviewOpacity = .85;
        inline constexpr int PreviewLabelHeight = 16;
        inline constexpr int TextureLabelFont = 12;

        // variables.styl 的 OKLCH(L, 0.10, h)，每 30 度取样并转换为 sRGB。
        inline constexpr std::array<QRgb, 13> LightTrack = {0xf3a3bb, 0xf7a597, 0xeeae7b, 0xd7bb70, 0xb5c87d,
                                                            0x8ed09c, 0x6dd3c0, 0x66cfe1, 0x80c7f8, 0xa4bbff,
                                                            0xc7aff5, 0xe3a6dd, 0xf3a3bb};
        inline constexpr std::array<QRgb, 13> DarkTrack = {0xd2849c, 0xd58679, 0xcc8f5c, 0xb79c51, 0x96a85e,
                                                           0x6fb07d, 0x4bb3a1, 0x43afc1, 0x60a7d6, 0x869bdd,
                                                           0xa890d4, 0xc287bc, 0xd2849c};
    } // namespace Display

    namespace PanelButton
    {
        inline constexpr int SwitchGap = 2;
        inline constexpr int SwitchHeight = 48;
        inline constexpr int IconWidth = 52;
        inline constexpr int IconHeight = 40;
        inline constexpr int IconSize = 22;
        inline constexpr int TextGap = 4;
        inline constexpr int Body = 14;
        inline constexpr int ItemRadius = 8;
        inline constexpr int PressRadius = 4;
        inline constexpr int Focus = 2;
        inline constexpr qreal Hover = .08;
        inline constexpr qreal Pressed = .12;
    }

    namespace Collection
    {
        inline constexpr int RevealStepMs = 45;
        inline constexpr int MaxRevealSteps = 7;
        inline constexpr int CompassGroupGap = 24;
        inline constexpr int CompassGap = 12;
        inline constexpr int CompassNarrowGap = 8;
    }

    namespace WavyProgress
    {
        inline constexpr int PeriodMs = 1000;
        inline constexpr qreal HalfWavelength = 20;
        inline constexpr qreal ControlHeight = 6;
        inline constexpr int TrackWidth = 4;
    }

    namespace Archive
    {
        inline constexpr int Small = 640; // 参考样式 bp-sm，与横幅 480px 断点独立
        inline constexpr int PanelX = 32;
        inline constexpr int PanelY = 24;
        inline constexpr int NarrowPadding = 16;
        inline constexpr int StackedWidth = 480;
        inline constexpr int PageTitle = 28;
        inline constexpr int PageTitleHeight = 34;
        inline constexpr int PageIcon = 32;
        inline constexpr int SubtitleGap = 6;
        inline constexpr int SubtitleHeight = 21;
        inline constexpr int HeaderGap = 24;
        inline constexpr int RowGap = 12;
        inline constexpr int Inset = 8;
        inline constexpr int GroupInset = 16;
        inline constexpr int RowPadding = 12;
        inline constexpr int TextGap = 4;
        inline constexpr int Title = 16;
        inline constexpr int TitleHeight = 24;
        inline constexpr int MetaHeight = 16;
        inline constexpr int RowMinimum = 48;
        inline constexpr int Outline = 1;
        inline constexpr int ChevronSize = 20;
        inline constexpr int ChevronBox = 32;
        inline constexpr int SectionGap = 16;
        inline constexpr int Radius = 16;
        inline constexpr int ItemRadius = 8;
        inline constexpr int CollapseMs = 240;
        inline constexpr qreal ChevronOpenAngle = 180.;
        inline constexpr int Heading = 22;
        inline constexpr int HeadingHeight = 28;
        inline constexpr int Body = 14;
        inline constexpr int Label = 12;
        inline constexpr int CrumbHeight = 44;
        inline constexpr int IndexHeight = 56;
        inline constexpr int IndexIcon = 20;
        inline constexpr int IndexBadge = 32;
        inline constexpr int RuleWidth = 2;
        inline constexpr qreal EmptyRem = 11;
    }

    namespace BackToTop
    {
        inline constexpr qreal Threshold = .35;
        inline constexpr int MobileAnchor = 80;
        inline constexpr int DirectionDistance = 8;
        inline constexpr int Right = 24;
        inline constexpr int Bottom = 32;
        inline constexpr qreal SizeRem = 3.5;
        inline constexpr qreal IconRem = 1.5;
        inline constexpr int Radius = 16;
        inline constexpr int Travel = 12;
        inline constexpr qreal InitialScale = .85;
        inline constexpr int FadeMs = 150;
        inline constexpr int MotionMs = 250;
        inline constexpr auto Easing = Motion::Decelerate;
        inline constexpr int ShadowBlur = 10;
        inline constexpr int ShadowOffset = 3;
        inline constexpr qreal ShadowOpacity = .22;
        inline constexpr qreal HoverOpacity = .08;
        inline constexpr qreal PressedOpacity = .12;
        inline constexpr int FocusWidth = 2;
    }

    namespace PageTransition
    {
        inline constexpr int FadeMs = 200;
        inline constexpr int RiseMs = 300;
        inline constexpr int StaggerMs = 50;
        inline constexpr int FooterDelayMs = 250;
        inline constexpr int FadeRem = 1;
        inline constexpr int RiseRem = 2;
        inline constexpr std::array<QPointF, 2> RiseEasing = {QPointF(.25, .1), QPointF(.25, 1)};
    }

    namespace Scrolling
    {
        inline constexpr int PageDurationMs = 380; // 翻页后滚回整页顶部的时长（毫秒）
        inline constexpr int IdleMs = 100;         // 连续位移停止后恢复装饰动效的等待时间（毫秒）
    } // namespace Scrolling

    namespace Sidebar
    {
        inline constexpr int StickyTop = 80;
        inline constexpr int Padding = 16;
        inline constexpr int Gap = 2;
        inline constexpr int HeaderGap = 8;
        inline constexpr int TitleFont = 16;
        inline constexpr int TitleHeight = 24;
        inline constexpr int AccentHeight = 16;
        inline constexpr int AccentWidth = 4;
        inline constexpr int AccentRadius = 2;
        inline constexpr QFont::Weight TitleWeight = QFont::DemiBold;
        inline constexpr int FooterTop = 4;
        inline constexpr int FooterHeight = 40;
        inline constexpr int FooterGap = 8;
        inline constexpr int FooterIcon = 18;
        inline constexpr int FooterFont = 14;
        inline constexpr int ItemFont = 14;
        inline constexpr int ItemFocusWidth = 2;
        inline constexpr qreal ItemPressed = .12;
        inline constexpr qreal ItemHover = .08;
        inline constexpr int RowHeight = 40;
        inline constexpr int RowRadius = 12;
        inline constexpr int RowInset = 8;
        inline constexpr int RowPadding = 4;
        inline constexpr int RowIcon = 20;
        inline constexpr int RowLines = 2;
        inline constexpr int LineHeight = 20;
        inline constexpr int BadgeFont = 12;
        inline constexpr int BadgeMinWidth = 32;
        inline constexpr int BadgeHeight = 28;
        inline constexpr int BadgeRadius = 8;
        inline constexpr int BadgePadding = 16;
        inline constexpr int CategoryLimit = 5;
        inline constexpr int TagLimit = 6;
        inline constexpr int WrapWidth = SidebarWidth - 2 * Padding;
    } // namespace Sidebar

    namespace TagChip
    {
        inline constexpr int Height = 32;
        inline constexpr int Inset = 12;
        inline constexpr int Padding = 4;
        inline constexpr int Font = 14;
        inline constexpr int Gap = 6;
        inline constexpr int TouchGap = 16;
        inline constexpr int IndexGap = 12;
        inline constexpr int IndexRowGap = 8;
        inline constexpr int BadgeMinWidth = 22;
        inline constexpr int BadgeHeight = 18;
        inline constexpr int BadgeFont = 11;
        inline constexpr int BadgePadding = 8;
    }

    namespace ProfileLinks
    {
        inline constexpr int Gap = 2;
        inline constexpr int TopGap = 16;
        inline constexpr int BottomGap = 4;
        inline constexpr int Size = 44;
        inline constexpr int Icon = 24;
        inline constexpr int Radius = 8;
        inline constexpr int PressRadius = 4;
        inline constexpr int LabelInset = 12;
        inline constexpr int LabelGap = 8;
        inline constexpr int LabelFont = 14;
    }

    namespace Profile
    {
        inline constexpr int BioFontSize = 14;                   // 简介字号
        inline constexpr int BioLineHeight = 21;                 // 简介行高
        inline constexpr int NameFont = 22;                      // 昵称字号
        inline constexpr int NameHeight = 28;                    // 昵称高度
        inline constexpr int TextInset = 8;                      // 文本内缩
        inline constexpr int AvatarGap = 16;                     // 头像后间距
        inline constexpr int NameGap = 6;                        // 昵称后间距
        inline constexpr int CompactTop = 16;                    // 紧凑布局顶部偏移
        inline constexpr int CompactAvatar = 176;                // 紧凑布局头像尺寸
        inline constexpr int Padding = 12;                       // 卡片内边距
        inline constexpr QFont::Weight NameWeight = QFont::Bold; // 昵称字重
    } // namespace Profile

    namespace Pagination
    {
        inline constexpr int PageSize = 8;                         // 每页文章数
        inline constexpr int DesktopMinWidth = 640;                // 启用桌面分页布局的最小宽度
        inline constexpr int TargetSize = 48;                      // 页码按钮点击区域尺寸
        inline constexpr int Radius = 8;                           // 连体按钮内圆角
        inline constexpr int PressedRadius = 4;                    // 按下态圆角
        inline constexpr int Gap = 2;                              // 连体按钮间隙
        inline constexpr int EllipsisWidth = 24;                   // 省略号占位宽度
        inline constexpr qreal FontRem = 0.875;                    // 页码字号（rem）
        inline constexpr qreal IconRem = 1.5;                      // 翻页图标尺寸（rem）
        inline constexpr int JumpWidthRem = 5;                     // 跳页输入框宽度（rem）
        inline constexpr int AdjacentPages = 2;                    // 当前页单侧相邻页数
        inline constexpr qreal DisabledOpacity = 0.38;             // 禁用态不透明度
        inline constexpr qreal PressedOpacity = 0.12;              // 按下层不透明度
        inline constexpr qreal HoverOpacity = 0.08;                // 悬停层不透明度
        inline constexpr int FocusWidth = 2;                       // 焦点框线宽
        inline constexpr int EditorPadding = 8;                    // 跳页输入框内边距
        inline constexpr QFont::Weight NumberWeight = QFont::Bold; // 页码字重
    } // namespace Pagination

    namespace Banner
    {
        inline constexpr int PanelOverlap = 16;                        // 内容面板与横幅重叠高度
        inline constexpr int CompactPanelOverlap = 7;                  // 紧凑布局面板重叠高度
        inline constexpr QFont::Weight TitleWeight = QFont::Bold;      // 主标题字重
        inline constexpr QFont::Weight SubtitleWeight = QFont::Normal; // 副标题字重
        inline constexpr qreal TitleLineHeight = 1.1;                  // 主标题行高倍数
        inline constexpr qreal SubtitleLineHeightRem = 2;              // 副标题行高（rem）
        inline constexpr qreal TextGapRem = 0.75;                      // 标题间距（rem）
        inline constexpr qreal PaddingHorizontalRem = 1.5;             // 水平内边距（rem）
        inline constexpr int PaddingTopRem = 4;                        // 顶部内边距（rem）
        inline constexpr int PaddingBottomRem = 2;                     // 底部内边距（rem）
        inline constexpr int ShadowOffsetY = 2;                        // 文字阴影垂直偏移
        inline constexpr int ShadowBlur = 12;                          // 文字阴影模糊半径
        inline constexpr int DefaultHeight = 240;                      // 默认横幅高度
        inline constexpr int SmallMin = 392;                           // 小屏最小高度
        inline constexpr int MediumMin = 438;                          // 中屏最小高度
        inline constexpr int LargeMin = 500;                           // 大屏最小高度
        inline constexpr qreal SmallRatio = 0.70;                      // 小屏横幅占视口高度比例
        inline constexpr qreal MediumRatio = 0.75;                     // 中屏横幅占视口高度比例
        inline constexpr qreal LargeRatio = 0.70;                      // 大屏横幅占视口高度比例
        inline constexpr qreal DesktopRatio = 0.65;                    // 桌面横幅占视口高度比例
        inline constexpr qreal SmallTitleRem = 2.75;                   // 小屏主标题字号（rem）
        inline constexpr qreal TitleRem = 5.0;                         // 常规主标题字号（rem）
        inline constexpr qreal SmallSubtitleRem = 1.125;               // 小屏副标题字号（rem）
        inline constexpr qreal SubtitleRem = 1.5;                      // 常规副标题字号（rem）

        // BannerStage 的文章信息仅在桌面断点展示，单位为桌面逻辑像素。
        namespace Context
        {
            inline constexpr int MaxWidth = 64 * Viewport::NormalRem;
            inline constexpr int DescriptionWidth = 48 * Viewport::NormalRem;
            inline constexpr int OuterInset = 24;
            inline constexpr int InnerInset = 32;
            inline constexpr int MinTitle = 36;
            inline constexpr int DividerGap = 20;
            inline constexpr int DividerWidth = 48;
            inline constexpr int DividerHeight = 1;
            inline constexpr qreal DividerOpacity = .72;
            inline constexpr int DescriptionGap = 16;
            inline constexpr qreal DescriptionLineHeight = 1.5;
            inline constexpr qreal DescriptionOpacity = .9;
            inline constexpr int DateGap = 12;
            inline constexpr int DateFont = 14;
            inline constexpr int DateIcon = 20;
            inline constexpr int IconGap = 8;
            inline constexpr qreal DateOpacity = .8;
        } // namespace Context

        // QML 的启动参数。计时器允许运行时覆盖，动效曲线和幅度只在创建时传入。
        inline QVariantMap initialProperties()
        {
            return {
                {QStringLiteral("intervalMs"), 6000},     // 自动轮播间隔（毫秒）
                {QStringLiteral("fadeDurationMs"), 1200}, // 淡入淡出时长（毫秒）
                {QStringLiteral("motionStyle"),
                 QVariantMap{
                     {QStringLiteral("minZoom"), 1.02},                                  // 最小缩放倍数
                     {QStringLiteral("maxZoom"), 1.10},                                  // 最大缩放倍数
                     {QStringLiteral("panZoom"), 1.06},                                  // 平移动画缩放倍数
                     {QStringLiteral("panDistance"), 0.03},                              // 平移距离比例
                     {QStringLiteral("fadeCurve"), QVariantList{0.2, 0, 0, 1, 1, 1}},    // 淡入淡出缓动曲线
                     {QStringLiteral("motionCurve"), QVariantList{0, 0, 0.58, 1, 1, 1}}, // 缩放和平移缓动曲线
                     {QStringLiteral("overlayOpacity"), 0.24},                           // 遮罩不透明度
                     {QStringLiteral("lightOverlayFactor"), 0.55},                       // 浅色主题遮罩不透明度系数
                 }},
            };
        }
    } // namespace Banner

    namespace Post
    {
        inline constexpr int PreferredWidth = 760;    // 卡片首选宽度
        inline constexpr int AccentRadius = 2;        // 标题色条圆角
        inline constexpr int BadgeRadius = 12;        // 徽标圆角
        inline constexpr int BadgeInset = 5;          // 徽标内缩
        inline constexpr int LockOffsetX = 10;        // 锁图标水平偏移
        inline constexpr int LockOffsetY = 6;         // 锁图标垂直偏移
        inline constexpr int LockSize = 16;           // 锁图标尺寸
        inline constexpr int LockInset = 3;           // 锁图标内缩
        inline constexpr int MetaFont = 14;           // 元信息字号
        inline constexpr int MetaBadge = 32;          // 元信息图标底框尺寸
        inline constexpr int MetaRadius = 8;          // 元信息底框圆角
        inline constexpr int MetaInset = 6;           // 元信息内缩
        inline constexpr int GridMetaBadge = 24;
        inline constexpr int GridMetaInset = 4;
        inline constexpr int MetaGap = 8;
        inline constexpr int LockBorder = 2;
        inline constexpr int FocusWidth = 2;
        inline constexpr int FocusInset = 3;
        inline constexpr int FocusRadius = 4;
        inline constexpr int ArrowShift = 4;
        inline constexpr int TagShift = 2;
        inline constexpr int TagFont = 12;            // 标签字号
        inline constexpr int TagRadius = 8;           // 标签圆角
        inline constexpr int TagInset = 8;            // 标签内缩
        inline constexpr int RailRadius = 12;         // 侧边操作区圆角
        inline constexpr int RailIcon = 36;           // 侧边操作图标尺寸
        inline constexpr int CompactPadding = 16;     // 紧凑卡片内边距
        inline constexpr int Padding = 24;            // 常规卡片内边距
        inline constexpr qreal CoverRatio = 0.38;     // 封面占卡片宽度比例

        inline constexpr int GridPadding = 20;
        inline constexpr qreal GridAspect = 16. / 9;
        inline constexpr int CoverGap = 20;
        inline constexpr qreal FadeStart = .78;
        inline constexpr qreal FadeStop = .84;
        inline constexpr qreal FadeOpacity = .85;
        inline constexpr qreal HoverScale = 1.035;
        inline constexpr qreal PressScale = .985;
        inline constexpr qreal GlowRadius = .58;
        inline constexpr qreal PressRadius = .62;
        inline constexpr qreal GlowOpacity = .36;
        inline constexpr qreal PressOpacity = .46;
        inline constexpr int CompactAspect = 2;                    // 紧凑封面宽高比
        inline constexpr int AccentWidth = 4;                      // 标题色条宽度
        inline constexpr int AccentHeight = 20;                    // 标题色条高度
        inline constexpr int AccentAdvance = 12;                   // 色条为标题预留的宽度
        inline constexpr int BadgeSize = 28;                       // 徽标尺寸
        inline constexpr int BadgeAdvance = 36;                    // 徽标为标题预留的宽度
        inline constexpr int CompactArrow = 32;                    // 紧凑箭头尺寸
        inline constexpr int Arrow = 24;                           // 常规箭头尺寸
        inline constexpr int ArrowGap = 8;                         // 箭头与标题间距
        inline constexpr int TitleFont = 22;                       // 标题字号
        inline constexpr qreal TitleLineHeight = 1.35;             // 标题行高倍数
        inline constexpr qreal MinTitleHeight = 32.0;              // 标题最小高度
        inline constexpr int TitleGap = 16;                        // 标题后间距
        inline constexpr int MetaRowGap = 8;                       // 元信息行距
        inline constexpr int MetaColumnGap = 12;                   // 元信息列距
        inline constexpr int DescriptionGap = 12;                  // 摘要前间距
        inline constexpr int DescriptionFont = 14;                 // 摘要字号
        inline constexpr qreal DescriptionLineHeight = 1.6;        // 摘要行高倍数
        inline constexpr int DescriptionLines = 2;                 // 摘要最大行数
        inline constexpr int TagsTop = 16;                         // 标签区顶部留白
        inline constexpr qreal MinTagHeight = 24.0;                // 标签最小高度
        inline constexpr int TagVerticalSpace = 4;                 // 标签垂直留白
        inline constexpr qreal TagHorizontalSpace = 2 * TagInset;          // 标签水平留白
        inline constexpr int TagRowGap = 8;                        // 标签行距
        inline constexpr int TagColumnGap = 8;                     // 标签列距
        inline constexpr int Bottom = 20;                          // 常规布局底部留白
        inline constexpr int RailInset = 12;                       // 侧边操作区内缩
        inline constexpr int RailWidth = 52;                       // 侧边操作区宽度
        inline constexpr int HalfRailIcon = RailIcon / 2;          // 图标居中用的半宽
        inline constexpr int RailInsets = 2 * RailInset;           // 侧边操作区双侧内缩总量
        inline constexpr int RailOffset = RailWidth + RailInset;   // 侧边操作区偏移
        inline constexpr int RailSpace = RailOffset + RailInset;   // 侧边操作区预留空间
        inline constexpr QFont::Weight MetaWeight = QFont::Medium; // 元信息字重
        inline constexpr QFont::Weight TagWeight = QFont::Medium;  // 标签字重
        inline constexpr QFont::Weight TitleWeight = QFont::Bold;  // 标题字重
    } // namespace Post

    namespace Category
    {
        inline constexpr int FontSize = 14;
        inline constexpr int ButtonHeight = 40;
        inline constexpr int Leading = 16;
        inline constexpr int Trailing = 12;
        inline constexpr int InnerRadius = 8;
        inline constexpr int BadgeFont = 11;
        inline constexpr int BadgePadding = 8;
        inline constexpr int BadgeGap = 8;
        inline constexpr int BadgeHeight = 20;
        inline constexpr int BadgeRadius = 8;
        inline constexpr qreal PressedOpacity = .12;
        inline constexpr qreal HoverOpacity = .08;
        inline constexpr int FocusWidth = 2;
        inline constexpr int FocusInset = 2;
        inline constexpr int WheelDivisor = 3;
        inline constexpr int Padding = 8;
        inline constexpr int ItemGap = 2;
        inline constexpr QFont::Weight LabelWeight = QFont::Medium;
        inline constexpr QFont::Weight BadgeWeight = QFont::DemiBold;
    } // namespace Category

    namespace Music
    {
        inline constexpr int TitleFont = 14;                           // 曲名字号
        inline constexpr int TitleHeight = 20;                         // 曲名高度
        inline constexpr int ArtistHeight = 18;                        // 艺术家文本高度
        inline constexpr int SliderHeight = 20;                        // 滑块控件高度
        inline constexpr int VolumeWidth = 52;                         // 音量条宽度
        inline constexpr int VolumeHandle = 8;                         // 音量滑块尺寸
        inline constexpr int ProgressHandle = 12;                      // 进度滑块尺寸
        inline constexpr int GrooveHeight = 4;                         // 滑轨高度
        inline constexpr int Gap = 12;                                 // 区块间距
        inline constexpr int TrackGap = 12;                            // 曲目区间距
        inline constexpr int CoverSize = 52;                           // 封面尺寸
        inline constexpr int DetailGap = 2;                            // 详情区间距
        inline constexpr int ArtistFont = 12;                          // 艺术家字号
        inline constexpr int MetadataGap = 4;                          // 曲目信息间距
        inline constexpr int TimeFont = 12;                            // 时间字号
        inline constexpr int MuteSize = 20;                            // 静音按钮尺寸
        inline constexpr int MaxVolume = 100;                          // 音量滑块上限
        inline constexpr int InitialVolume = 70;                       // 初始音量刻度
        inline constexpr int ControlsInset = 4;                        // 控制区内缩
        inline constexpr int SecondaryButtonSize = 32;                 // 次要按钮尺寸
        inline constexpr int SkipSize = 40;                            // 切歌按钮尺寸
        inline constexpr int PlaySize = 56;                            // 播放按钮尺寸
        inline constexpr int PlaylistRow = 44;
        inline constexpr int PlaylistRows = 5;
        inline constexpr int CoverInset = 2;                           // 封面内缩
        inline constexpr int CoverBorder = 1;                          // 封面边框宽度
        inline constexpr qreal BorderInset = CoverBorder / 2.0;        // 边框内缩
        inline constexpr int SliderBorder = 1;                         // 滑块边框宽度
        inline constexpr int SliderFocusRadius = 8;                    // 滑块焦点框圆角
        inline constexpr int ArtworkSize = CoverSize - 2 * CoverInset; // 封面图像尺寸
        inline constexpr int BorderSize = CoverSize - CoverBorder;     // 边框绘制尺寸
        inline constexpr QFont::Weight TitleWeight = QFont::Medium;    // 曲名字重
        inline constexpr QFont::Weight ArtistWeight = QFont::Normal;   // 艺术家字重
    } // namespace Music

    namespace Calendar
    {
        inline constexpr int TitleFont = 16;
        inline constexpr int LayoutGap = 8;
        inline constexpr int ButtonSize = 32;
        inline constexpr int GridGap = 4;
        inline constexpr int Columns = 7;
        inline constexpr int WeekdayFont = 12;
        inline constexpr int WeekdayHeight = 18;
        inline constexpr int DayFont = 14;
        inline constexpr int DayMarker = 4;
        inline constexpr qreal MarkerOffset = .08;
        inline constexpr int TodayStroke = 1;
        inline constexpr int FocusWidth = 2;
        inline constexpr int YearColumns = 4;
        inline constexpr int MonthColumns = 3;
        inline constexpr int MonthHeight = 40;
        inline constexpr int MonthRadius = 12;
        inline constexpr int YearsMaxHeight = 104;
        inline constexpr int CountHeight = 20;
        inline constexpr int CountRadius = 8;
        inline constexpr int HeatBase = 12;
        inline constexpr int HeatRange = 28;
        inline constexpr int ListMaxHeight = 152;
        inline constexpr int ListGap = 2;
        inline constexpr int ListInset = 12;
        inline constexpr int PostHeight = 36;
        inline constexpr int ListRadius = 16;
        inline constexpr int InnerRadius = 4;
        inline constexpr int RevealMs = 200;
    } // namespace Calendar

    namespace Stats
    {
        inline constexpr int RowHeight = 32;                          // 统计行高
        inline constexpr int IconRadius = 8;                          // 图标底框圆角
        inline constexpr int IconInset = 6;                           // 图标内缩
        inline constexpr int IconSize = 20;                           // 图标尺寸
        inline constexpr int FontSize = 14;                           // 统计字号
        inline constexpr int LabelLeft = 40;                          // 标签左偏移
        inline constexpr int Gap = 4;
        inline constexpr int GroupBefore = 8;
        inline constexpr int GroupAfter = 12;
        inline constexpr int Divider = 1;
        inline constexpr QFont::Weight LabelWeight = QFont::Medium;   // 标签字重
        inline constexpr QFont::Weight ValueWeight = QFont::DemiBold; // 数值字重
    } // namespace Stats

    namespace Announcement
    {
        inline constexpr int FontSize = 14;
        inline constexpr int CloseSize = 32;
        inline constexpr int LineHeight = 22;
        inline constexpr int DismissMs = 240;
    } // namespace Announcement

    namespace Button
    {
        inline constexpr qreal DisabledOpacity = .38;
        inline constexpr qreal PressedOpacity = 0.12;               // 按下层不透明度
        inline constexpr qreal HoverOpacity = 0.08;                 // 悬停层不透明度
        inline constexpr int SmallMax = 20;                         // 小号按钮尺寸上限
        inline constexpr int SmallIcon = 16;                        // 小号图标尺寸
        inline constexpr int MediumMax = 32;                        // 中号按钮尺寸上限
        inline constexpr int MediumIcon = 20;                       // 中号图标尺寸
        inline constexpr int LargeIcon = 24;                        // 大号图标尺寸
        inline constexpr int FocusWidth = 2;                        // 焦点框线宽
    } // namespace Button

    namespace ScrollBar
    {
        inline constexpr int Extent = 16;
        inline constexpr int IdleThickness = 4;
        inline constexpr int ActiveThickness = 8;
        inline constexpr int TrackInset = 4;
        inline constexpr int MinLength = 24;
        inline constexpr int HideDelayMs = 500;
        inline constexpr qreal HoverAlpha = .5;
        inline constexpr qreal PressAlpha = .6;
    } // namespace ScrollBar

    namespace Touch
    {
        inline constexpr int MinimumTarget = 48;
    }

    namespace Content
    {
        inline constexpr int StatusInset = 4; // 状态提示内缩
        inline constexpr int StatusGap = 8;   // 状态提示间距
        inline constexpr int StatusFont = 14; // 状态提示字号
    } // namespace Content

    namespace Wave
    {
        inline constexpr qreal Overhang = 0.06;                  // 波浪单侧延伸占控件宽度的比例
        inline constexpr int FramesPerSecond = 30;               // 动画每秒帧数
        inline constexpr qreal MinHeight = 72.0;                 // 波浪最小高度
        inline constexpr qreal MaxHeight = 152.0;                // 波浪最大高度
        inline constexpr qreal HeightRatio = 0.15;               // 波浪高度比例
        inline constexpr qreal SmallMin = 40.0;                  // 小屏最小高度
        inline constexpr qreal CompactMin = 48.0;                // 紧凑波浪最小高度
        inline constexpr qreal CompactMax = 72.0;                // 紧凑波浪最大高度
        inline constexpr qreal CompactRatio = 0.08;              // 紧凑波浪高度比例
        inline constexpr qreal WidthFactor = 1.0 + 2 * Overhang; // 波浪宽度倍数
    } // namespace Wave

    namespace Page
    {
        inline constexpr int MeasureWidth = 10000; // 测量布局用的宽度
        inline constexpr int InitialWidth = 1000;  // 初始页面宽度
        inline constexpr int InitialHeight = 562;  // 初始页面高度
    } // namespace Page

    namespace Avatar
    {
        inline constexpr int FeedbackIcon = 48;
        inline constexpr qreal FeedbackScale = .9;
        inline constexpr qreal HoverShade = .3;
        inline constexpr qreal PressShade = .5;
        inline constexpr qreal Radius = 12.0;     // 头像圆角
        inline constexpr int ResizeDelayMs = 100; // 尺寸变化后的延迟刷新时间
    } // namespace Avatar

    namespace ShironeCard
    {
        inline constexpr qreal BorderWidth = 1.0;           // 卡片边框宽度
        inline constexpr qreal EdgeInset = BorderWidth / 2; // 卡片边缘内缩
        inline constexpr int Radius = 16;                   // 卡片圆角
    } // namespace ShironeCard

    namespace ShironeButtonStyle
    {
        inline constexpr int Radius = 8; // 按钮圆角
    }

    namespace Typing
    {
        inline constexpr int TypeMs = 100;   // 输入单字间隔
        inline constexpr int DeleteMs = 50;  // 删除单字间隔
        inline constexpr int PauseMs = 2000; // 整句显示后的停留时长
    } // namespace Typing

} // namespace UiMetrics

#if 0 // 仅保留已停用的 OpenCV.js 类型定义，与 FImage.h 的历史声明对应。
namespace WasmCV
{
    namespace cv
    {
        enum class Type : int
        {
            CV_8UC1 = 0, // 8-bit unsigned,  1 channel
            CV_8UC2 = 8, // 8-bit unsigned,  2 channels
            CV_8UC3 = 16, // 8-bit unsigned,  3 channels
            CV_8UC4 = 24, // 8-bit unsigned,  4 channels (RGBA)

            CV_8SC1 = 1, // 8-bit signed,    1 channel
            CV_8SC2 = 9, // 8-bit signed,    2 channels
            CV_8SC3 = 17, // 8-bit signed,    3 channels
            CV_8SC4 = 25, // 8-bit signed,    4 channels

            CV_16UC1 = 2, // 16-bit unsigned, 1 channel
            CV_16UC2 = 10, // 16-bit unsigned, 2 channels
            CV_16UC3 = 18, // 16-bit unsigned, 3 channels
            CV_16UC4 = 26, // 16-bit unsigned, 4 channels

            CV_16SC1 = 3, // 16-bit signed,   1 channel
            CV_16SC2 = 11, // 16-bit signed,   2 channels
            CV_16SC3 = 19, // 16-bit signed,   3 channels
            CV_16SC4 = 27, // 16-bit signed,   4 channels

            CV_32SC1 = 4, // 32-bit signed,   1 channel
            CV_32SC2 = 12, // 32-bit signed,   2 channels
            CV_32SC3 = 20, // 32-bit signed,   3 channels
            CV_32SC4 = 28, // 32-bit signed,   4 channels

            CV_32FC1 = 5, // 32-bit float,    1 channel
            CV_32FC2 = 13, // 32-bit float,    2 channels
            CV_32FC3 = 21, // 32-bit float,    3 channels
            CV_32FC4 = 29, // 32-bit float,    4 channels

            CV_64FC1 = 6, // 64-bit float,    1 channel
            CV_64FC2 = 14, // 64-bit float,    2 channels
            CV_64FC3 = 22, // 64-bit float,    3 channels
            CV_64FC4 = 30, // 64-bit float,    4 channels
        };

        constexpr int depthOf(Type t) { return static_cast<int>(t) & 7; }
        constexpr int channelsOf(Type t) { return (static_cast<int>(t) >> 3) + 1; }
    } // namespace cv
}
#endif

#endif // SHIRONE_QT_DEFS_H
