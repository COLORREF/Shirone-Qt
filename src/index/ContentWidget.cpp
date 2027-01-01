//
// Created by TX on 2026/6/23.
//

#include "Core/Defs.h"
#include "ContentWidget.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "Widgets/PageTexture/PageTexture.h"
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include "Core/UiFont.h"
#include "Core/SizeManager/SizeManager.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"
#include "Widgets/ArticlePage/ArticlePage.h"
#include "Widgets/ArticlePage/ArticleToc.h"
#include "Widgets/ArticlePage/ReadingControls.h"
#include "Widgets/Markdown/View.h"
#include <QScroller>
#include <QTimer>
#include "Widgets/CalendarCard/CalendarCard.h"
#include "Widgets/CategoryBar/CategoryBar.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/Pagination/Pagination.h"
#include "Widgets/FooterBar/FooterBar.h"
#include "Widgets/FriendsPage/FriendsPage.h"
#include "Widgets/MomentsPage/MomentsPage.h"
#include "Widgets/AlbumsPage/AlbumsPage.h"
#include "Widgets/AnimePage/AnimePage.h"
#include "Widgets/TimelinePage/TimelinePage.h"
#include "Widgets/ShowcasePage/ShowcasePage.h"
#include "Widgets/AboutPage/AboutPage.h"
#include "Widgets/CompassPage/CompassPage.h"
#include "Widgets/PostCard/PostCard.h"
#include "Widgets/ProfileCard/ProfileCard.h"
#include <QDesktopServices>
#include "Core/AppResources/AppResources.h"
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/SiteStatsCard/SiteStatsCard.h"
#include "Widgets/StickyRegion/StickyRegion.h"

#include <QDateTime>
#include "PostListWidget.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QUrl>
#include <QVBoxLayout>
#include <utility>

#include "Core/Paltette/Palette.h"
#include "Core/Theme/ThemeModeController.h"

namespace Metrics = UiMetrics::Content;

namespace
{
    QString displayDate(const QDateTime &value)
    {
        return value.isValid() ? value.date().toString(QStringLiteral("yyyy-MM-dd")) : QString();
    }
} // namespace

ContentWidget::ContentWidget(const Home::HomeData &data, QWidget *parent) :
    QWidget(parent),
    _links(data),
    _contentLayout(new QHBoxLayout(this)),
    _parcel(new QWidget(this)),
    _parcelLayout(new QHBoxLayout(_parcel)),
    _leftBar(new QWidget(_parcel)),
    _middleBar(new QWidget(_parcel)),
    _rightBar(new QWidget(_parcel)),
    _leftBarLayout(new QVBoxLayout(_leftBar)),
    _leftSticky(new StickyRegion(_leftBar)),
    _tocRegion(new StickyRegion(_rightBar)),
    _postList(data.postList),
    _announcementCard(new AnnouncementCard(data.announcement, _leftBar)),
    _categoriesCard(
        new DirectoryCard(DirectoryCard::Kind::Categories, data.categories, data.sidebar.categoryLimit, _leftBar)),
    _seriesCard(new DirectoryCard(DirectoryCard::Kind::Series, data.series, data.sidebar.seriesLimit, _leftBar)),
    _tagsCard(new DirectoryCard(DirectoryCard::Kind::Tags, data.tags, data.sidebar.tagLimit, _leftBar)),
    _categoryBar(new CategoryBar(_middleBar)),
    _footer(new FooterBar(data.footer, _middleBar)),
    _texture(new PageTexture(this)),
    _statsCard(new SiteStatsCard({}, _rightBar)),
    _calendarCard(new CalendarCard(data, _rightBar)),
    _compact(SizeManager::manager()->metrics().compact)
{
    buildUi(data);
    connectInteractions();
    createPostCards(data.posts);
    applyHome(data);
    arrangeSidebar(data);
    showPosts(1);
}

