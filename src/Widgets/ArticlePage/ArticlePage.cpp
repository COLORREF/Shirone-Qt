#include "ArticlePage.h"
#include "ArticleHeader.h"
#include "ArticleEnd.h"
#include "ArticleAudio.h"
#include "ArticleVideo.h"
#include "ArticleToc.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/Interaction.h"
#include "Core/UiFont.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Widgets/Markdown/Document.h"
#include "Widgets/Markdown/View.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QApplication>
#include <QClipboard>
#include <QFontDatabase>
#include <QTimer>
#include <QUrlQuery>
#include <QVBoxLayout>

namespace
{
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
            constexpr Kind icons[] = {Kind::Copy,           Kind::Check,       Kind::ArrowDown,   Kind::Close,
                                      Kind::ChevronLeft,    Kind::Chevron,     Kind::Link,        Kind::More,
                                      Kind::ZoomIn,         Kind::ZoomOut,     Kind::FitScreen,   Kind::Fullscreen,
                                      Kind::FullscreenExit, Kind::RotateLeft,  Kind::RotateRight, Kind::FlipX,
                                      Kind::FlipY,          Kind::Restart,     Kind::Play,        Kind::Pause,
                                      Kind::GridView,       Kind::ActualSize,  Kind::GitHub,      Kind::RepoStar,
                                      Kind::RepoFork,       Kind::RepoLicense, Kind::Volume,      Kind::Muted,
                                      Kind::Anime,          Kind::FileTree,     Kind::CodeTree,      Kind::TreeFolder,
                                      Kind::TreeFile,       Kind::DataObject,   Kind::MarkdownFile,  Kind::Npm,
                                      Kind::Git,            Kind::Docker,       Kind::TypeScript,    Kind::JavaScript,
                                      Kind::Svelte,         Kind::Astro,        Kind::Vue,           Kind::Css,
                                      Kind::Stylus,         Kind::Html5,        Kind::Python,        Kind::Go,
                                      Kind::Rust,           Kind::Bash,         Kind::Yaml,          Kind::Svg,
                                      Kind::Outward};
            static_assert(std::size(icons) == static_cast<int>(Markdown::Icon::Count));
            SvgIcon::paint(painter, icons[static_cast<int>(icon)], rect, color);
        };
        return s;
    }
} // namespace

ArticlePage::ArticlePage(const Home::HomeData &data, QWidget *, QWidget *parent) :
    TransitionPage(parent),
    _card(new ShironeCard(this)),
    _header(new ArticleHeader(_card)),
    _toc(new ArticleToc(this)),
    _options(data.article),
    _author(data.profile.name),
    _avatar(data.profile.avatarUrl),
    _site(data.topBar.title),
    _outer(new QVBoxLayout(this)),
    _body(new QVBoxLayout(_card))
{
    for (const auto &post: data.posts)
        _posts.insert(post.id, post);
    _outer->setContentsMargins(0, 0, 0, 0);
    _outer->addWidget(_card);
    _outer->addStretch();
    _card->setBorderVisible(false);
    _body->setSizeConstraints(QLayout::SetDefaultConstraint, QLayout::SetFixedSize);
    _body->setSpacing(0);
    _body->addWidget(_header);
    connect(_toc, &ArticleToc::anchorRequested, this, &ArticlePage::scrollToAnchor);
    connect(_header, &ArticleHeader::tagRequested, this, &ArticlePage::tagRequested);
    connect(_header, &ArticleHeader::categoryRequested, this, &ArticlePage::categoryRequested);
    connect(_header, &ArticleHeader::linkRequested, this, [this] { copyLink(); });
    connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, &ArticlePage::refreshStyle);
    connect(&Palette::instance(), &Palette::appColorChange, this, &ArticlePage::refreshStyle);
    refreshStyle();
}

