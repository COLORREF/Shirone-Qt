#include "ArticleMedia.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/Interaction.h"
#include "Core/SizeManager/SizeManager.h"
#include "Core/UiFont.h"
#include "Widgets/Markdown/View.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QFontDatabase>
#include <QJsonObject>
#include <memory>

Markdown::Style markdownStyle(const ResponsiveLayout::Metrics &metrics)
{
    const auto &p = Palette::instance();
    Markdown::Style s;
    s.rem = metrics.rootFontSize();
    s.touchTarget = Interaction::target(0);
    s.compact = metrics.compact;
    s.narrow = metrics.narrowArchive;
    s.singleColumn = metrics.singleImageColumn;
    s.dark = p.groupTheme().second == Theme::Dark;
    s.reduceMotion = DisplaySettings::instance().options().reduceMotion;
    s.font = UiFont::make(s.rem);
    s.mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    if (!UiFont::families.mono.isEmpty())
        s.mono.setFamilies(UiFont::families.mono);
    s.mono.setHintingPreference(QFont::PreferNoHinting);
    s.text = p[ColorRole::OnSurface];
    s.muted = p[ColorRole::OnSurfaceVariant];
    s.prose = p[ColorRole::ProseBody];
    s.heading = p[ColorRole::ProseHeading];
    s.marker = p[ColorRole::ProseMarker];
    s.preBackground = p[ColorRole::ProsePreBackground];
    s.preText = p[ColorRole::ProsePreText];
    s.primary = p[ColorRole::Primary];
    s.secondary = p[ColorRole::Secondary];
    s.tertiary = p[ColorRole::Tertiary];
    s.error = p[ColorRole::Error];
    s.onError = p[ColorRole::OnError];
    s.baseSurface = p[ColorRole::Surface];
    s.strongOutline = p[ColorRole::Outline];
    s.surface = p[ColorRole::CardBg];
    s.high = p[ColorRole::SurfaceContainerHigh];
    s.highest = p[ColorRole::SurfaceContainerHighest];
    s.outline = p[ColorRole::OutlineVariant];
    s.secondaryContainer = p[ColorRole::SecondaryContainer];
    s.onSecondaryContainer = p[ColorRole::OnSecondaryContainer];
    s.primaryContainer = p[ColorRole::PrimaryContainer];
    s.selection = s.primaryContainer;
    s.inlineCode = p[s.dark ? ColorRole::SurfaceBright : ColorRole::SurfaceContainerLow];
    s.codeBackground = p[s.dark ? ColorRole::SurfaceDim : ColorRole::SurfaceContainerLow];
    s.codeHeader = p[s.dark ? ColorRole::SurfaceContainerLow : ColorRole::SurfaceContainer];
    s.lowest = p[ColorRole::SurfaceContainerLowest];
    s.low = p[ColorRole::SurfaceContainerLow];
    s.container = p[ColorRole::SurfaceContainer];
    s.inverseSurface = p[ColorRole::InverseSurface];
    s.inverseText = p[ColorRole::InverseOnSurface];
    s.onPrimary = p[ColorRole::OnPrimary];
    s.onPrimaryContainer = p[ColorRole::OnPrimaryContainer];
    s.onSecondary = p[ColorRole::OnSecondary];
    s.tertiaryContainer = p[ColorRole::TertiaryContainer];
    s.onTertiary = p[ColorRole::OnTertiary];
    s.onTertiaryContainer = p[ColorRole::OnTertiaryContainer];
    s.errorContainer = p[ColorRole::ErrorContainer];
    s.shadow = p[ColorRole::Shadow];
    s.icon = [](QPainter &painter, Markdown::Icon icon, const QRectF &rect, QColor color) {
        using Kind = SvgIcon::Kind;
        constexpr Kind icons[] = {Kind::Copy,
                                  Kind::Check,
                                  Kind::ArrowDown,
                                  Kind::Close,
                                  Kind::ChevronLeft,
                                  Kind::Chevron,
                                  Kind::Link,
                                  Kind::More,
                                  Kind::ZoomIn,
                                  Kind::ZoomOut,
                                  Kind::FitScreen,
                                  Kind::Fullscreen,
                                  Kind::FullscreenExit,
                                  Kind::RotateLeft,
                                  Kind::RotateRight,
                                  Kind::FlipX,
                                  Kind::FlipY,
                                  Kind::Restart,
                                  Kind::Play,
                                  Kind::Pause,
                                  Kind::GridView,
                                  Kind::ActualSize,
                                  Kind::GitHub,
                                  Kind::RepoStar,
                                  Kind::RepoFork,
                                  Kind::RepoLicense,
                                  Kind::Volume,
                                  Kind::Muted,
                                  Kind::Anime,
                                  Kind::FileTree,
                                  Kind::CodeTree,
                                  Kind::TreeFolder,
                                  Kind::TreeFile,
                                  Kind::DataObject,
                                  Kind::MarkdownFile,
                                  Kind::Npm,
                                  Kind::Git,
                                  Kind::Docker,
                                  Kind::TypeScript,
                                  Kind::JavaScript,
                                  Kind::Svelte,
                                  Kind::Astro,
                                  Kind::Vue,
                                  Kind::Css,
                                  Kind::Stylus,
                                  Kind::Html5,
                                  Kind::Python,
                                  Kind::Go,
                                  Kind::Rust,
                                  Kind::Bash,
                                  Kind::Yaml,
                                  Kind::Svg,
                                  Kind::Outward};
        static_assert(std::size(icons) == static_cast<int>(Markdown::Icon::Count));
        SvgIcon::paint(painter, icons[static_cast<int>(icon)], rect, color);
    };
    return s;
}

Markdown::Style markdownStyle()
{
    return markdownStyle(SizeManager::manager()->metrics());
}

void bindMarkdownMedia(Markdown::View *view)
{
    // 每个视图只合并自己的在途请求，切换文章或移除动态时随视图一起释放。
    auto pending = std::make_shared<QHash<QUrl, QString>>();
    QObject::connect(view, &Markdown::View::imageRequested, view, [view, pending](const QString &url) {
        if (url.isEmpty())
            return view->setImage(url, {});
        auto &resources = AppResources::instance();
        const auto resolved = resources.resourceUrl(QUrl(url));
        if (!pending->contains(resolved))
        {
            pending->insert(resolved, url);
            resources.requestImage(resolved, view, false);
        }
    });
    QObject::connect(
        &AppResources::instance(), &AppResources::imageReady, view,
        [view, pending](QObject *owner, const QUrl &url, const QImage &image, const QByteArray &animation) {
            if (owner == view)
                view->setImage(pending->take(url), image, animation);
        });
    QObject::connect(view, &Markdown::View::diagramRequested, view, [view](const QString &url) {
        AppResources::instance().requestJson(QUrl(url), view, [view, url](const QJsonObject &doc) {
            view->setDiagram(url, doc["svg"].toString().toUtf8());
        });
    });
}