void ContentWidget::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    _parcelLayout->setSpacing(UiMetrics::Gap);
    const bool banner = DisplaySettings::instance().options().banner && metrics.bannerHeight > 0;
    const int top = banner ? 0 : qRound(metrics.rootFontSize() * UiMetrics::Display::SolidTopRem);
    namespace A = UiMetrics::Article;
    const bool focused = reading();
    _parcel->setMaximumWidth(focused ? _controls->widthRem() * metrics.rootFontSize() : UiMetrics::PageWidth);
    _parcelLayout->setContentsMargins(metrics.margin, focused ? A::ReadingInset : top, metrics.margin,
                                      focused ? A::ReadingBottomRem * metrics.rootFontSize() : 0);
    _bannerOverlap = banner ? metrics.bannerPanelOverlap : 0;
    update();
    _leftBarLayout->setSpacing(UiMetrics::Gap);
    _leftSticky->contentLayout()->setSpacing(UiMetrics::Gap);
    _leftSticky->setStickyEnabled(!metrics.stacked);
    if (_profileCard)
        _profileCard->setCompact(metrics.stacked);
    if (_compact != metrics.compact)
    {
        _compact = metrics.compact;
        layoutPosts();
    }
    for (const QWidget *column: {_middleBar, _rightBar})
        column->layout()->setSpacing(UiMetrics::Gap);
    _postLayout->setSpacing(UiMetrics::Gap);
    _categoryBar->setRootFontSize(metrics.rootFontSize());
    _pagination->applyLayout(metrics);

    _archive->applyLayout(metrics);
    _article->applyLayout(metrics);
    for (auto *page: std::as_const(_collections))
        page->applyLayout(metrics);
    _stacked = metrics.stacked;
    placeFooter();
    _footer->applyLayout(metrics);
    _leftBar->setVisible(_hasLeft && !focused);
    _rightBar->setVisible(_hasRight && metrics.rightVisible && !focused);
    updateCategoryBar();
    _footer->setVisible(!focused);
    // Below lg, Shirone places the primary sidebar after the main content.
    _parcelLayout->setDirection(metrics.stacked ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    _parcelLayout->removeWidget(_leftBar);
    _parcelLayout->insertWidget(metrics.stacked ? 1 : 0, _leftBar);
    _leftBar->setSizePolicy(metrics.stacked ? QSizePolicy::Expanding : QSizePolicy::Fixed, QSizePolicy::Preferred);
    _leftBar->setMinimumWidth(metrics.stacked ? 0 : UiMetrics::SidebarWidth);
    _leftBar->setMaximumWidth(metrics.stacked ? QWIDGETSIZE_MAX : UiMetrics::SidebarWidth);
    _rightBar->setFixedWidth(UiMetrics::SidebarWidth);
}

void ContentWidget::setScrollArea(QScrollArea *area)
{
    _leftSticky->setScrollArea(area);
    _tocRegion->setScrollArea(area);
    _controls = new ReadingControls(_article->toc(), area->viewport());
    connect(_controls, &ReadingControls::modeChanged, this, [this, area] {
        QScroller::scroller(area->viewport())->stop();
        // 宽度变化会让前面的段落重新换行，用视口上方三分之一处的正文块保持阅读位置。
        auto *body = _article->body();
        auto *bar = area->verticalScrollBar();
        const int previous = bar->value();
        const int line = area->viewport()->height() / 3;
        const int block = body && previous ? body->blockAt(body->mapFrom(area->viewport(), QPoint(0, line)).y()) : -1;
        const int top = block >= 0 ? body->mapTo(area->viewport(), QPoint(0, body->blockTop(block))).y() : 0;
        emit readingChanged();
        if (body && currentArticle())
            QTimer::singleShot(0, body, [body, block, top, area, bar, previous] {
                const int y =
                    block < 0 ? previous : body->mapTo(area->widget(), QPoint(0, body->blockTop(block))).y() - top;
                bar->setValue(y);
            });
    });
    _texture->setViewport(area->viewport());
    connect(area->verticalScrollBar(), &QScrollBar::valueChanged, _texture, &PageTexture::refreshBackground);

    // 标题定位和目录高亮使用同一条阅读基线，避开固定的顶部导航栏。
    const auto origin = [this, area](QWidget *page) {
        const auto &metrics = SizeManager::manager()->metrics();
        return page->mapTo(area->widget(), QPoint()).y() - (reading() ? 0 : metrics.topBarHeight) -
               metrics.rootFontSize();
    };
    const auto bindAnchor = [this, area, origin](auto *page, auto signal) {
        connect(page, signal, this, [this, area, page, origin](int y) {
            if (_pages->currentWidget() != page)
                return;
            // 异步加载或展开正文后，先更新滚动范围，避免按旧高度截断锚点。
            for (QWidget *w = page->card(); w && w != area->viewport(); w = w->parentWidget())
                if (auto *layout = w->layout())
                    layout->activate();
            emit scrollRequested(origin(page) + y);
        }, Qt::QueuedConnection);
    };
    bindAnchor(_article, &ArticlePage::scrollRequested);
    for (auto *page: std::as_const(_collections))
        bindAnchor(page, &SectionPage::scrollToPositionRequested);
    const auto track = [this, area, origin] {
        if (currentArticle())
            _article->updateScroll(area->verticalScrollBar()->value() - origin(_article));
    };
    connect(area->verticalScrollBar(), &QScrollBar::valueChanged, this, track);
    connect(area->verticalScrollBar(), &QScrollBar::rangeChanged, this, track);
}