void ArticlePage::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    const bool changed = metrics.compact != _metrics.compact || metrics.narrowArchive != _metrics.narrowArchive ||
                         metrics.singleImageColumn != _metrics.singleImageColumn;
    _metrics = metrics;
    if (changed)
        refreshStyle();
}

void ArticlePage::refreshStyle()
{
    using namespace UiMetrics::Article;
    const int rem = _metrics.rootFontSize();
    const int side = qRound((_metrics.compact ? CompactPaddingRem : PaddingRem) * rem);
    _outer->setSpacing(rem);
    _outer->setContentsMargins(0, 0, 0, rem);
    _body->setContentsMargins(side, qRound(1.5 * rem), side, rem);
    _header->setRem(rem);
    if (_details)
    {
        _details->applyLayout(_metrics);
        _navigation->applyLayout(_metrics);
    }
    if (_view)
        _view->setStyle(markdownStyle(_metrics));
}

void ArticlePage::navigate(const QString &id, const QString &anchor)
{
    if (!_posts.contains(id))
        return;
    _target = id;
    _anchor = anchor;
    if (isVisible() && id == _current.id)
    {
        if (anchor.isEmpty())
            emit scrollRequested(0);
        else
            scrollToAnchor(anchor);
    }
    emit contentRequested();
}

bool ArticlePage::hasPendingContent() const
{
    return _target != _current.id;
}

void ArticlePage::commitContent()
{
    _current = _posts.value(_target);
    _header->setPost(_current);
    delete _details;
    delete _navigation;
    const ArticleEnd::Context context{_current, _options, _author, _avatar, _site, articleUrl()};
    _details = ArticleEnd::details(_card, context, _posts);
    _navigation = ArticleEnd::navigation(this, context, _posts);
    _body->addWidget(_details);
    _outer->insertWidget(1, _navigation);
    for (auto *section: {_details, _navigation})
    {
        section->applyLayout(_metrics);
        connect(section, &ArticleEnd::Section::linkRequested, this, &ArticlePage::linkRequested, Qt::QueuedConnection);
    }
    loadBody();
}

QList<TransitionPage::Item> ArticlePage::transitionItems() const
{
    // 长文不能使用整页离屏贴图，避免按文档总高度分配显存。
    return {{_header, 0}};
}

void ArticlePage::showMessage(const QString &message, bool retry)
{
    QJsonArray spans{QJsonObject{{"text", message}}};
    if (retry)
    {
        // 重试仅属于本地错误页，正文中的链接不能触发宿主命令。
        spans.append(QJsonObject{{"text", tr("重新加载")}, {"href", "#retry"}});
        disconnect(_view, &Markdown::View::linkActivated, this, &ArticlePage::openLink);
        connect(_view, &Markdown::View::linkActivated, _view, [this] { loadBody(); }, Qt::QueuedConnection);
    }
    _view->setBlocks({QJsonObject{{"type", "paragraph"}, {"spans", spans}}});
}

