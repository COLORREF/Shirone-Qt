#pragma once

#include <QColor>
#include <QFont>
#include <QRectF>
#include <functional>

class QPainter;

namespace Markdown
{
    enum class Icon
    {
        Copy,
        Check,
        Expand,
        Close,
        Previous,
        Next,
        Link,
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
        Play,
        Pause,
        Thumbs,
        ActualSize,
        GitHub,
        Star,
        Fork,
        License,
        Volume,
        Muted,
        Video,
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
        Outward,
        Count
    };

    struct BodyStyle
    {
        qreal size = 1, line = 1.75;
        int gap = 0, listIndent = 0; // 为零时沿用正文比例和容器间距。
        bool prose = true;           // 字段和注解面板使用各自的表面色。
    };

    // 由宿主提供字体、主题色和视口状态。渲染层不读取全局配置。
    struct Style
    {
        int rem = 16;
        int touchTarget = 0;
        bool compact = false, singleColumn = false, narrow = false, dark = false, reduceMotion = false;
        QFont font, mono;
        QColor text, muted, primary, secondary, tertiary, error, surface, high, highest, outline;
        QColor secondaryContainer, onSecondaryContainer, selection, inlineCode, codeBackground, codeHeader;
        QColor lowest, low, container, inverseSurface, inverseText, primaryContainer, onPrimary, onPrimaryContainer, onSecondary;
        QColor tertiaryContainer, onTertiary, onTertiaryContainer, errorContainer, shadow;
        QColor baseSurface, strongOutline, onError;
        QColor prose, heading, marker, preBackground, preText;
        std::function<void(QPainter &, Icon, const QRectF &, QColor)> icon;
        BodyStyle body;

        QColor bodyInk() const { return body.prose ? prose : muted; }
        QColor headingInk() const { return body.prose ? heading : text; }
    };

    // 参考站的 prose 随 rem 变化，M3 的空间和圆角令牌为固定逻辑像素。
    namespace Metrics
    {
        inline constexpr int Gap = 16, Small = 8, Medium = 12, Large = 24;
        inline constexpr int Radius = 12, InlineRadius = 6, Bar = 4;
        inline constexpr qreal Line = BodyStyle{}.line, ParagraphGap = 1.25, ListIndent = 1.625, ListPadding = .375;
        inline constexpr qreal BulletOffset = .6, BulletRadius = .16, ListGap = .5;
        inline constexpr qreal CellLine = 1.5, PrePaddingY = .75;
        inline constexpr qreal HeadingSize[] = {1, 1.875, 1.5, 1.25, 1, 1, 1};
        inline constexpr qreal HeadingLine[] = {Line, 2.25, 2, 2, 1.5, Line, Line};
        inline constexpr qreal SpoilerOpacity = .12;
        inline constexpr qreal CodeSize = 0.875, CaptionSize = 0.75;
        inline constexpr qreal Heading3Code = .9, CodeInset = .25, CodeVerticalInset = .125, AnchorSize = 1.25;
        inline constexpr qreal LabelSmall = 0.6875, CodeLine = 1.25;
        inline constexpr int NoteSize = 20, NoteWidthRem = 22, NoteHeightRem = 24;
        inline constexpr BodyStyle PanelBody{1, 1.5, Medium, Large, false};
        inline constexpr BodyStyle FieldBody{1, 1.5, Small, Large, false};
        inline constexpr int TabWidthRem = 11, TabIndicator = 3;
        inline constexpr int AbbreviationWidthRem = 18;
        inline constexpr BodyStyle AbbreviationBody{CaptionSize, 1.375, 0, 0, false};
        inline constexpr BodyStyle NoteBody{CodeSize, CodeLine, Medium, NoteSize, false};
        inline constexpr int RetrySize = 48, VideoControlSize = 36;
        inline constexpr int VideoPreloadMargin = 240;
        inline constexpr qreal SpeakerSize = 1.5;
        inline constexpr qreal ImageRatio = 1.6;
    } // namespace Metrics
} // namespace Markdown