bool ContentWidget::reading() const
{
    return _controls && _controls->active();
}

void ContentWidget::leaveReading()
{
    _controls->leave();
}

void ContentWidget::setScrolling(bool active)
{
    _texture->setScrolling(active);
}

void ContentWidget::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    const auto area = rect().adjusted(0, _bannerOverlap, 0, 0).intersected(event->rect());
    _texture->paint(painter, area);
}

void ContentWidget::updateCategoryBar()
{
    const auto *page = _pages->currentWidget();
    _categoryBar->setVisible(!reading() && !qobject_cast<const SectionPage *>(page) &&
                             (page != _archive || !_archive->isIndex()));
}

void ContentWidget::placeFooter()
{
    QWidget *parent = _stacked ? _parcel : _pages->currentWidget();
    if (_footer->parentWidget() == parent)
        return;
    _footer->parentWidget()->layout()->removeWidget(_footer);
    _footer->setParent(parent);
    if (_stacked)
        _parcelLayout->addWidget(_footer);
    else
    {
        auto *column = static_cast<QVBoxLayout *>(parent->layout());
        column->insertWidget(column->count() - 1, _footer);
    }
    _footer->show();
}

void ContentWidget::buildUi(const Home::HomeData &data)
{
    // 三栏命名供断点测试/调试定位
    _leftBar->setObjectName(QStringLiteral("leftColumn"));
    _middleBar->setObjectName(QStringLiteral("middleColumn"));
    _rightBar->setObjectName(QStringLiteral("rightColumn"));
    _announcementCard->setObjectName(QStringLiteral("announcementCard"));
    _categoriesCard->setObjectName(QStringLiteral("categoriesCard"));
    _seriesCard->setObjectName(QStringLiteral("seriesCard"));
    _tagsCard->setObjectName(QStringLiteral("tagsCard"));
    _statsCard->setObjectName(QStringLiteral("statsCard"));
    _calendarCard->setObjectName(QStringLiteral("calendarCard"));

    _contentLayout->setContentsMargins(0, 0, 0, 0);
    _contentLayout->setSpacing(0);

    _parcel->setSizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Preferred);
    _parcel->setMaximumWidth(UiMetrics::PageWidth);
    _middleBar->setMinimumWidth(0);

    _parcelLayout->setSpacing(UiMetrics::Gap);
    _parcelLayout->setContentsMargins(UiMetrics::Viewport::Margin, 0, UiMetrics::Viewport::Margin, 0);

    _leftBar->setSizePolicy(QSizePolicy::Policy::Fixed, QSizePolicy::Policy::Preferred);
    _middleBar->setSizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Preferred);
    _rightBar->setSizePolicy(QSizePolicy::Policy::Fixed, QSizePolicy::Policy::Preferred);

    _parcelLayout->addWidget(_leftBar);
    _parcelLayout->addWidget(_middleBar);
    _parcelLayout->addWidget(_rightBar);

    auto *spacer_left = new QSpacerItem(0, 0, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);
    auto *spacer_right = new QSpacerItem(0, 0, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);
    _contentLayout->addItem(spacer_left);
    _contentLayout->addWidget(_parcel);
    _contentLayout->setStretch(1, 1);
    _contentLayout->addItem(spacer_right);

    _leftBarLayout->setContentsMargins(0, 0, 0, 0);
    _leftBarLayout->setSpacing(UiMetrics::Gap);
    _leftSticky->setObjectName(QStringLiteral("leftStickyRegion"));
    _leftSticky->setTopOffset(UiMetrics::Sidebar::StickyTop);
    _leftSticky->contentLayout()->setSpacing(UiMetrics::Gap);

    auto *middle = new QVBoxLayout(_middleBar);
    middle->setContentsMargins(0, 0, 0, 0);
    middle->setSpacing(UiMetrics::Gap);

    middle->addWidget(_categoryBar);

    // 配置已在启动前加载；这里仅显示空文章列表。
    _statusBar = new QWidget(_middleBar);
    auto *statusLayout = new QHBoxLayout(_statusBar);
    statusLayout->setContentsMargins(Metrics::StatusInset, 0, Metrics::StatusInset, 0);
    statusLayout->setSpacing(Metrics::StatusGap);
    _statusLabel = new QLabel(_statusBar);
    _statusLabel->setObjectName(QStringLiteral("statusLabel"));
    _statusLabel->setFont(UiFont::make(Metrics::StatusFont));
    QPalette statusPalette = _statusLabel->palette();
    statusPalette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
    _statusLabel->setPalette(statusPalette);
    statusLayout->addWidget(_statusLabel);
    statusLayout->addStretch();
    _statusBar->setVisible(false);
    middle->addWidget(_statusBar);

    _pages = new TransitionStackedWidget(_middleBar);
    connect(_pages, &TransitionStackedWidget::fadingOutChanged, _texture, &PageTexture::setFadingOut);
    connect(_pages, &TransitionStackedWidget::pageChanged, this, [this] {
        updateCategoryBar();
        // 等淡出结束再同步导航与地址，未提交就取消的切换不应改写筛选状态。
        if (const auto *post = currentArticle())
        {
            _categoryBar->setSelectedCategory(post->category.id, CategoryBar::Highlight::Article);
            emit activeLinkChanged(QUrl("/posts/" + post->id + "/"));
        }
        else if (auto *collection = qobject_cast<SectionPage *>(_pages->currentWidget()))
            emit activeLinkChanged(collection->location());
        else
            emit activeLinkChanged(QUrl(_pages->currentWidget() == _archive ? "/archive/" : "/"));
        const auto scroll = _pendingScroll;
        emit pageChanged();
        if (scroll == ScrollPolicy::Top)
            emit scrollRequested(0);
    });
    _postContainer = new PostListWidget(_pages);
    _postContainer->setObjectName(QStringLiteral("postContainer"));
    _postLayout = new QVBoxLayout(_postContainer);
    _postLayout->setContentsMargins(0, 0, 0, 0);
    _postLayout->setSpacing(UiMetrics::Gap);
    _pagination = new Pagination(_postContainer);
    _pagination->setAccessibleName(tr("文章分页"));
    _postLayout->addWidget(_pagination);
    _postLayout->addWidget(_footer);
    _postLayout->addStretch();
    _postContainer->installEventFilter(this);

    _archive = new ArchivePage(data, _footer, _pages);
    _article = new ArticlePage(data, _footer, _pages);
    auto add = [this](SectionPage *page) { _collections.insert(page->kind(), page); };
    add(new FriendsPage(data.friends, _footer, _pages));
    add(new MomentsPage(data.moments, data.profile, _footer, _pages));
    if (_links.enabled(Site::Kind::Albums))
        add(new AlbumsPage(data.albums, _footer, _pages));
    if (_links.enabled(Site::Kind::Anime))
        add(new AnimePage(data.anime, _footer, _pages));
    if (_links.enabled(Site::Kind::Compass))
        add(new CompassPage(data.compass, _footer, _pages));
    if (_links.enabled(Site::Kind::Timeline))
        add(new TimelinePage(data.timeline, _footer, _pages));
    if (_links.enabled(Site::Kind::Projects))
        add(new ShowcasePage(data.projects, _footer, _pages));
    if (_links.enabled(Site::Kind::Devices))
        add(new ShowcasePage(data.devices, _footer, _pages));
    if (_links.enabled(Site::Kind::Games))
        add(new ShowcasePage(data.games, _footer, _pages));
    if (_links.enabled(Site::Kind::Skills))
        add(new ShowcasePage(data.skills, _footer, _pages));
    if (_links.enabled(Site::Kind::About))
        add(new AboutPage(data.about.blocks, _footer, _pages));
    _pages->addWidget(_postContainer);
    _pages->addWidget(_archive);
    _pages->addWidget(_article);
    for (auto *page: std::as_const(_collections))
        _pages->addWidget(page);
    connect(_pages, &TransitionStackedWidget::currentChanged, this, [this] {
        // 文章页保留日历，目录在其下方吸顶。恢复时尊重未启用或已关闭的侧栏卡片。
        const bool article = currentArticle() != nullptr;
        if (_controls)
            _controls->setArticleVisible(article);
        _tocRegion->setVisible(article);
        if (article)
        {
            for (auto *card: QList<QWidget *>{_statsCard, _announcementCard})
                if (!card->isHidden())
                {
                    _hiddenOnArticle.append(card);
                    card->hide();
                }
        }
        else
        {
            for (auto *card: std::as_const(_hiddenOnArticle))
                card->show();
            _hiddenOnArticle.clear();
        }
        placeFooter();
        updatePostStatus();
    });
    connect(_archive, &ArchivePage::navigationRequested, this,
            [this](ArchivePage::View view, const QString &id) { navigateArchive(view, id, ScrollPolicy::Preserve); });
    middle->addWidget(_pages);
    middle->addStretch();

    auto *right = new QVBoxLayout(_rightBar);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(UiMetrics::Gap);
    _tocRegion->setTopOffset(UiMetrics::Sidebar::StickyTop);
    _tocRegion->setStickyEnabled(true);
    _tocRegion->contentLayout()->addWidget(_article->toc());
    _tocRegion->hide();
    // 首次数据到达前不显示空壳卡片。
    _statsCard->setVisible(false);
    _calendarCard->setVisible(false);

    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&ContentWidget::update));
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this,
            QOverload<>::of(&ContentWidget::update));
    connect(&Palette::instance(), &Palette::appColorChange, _statusLabel, [this] {
        QPalette palette = _statusLabel->palette();
        palette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
        _statusLabel->setPalette(palette);
    });
}