void ArticlePage::loadBody()
{
    // 正文视图同时是本次文章和插图的请求上下文，换文销毁后旧请求不会回填。
    delete _view;
    _imageRequests.clear();
    _view = new Markdown::View(_card);
    _body->insertWidget(1, _view);
    bindArticleAudio(_view);
    bindArticleVideo(_view);
    _view->setStyle(markdownStyle(_metrics));
    _toc->setBlocks({});
    connect(_view, &Markdown::View::anchorCopyRequested, this, &ArticlePage::copyLink);
    connect(_view, &Markdown::View::linkActivated, this, &ArticlePage::openLink);
    if (_current.encrypted)
        return showMessage(tr("本文已加密，暂不支持解密阅读。"));
    if (_current.bodyUrl.isEmpty())
        return showMessage(tr("暂无正文。"));
    showMessage(tr("正在加载正文…"));
    auto &resources = AppResources::instance();
    connect(_view, &Markdown::View::imageRequested, _view, [this](const QString &url) {
        auto &resources = AppResources::instance();
        const auto resolved = resources.resourceUrl(QUrl(url));
        if (url.isEmpty())
            return _view->setImage(url, {});
        if (_imageRequests.contains(resolved))
            return;
        _imageRequests.insert(resolved, url);
        resources.requestImage(resolved, _view, false);
    });
    connect(&resources, &AppResources::imageReady, _view,
            [this](QObject *receiver, const QUrl &url, const QImage &image, const QByteArray &animation) {
                if (receiver == _view)
                    _view->setImage(_imageRequests.take(url), image, animation);
            });
    connect(_view, &Markdown::View::repositoryRequested, _view,
            [this, requested = QSet<QString>()](const QString &repo) mutable {
                if (requested.contains(repo))
                    return;
                requested.insert(repo);
                if (_repositories.contains(repo))
                    return _view->setRepository(repo, _repositories.value(repo));
                const QUrl url("https://api.github.com/repos/" + repo);
                AppResources::instance().requestJson(url, _view, [this, repo](const QJsonObject &data) {
                    if (data.contains("stargazers_count"))
                    {
                        _repositories.insert(repo, data);
                        _view->setRepository(repo, data);
                    }
                });
            });
    connect(_view, &Markdown::View::diagramRequested, _view, [this](const QString &url) {
        AppResources::instance().requestJson(QUrl(url), _view, [this, url](const QJsonObject &doc) {
            _view->setDiagram(url, doc["svg"].toString().toUtf8());
        });
    });
    resources.requestJson(QUrl(_current.bodyUrl), _view, [this](const QJsonObject &doc) {
        const Markdown::Document document(doc);
        if (!document.isValid())
            return showMessage(tr("正文加载失败。"), true);
        if (document.blocks().isEmpty())
            return showMessage(tr("暂无正文。"));
        _toc->setBlocks(document.blocks());
        _view->setDocument(document);
        if (!_anchor.isEmpty())
            QTimer::singleShot(0, _view, [this] { scrollToAnchor(_anchor); });
    });
}

void ArticlePage::updateScroll(int localY)
{
    if (!_view)
        return;
    const int y = localY - _view->mapTo(this, QPoint()).y();
    _view->retainImagesAround(y, window()->height());
    // 定位到标题时优先显示目标章节，避免阅读基线提前选中紧接着的子标题。
    const int baseline = y + qRound(window()->height() * .35);
    const int target = _view->anchorY(_anchor);
    _toc->updateScroll(target >= 0 && target >= y && target <= baseline ? target : baseline, _view);
}

void ArticlePage::scrollToAnchor(const QString &anchor)
{
    const int y = _view->revealAnchor(anchor);
    if (y >= 0)
    {
        _anchor = anchor;
        emit scrollRequested(_view->mapTo(this, QPoint(0, y)).y());
    }
}

QUrl ArticlePage::articleUrl(const QString &anchor) const
{
    auto url = AppResources::instance().resourceUrl(QUrl("."));
    QUrlQuery query;
    query.addQueryItem("post", QString::fromLatin1(QUrl::toPercentEncoding(_current.id, "/")));
    url.setQuery(query);
    if (!anchor.isEmpty())
        url.setFragment(anchor, QUrl::DecodedMode);
    return url;
}

void ArticlePage::copyLink(const QString &anchor) const
{
    QApplication::clipboard()->setText(articleUrl(anchor).toString(QUrl::FullyEncoded));
}

void ArticlePage::openLink(const QString &href)
{
    const QUrl url(href);
    if (url.isRelative() && url.authority().isEmpty() && url.path().isEmpty() && !url.hasQuery() && url.hasFragment())
        return scrollToAnchor(url.fragment(QUrl::FullyDecoded));
    // 切换文章会销毁当前视图，等本次链接点击事件分发完毕再导航。
    QTimer::singleShot(0, _view, [this, url] { emit linkRequested(url); });
}