void ContentWidget::connectInteractions()
{
    auto &settings = DisplaySettings::instance();
    connect(&settings, &DisplaySettings::gridChanged, this, &ContentWidget::switchPostLayout);
    connect(&settings, &DisplaySettings::motionChanged, this, &ContentWidget::finishPostTransition);
    const auto &curve = UiMetrics::Display::LayoutEasing;
    QEasingCurve easing(QEasingCurve::BezierSpline);
    easing.addCubicBezierSegment(curve[0], curve[1], {1, 1});
    _postTransition.setEasingCurve(easing);
    _postTransition.setDuration(UiMetrics::Display::LayoutDurationMs);
    _postTransition.setStartValue(0.);
    _postTransition.setEndValue(1.);
    connect(&_postTransition, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        for (const auto &move: std::as_const(_postMoves))
            move.card->move(move.start + (move.end - move.start) * value.toReal());
    });
    connect(&_postTransition, &QVariantAnimation::finished, this, [this] { _postMoves.clear(); });

    // 栏内切换保留阅读位置。跨区域导航和分页在新内容就绪后回顶。
    connect(_categoryBar, &CategoryBar::categorySelected, this,
            [this](const QString &id) { navigateArchive(ArchivePage::View::Category, id, ScrollPolicy::Preserve); });
    connect(_categoriesCard, &DirectoryCard::itemActivated, this, &ContentWidget::selectCategory);
    connect(_categoriesCard, &DirectoryCard::viewAllRequested, this,
            [this] { navigateArchive(ArchivePage::View::Categories); });
    connect(_seriesCard, &DirectoryCard::itemActivated, this,
            [this](const QString &id) { navigateArchive(ArchivePage::View::Series, id); });
    connect(_seriesCard, &DirectoryCard::viewAllRequested, this,
            [this] { navigateArchive(ArchivePage::View::SeriesIndex); });
    connect(_tagsCard, &DirectoryCard::itemActivated, this,
            [this](const QString &id) { navigateArchive(ArchivePage::View::Tag, id); });
    connect(_tagsCard, &DirectoryCard::viewAllRequested, this, [this] { navigateArchive(ArchivePage::View::Tags); });
    connect(_pagination, &Pagination::pageRequested, this,
            [this](int number) { navigateHome(number, ScrollPolicy::Top); });
    connect(_postContainer, &PostListWidget::pageSelected, this, &ContentWidget::showPosts);
    connect(_archive, &ArchivePage::postRequested, this, [this](const QString &id) { showPost(id); });
    for (auto *page: std::as_const(_collections))
    {
        connect(page, &SectionPage::linkRequested, this, &ContentWidget::openLink);
        connect(page, &SectionPage::locationChanged, this, [this, page] {
            if (_pages->currentWidget() == page)
                emit activeLinkChanged(page->location());
        });
        connect(page, &SectionPage::scrollRequested, this, [this] { emit scrollRequested(0); });
    }
    connect(_article, &ArticlePage::linkRequested, this, &ContentWidget::openLink);
    connect(_article, &ArticlePage::categoryRequested, this, &ContentWidget::selectCategory);
    connect(_article, &ArticlePage::tagRequested, this,
            [this](const QString &id) { navigateArchive(ArchivePage::View::Tag, id); });
    connect(_announcementCard, &AnnouncementCard::dismissRequested, this,
            [](const QString &announcementId) { qInfo() << "公告已在本次会话中关闭:" << announcementId; });
    connect(_announcementCard, &AnnouncementCard::actionRequested, this, &ContentWidget::openLink);
}

// 卡片可在三个区域之间移动。仅在使用时构造会发起图片请求的资料卡和音乐卡。
void ContentWidget::arrangeSidebar(const Home::HomeData &data)
{
    const auto &bar = data.sidebar;
    QHash<QString, QWidget *> cards{{"announcement", _announcementCard},
                                    {"categories", _categoriesCard},
                                    {"series", _seriesCard},
                                    {"tags", _tagsCard},
                                    {"stats", _statsCard},
                                    {"calendar", _calendarCard}};
    auto place = [&](const QStringList &order, QLayout *layout) {
        bool visible = false;
        for (const auto &id: order)
        {
            QWidget *card = cards.take(id);
            if (id == "profile")
            {
                _profileCard = new ProfileCard(data.profile, layout->parentWidget());
                _profileCard->setObjectName("profileCard");
                connect(_profileCard, &ProfileCard::linkRequested, this, &ContentWidget::openLink);
                card = _profileCard;
            }
            if (id == "music" && data.music.enabled)
            {
                card = new MusicPlayerCard(data.music, layout->parentWidget());
                card->setObjectName("musicCard");
            }
            if (card)
            {
                const bool hidden = card->isHidden() && card->testAttribute(Qt::WA_WState_ExplicitShowHide);
                layout->addWidget(card);
                card->setVisible(!hidden);
                visible |= !hidden;
            }
        }
        return visible;
    };
    const bool left = place(bar.left, _leftBarLayout);
    const bool sticky = place(bar.sticky, _leftSticky->contentLayout());
    _leftBarLayout->addWidget(_leftSticky, 1);
    _leftSticky->setVisible(sticky);
    _hasLeft = left || sticky;
    _leftBar->setVisible(_hasLeft);
    _hasRight = place(bar.right, _rightBar->layout());
    auto *right = static_cast<QVBoxLayout *>(_rightBar->layout());
    right->addWidget(_tocRegion, 1);
    right->addStretch(0);
    _rightBar->setVisible(_hasRight);
    for (auto *card: cards)
        card->hide();
}

void ContentWidget::applyHome(const Home::HomeData &data)
{
    _categoryBar->setCategories(data.categories);
    updateStats(data.stats, data.sidebar.statistics, data.today);
    _categoryBar->setSelectedCategory({});
    connect(_calendarCard, &CalendarCard::postRequested, this, [this](const QString &id) { showPost(id); });
    _calendarCard->setVisible(true);
}

void ContentWidget::showHome()
{
    navigateHome(1, ScrollPolicy::Top);
}

void ContentWidget::navigateHome(int number, ScrollPolicy scroll)
{
    _pendingScroll = scroll;
    _categoryBar->setSelectedCategory({});
    _postContainer->setPageNumber(number);
}

void ContentWidget::showArchive()
{
    navigateArchive(ArchivePage::View::All);
}

const Home::PostSummary *ContentWidget::currentArticle() const
{
    return _pages->currentWidget() == _article ? &_article->post() : nullptr;
}

void ContentWidget::showPost(const QString &id, const QString &anchor)
{
    _pendingScroll = anchor.isEmpty() ? ScrollPolicy::Top : ScrollPolicy::Preserve;
    _article->navigate(id, anchor);
}

void ContentWidget::selectCategory(const QString &id)
{
    navigateArchive(ArchivePage::View::Category, id);
}

void ContentWidget::navigateArchive(ArchivePage::View view, const QString &id, ScrollPolicy scroll)
{
    _pendingScroll = scroll;
    _categoryBar->setSelectedCategory(view == ArchivePage::View::Category ? id : QString());
    _archive->navigate(view, id);
}

void ContentWidget::showPosts(int number)
{
    const auto &cards = _cards;
    const int pageSize = _postList.pageSize;
    const int total = static_cast<int>((cards.size() + pageSize - 1) / pageSize);
    number = qBound(1, number, qMax(1, total));
    const auto current = cards.mid((number - 1) * pageSize, pageSize);

    // 仅移除布局项。切换分类时仍在当前页的卡片保持显示，避免重复加载封面。
    for (auto *card: _visibleCards)
    {
        if (!current.contains(card))
        {
            _postLayout->removeWidget(card);
            card->hide();
        }
    }
    _visibleCards = current;
    layoutPosts();
    // 只在换页或切换分类时更新遮挡区域的候选卡片，动画刷新成本与文章总数无关。
    auto cardsOnPage = _leftBar->findChildren<ShironeCard *>() + _rightBar->findChildren<ShironeCard *>();
    cardsOnPage.append(_categoryBar);
    cardsOnPage.append(_archive->card());
    cardsOnPage.append(_article->card());
    for (auto *page: std::as_const(_collections))
        cardsOnPage.append(page->card());
    for (auto *card: _visibleCards)
        cardsOnPage.append(card);
    _texture->setCards(cardsOnPage);
    _pagination->setPage(number, total);
    _postContainer->setItems(QList<QWidget *>(_visibleCards.begin(), _visibleCards.end()), _pagination, _footer);
    updatePostStatus();
}

bool ContentWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == _postContainer && event->type() == QEvent::Resize)
    {
        const auto *resize = static_cast<QResizeEvent *>(event);
        if (resize->oldSize().width() != resize->size().width())
        {
            finishPostTransition();
            if (_grid || (DisplaySettings::instance().options().grid && gridFits()))
                layoutPosts();
        }
    }
    return QWidget::eventFilter(watched, event);
}

bool ContentWidget::gridFits() const
{
    return !_compact && _postContainer->width() >= 2 * UiMetrics::Display::GridMinWidth + UiMetrics::Gap;
}

void ContentWidget::finishPostTransition()
{
    _postTransition.stop();
    for (const auto &move: std::as_const(_postMoves))
        move.card->move(move.end);
    _postMoves.clear();
}

void ContentWidget::switchPostLayout()
{
    if (!gridFits() || !isVisible() || DisplaySettings::instance().options().reduceMotion)
    {
        layoutPosts();
        return;
    }

    // 与 Shirone flipToMode 一致，先完成布局再单独插值位置，动画期间不缩放文字和封面。
    QList<QPoint> origins;
    for (auto *card: _visibleCards)
        origins.append(card->pos());
    layoutPosts();
    _postLayout->activate();
    // 第一次排版会改变卡宽，PostCard 在 resizeEvent 中更新固定高度。
    _postLayout->activate();
    for (int i = 0; i < _visibleCards.size(); ++i)
    {
        auto *card = _visibleCards[i];
        if (card->pos() != origins[i])
        {
            _postMoves.append({card, origins[i], card->pos()});
            card->move(origins[i]);
        }
    }
    if (!_postMoves.isEmpty())
        _postTransition.start();
}

void ContentWidget::layoutPosts()
{
    finishPostTransition();
    // 删除布局不会删除子控件，文章始终由同一容器持有。
    if (_grid)
    {
        _postLayout->removeItem(_grid);
        delete _grid;
        _grid = nullptr;
    }
    else
        for (auto *card: _visibleCards)
            _postLayout->removeWidget(card);

    const int columnWidth = (_postContainer->width() - UiMetrics::Gap) / 2;
    QVBoxLayout *columns[2] = {};
    if (DisplaySettings::instance().options().grid && gridFits() && !_visibleCards.isEmpty())
    {
        _grid = new QHBoxLayout;
        _grid->setSpacing(UiMetrics::Gap);
        _postLayout->insertLayout(0, _grid);
        for (auto &column: columns)
        {
            column = new QVBoxLayout;
            column->setSpacing(0);
            column->setAlignment(Qt::AlignTop);
            _grid->addLayout(column, 1);
        }
    }

    int heights[2] = {};
    int gaps[2] = {};
    int index = 0;
    for (auto *card: _visibleCards)
    {
        card->setMode(_grid ? PostCard::Mode::Grid : _compact ? PostCard::Mode::Compact : PostCard::Mode::List);
        if (_grid)
        {
            // 按参考项目的行高向上取整，下一篇放入较短的一列。
            constexpr int unit = UiMetrics::Display::GridRowUnit;
            const int column = heights[0] <= heights[1] ? 0 : 1;
            const int height = card->heightForWidth(columnWidth);
            const int span = ((height + unit - 1) / unit) * unit + UiMetrics::Gap;
            if (gaps[column])
                columns[column]->addSpacing(gaps[column]);
            columns[column]->addWidget(card);
            gaps[column] = span - height;
            heights[column] += span;
        }
        else
            _postLayout->insertWidget(index++, card);
        card->show();
    }
}

void ContentWidget::openLink(const QUrl &url)
{
    const auto target = _links.resolve(url, AppResources::instance().resourceUrl(QUrl(".")));
    switch (target.kind)
    {
        case SiteLinks::Kind::Home:
            return showHome();
        case SiteLinks::Kind::Archive:
            return navigateArchive(target.view, target.id);
        case SiteLinks::Kind::Post:
            return showPost(target.id, url.fragment(QUrl::FullyDecoded));
        case SiteLinks::Kind::External:
            QDesktopServices::openUrl(target.url);
            return;
        case SiteLinks::Kind::Ignore:
            return;
        default:
            if (auto *page = _collections.value(target.kind))
            {
                _pendingScroll = ScrollPolicy::Top;
                _categoryBar->setSelectedCategory({});
                page->navigate(target.url);
            }
            return;
    }
}

void ContentWidget::updateStats(const Home::Stats &stats, const QStringList &order, QDate today)
{
    using Icon = SiteStatsItem::Icon;
    const auto last = QDate::fromString(stats.lastActivity, Qt::ISODate);
    const auto days = last.daysTo(today);
    const auto activity = !last.isValid() ? stats.lastActivity
                          : days <= 0     ? tr("今天")
                          : days == 1     ? tr("昨天")
                                          : tr("%1 天前").arg(days);
    const QHash<QString, SiteStatsItem> available = {
        {"posts", {QStringLiteral("文章"), QString::number(stats.posts), Icon::Article}},
        {"moments", {QStringLiteral("瞬间"), QString::number(stats.moments), Icon::Forum}},
        {"categories", {QStringLiteral("分类"), QString::number(stats.categories), Icon::Folder}},
        {"tags", {QStringLiteral("标签"), QString::number(stats.tags), Icon::Tag}},
        {"series", {QStringLiteral("系列"), QString::number(stats.series), Icon::Stories}},
        {"words", {QStringLiteral("总字数"), QLocale().toString(stats.words), Icon::Edit}},
        {"running_days",
         {QStringLiteral("运行天数"), QLocale().toString(stats.runningDays), Icon::CalendarMonth, true}},
        {"last_activity", {QStringLiteral("最近更新"), activity, Icon::Update}},
    };
    QList<SiteStatsItem> items;
    for (const auto &key: order)
        if (available.contains(key))
            items.append(available.value(key));
    _statsCard->setItems(items);
    _statsCard->setVisible(!items.isEmpty());
}

void ContentWidget::createPostCards(const QVector<Home::PostSummary> &posts)
{
    _cards.reserve(posts.size());
    for (const auto &post: posts)
    {
        auto *card = createPostCard(post);
        card->hide();
        _cards.append(card);
    }
}

PostCard *ContentWidget::createPostCard(const Home::PostSummary &post)
{
    PostCardData data;
    data.id = post.id;
    data.title = post.title;
    if (_postList.date)
        data.date = displayDate(post.publishedAt);
    if (_postList.category)
        data.category = post.category;
    data.wordCount = _postList.wordCount && post.wordCount >= 0
                         ? QStringLiteral("%1 字").arg(QLocale().toString(post.wordCount))
                         : QString();
    if (_postList.description)
        data.description = post.description;
    if (_postList.tags)
        data.tags = post.tags;
    data.coverLeft = _postList.coverLeft;
    data.pinned = post.pinned;
    data.encrypted = post.encrypted;
    data.hasCover = _postList.cover && !post.coverUrl.isEmpty();
    data.coverUrl = QUrl(post.coverUrl);

    auto *card = new PostCard(data, _postContainer);
    connect(card, &PostCard::appearanceChanged, this, [card] { TransitionStackedWidget::invalidateSnapshot(card); });
    connect(card, &PostCard::categoryRequested, this, &ContentWidget::selectCategory);
    connect(card, &PostCard::tagRequested, this,
            [this](const QString &id) { navigateArchive(ArchivePage::View::Tag, id); });
    connect(card, &PostCard::activated, this, [this](const QString &id) { showPost(id); });
    return card;
}

void ContentWidget::updatePostStatus()
{
    const bool empty = _pages->currentWidget() == _postContainer && _visibleCards.isEmpty();
    _statusLabel->setText(QStringLiteral("暂无文章"));
    _statusBar->setVisible(empty);
}
