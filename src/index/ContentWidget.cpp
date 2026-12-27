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
#include "Widgets/CalendarCard/CalendarCard.h"
#include "Widgets/CategoryBar/CategoryBar.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/Pagination/Pagination.h"
#include "Widgets/FooterBar/FooterBar.h"
#include "Widgets/PostCard/PostCard.h"
#include "Widgets/ProfileCard/ProfileCard.h"
#include "Widgets/SeriesCard/SeriesCard.h"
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
    _announcementCard(new AnnouncementCard(_leftBar)),
    _categoriesCard(new CategoriesCard({}, _leftBar)),
    _seriesCard(new SeriesCard({}, _leftBar)),
    _tagsCard(new TagsCard({}, _leftBar)),
    _categoryBar(new CategoryBar(_middleBar)),
    _footer(new FooterBar(data.footer, _middleBar)),
    _texture(new PageTexture(this)),
    _statsCard(new SiteStatsCard({}, _rightBar)),
    _calendarCard(new CalendarCard(_rightBar)),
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
    _parcelLayout->setContentsMargins(metrics.margin, top, metrics.margin, 0);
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
    _pagination->applyLayout(metrics);

    _archive->applyLayout(metrics);
    _article->applyLayout(metrics);
    _stacked = metrics.stacked;
    placeFooter();
    _footer->applyLayout(metrics);
    _rightBar->setVisible(_hasRight && metrics.rightVisible);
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
    _article->attachToViewport(area->viewport());
    _texture->setViewport(area->viewport());
    connect(area->verticalScrollBar(), &QScrollBar::valueChanged, _texture, &PageTexture::refreshBackground);

    // 标题定位和目录高亮使用同一条阅读基线，避开固定的顶部导航栏。
    const auto origin = [this, area] {
        const auto &metrics = SizeManager::manager()->metrics();
        return _article->mapTo(area->widget(), QPoint()).y() - metrics.topBarHeight - metrics.rootFontSize();
    };
    connect(_article, &ArticlePage::scrollRequested, this, [this, origin](int y) {
        if (currentArticle())
            emit scrollRequested(origin() + y);
    }, Qt::QueuedConnection);
    const auto track = [this, area, origin] {
        if (currentArticle())
            _article->updateScroll(area->verticalScrollBar()->value() - origin());
    };
    connect(area->verticalScrollBar(), &QScrollBar::valueChanged, this, track);
    connect(area->verticalScrollBar(), &QScrollBar::rangeChanged, this, track);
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
        _categoryBar->setVisible(_pages->currentWidget() != _archive || !_archive->isIndex());
        if (const auto *post = currentArticle())
        {
            _categoryBar->setSelectedCategory(post->category.id);
            emit activeLinkChanged(QUrl("/posts/" + post->id + "/"));
        }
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
    _postLayout->addWidget(_pagination);
    _postLayout->addWidget(_footer);
    _postLayout->addStretch();
    _postContainer->installEventFilter(this);

    _archive = new ArchivePage(data, _footer, _pages);
    _article = new ArticlePage(data, _footer, _pages);
    _pages->addWidget(_postContainer);
    _pages->addWidget(_archive);
    _pages->addWidget(_article);
    connect(_pages, &TransitionStackedWidget::currentChanged, this, [this] {
        // 文章页保留日历，目录在其下方吸顶。恢复时尊重未启用或已关闭的侧栏卡片。
        const bool reading = currentArticle() != nullptr;
        _tocRegion->setVisible(reading);
        if (reading)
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
    connect(_archive, &ArchivePage::navigationRequested, this, [this](ArchivePage::View view, const QString &id) {
        navigateArchive(view, id, ScrollPolicy::Preserve);
    });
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
    connect(_categoryBar, &CategoryBar::homeRequested, this, [this] { navigateHome(1, ScrollPolicy::Preserve); });
    connect(_categoryBar, &CategoryBar::archiveRequested, this,
            [this] { navigateArchive(ArchivePage::View::All, {}, ScrollPolicy::Preserve); });
    connect(_categoriesCard, &CategoriesCard::itemActivated, this, &ContentWidget::selectCategory);
    connect(_categoriesCard, &CategoriesCard::viewAllRequested, this,
            [this] { navigateArchive(ArchivePage::View::Categories); });
    connect(_seriesCard, &CategoriesCard::itemActivated, this, [](const QString &seriesId) {
        // 系列目标页面尚未实现。
        qInfo() << "系列筛选尚未实现:" << seriesId;
    });
    connect(_seriesCard, &CategoriesCard::viewAllRequested, this, [] { qInfo() << "系列总览页尚未实现，暂不跳转"; });
    connect(_tagsCard, &TagsCard::tagActivated, this,
            [this](const QString &id) { navigateArchive(ArchivePage::View::Tag, id); });
    connect(_tagsCard, &TagsCard::viewAllRequested, this,
            [this] { navigateArchive(ArchivePage::View::Tags); });
    connect(_pagination, &Pagination::pageRequested, this,
            [this](int number) { navigateHome(number, ScrollPolicy::Top); });
    connect(_postContainer, &PostListWidget::pageSelected, this, &ContentWidget::showPosts);
    connect(_archive, &ArchivePage::postRequested, this, [this](const QString &id) { showPost(id); });
    connect(_article, &ArticlePage::postRequested, this, &ContentWidget::showPost);
    connect(_article, &ArticlePage::categoryRequested, this, &ContentWidget::selectCategory);
    connect(_article, &ArticlePage::tagRequested, this,
            [this](const QString &id) { navigateArchive(ArchivePage::View::Tag, id); });
    connect(_announcementCard, &AnnouncementCard::dismissRequested, this,
            [](const QString &announcementId) { qInfo() << "公告已在本次会话中关闭:" << announcementId; });
    connect(_announcementCard, &AnnouncementCard::actionRequested, this,
            [](const QString &announcementId) { qInfo() << "公告动作目标不在本阶段范围:" << announcementId; });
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
                card = _profileCard;
            }
            if (id == "music" && data.music.enabled)
            {
                card = new MusicPlayerCard(layout->parentWidget());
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
    _leftBar->setVisible(left || sticky);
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
    updateAnnouncement(data.announcement);
    updateCategoryBar(data);
    updateDirectory(data);
    updateStats(data.stats, data.sidebar.statistics);
    _categoryBar->setSelectedCategory({});
    _calendarCard->setData(data.calendarDays, data.today);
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
    emit activeLinkChanged(QUrl("/"));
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
    if (view == ArchivePage::View::Category)
        _categoryBar->setSelectedCategory(id);
    else
        _categoryBar->setArchiveSelected();
    emit activeLinkChanged(QUrl("/archive/"));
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
        card->setCompact(_compact || _grid);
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

void ContentWidget::updateAnnouncement(const Home::Announcement &announcement)
{
    AnnouncementData data;
    data.id = announcement.id;
    data.title = announcement.title;
    data.text = announcement.text;
    data.closable = announcement.closable;
    data.enabled = announcement.enabled;
    if (announcement.hasAction)
    {
        data.actionLabel = announcement.actionLabel;
        data.actionUrl = announcement.actionUrl;
    }
    _announcementCard->setAnnouncement(data);
}

void ContentWidget::updateDirectory(const Home::HomeData &data)
{
    QList<CategoryItem> categories;
    categories.reserve(data.categories.size());
    for (const Home::TaxonomyItem &category: data.categories)
        categories.append({category.id, category.name, category.count});
    _categoriesCard->setItems(categories, data.sidebar.categoryLimit);

    QList<CategoryItem> series;
    series.reserve(data.series.size());
    for (const Home::TaxonomyItem &item: data.series)
        series.append({item.id, item.name, item.count});
    _seriesCard->setItems(series, data.sidebar.seriesLimit);

    // 标签保留稳定 id 供后续筛选使用，显示名只用于展示。
    QList<TagItem> tags;
    tags.reserve(data.tags.size());
    for (const Home::TaxonomyItem &tag: data.tags)
        tags.append({tag.id, tag.name});
    _tagsCard->setTags(tags, data.sidebar.tagLimit);
    _tagsCard->setVisible(!tags.isEmpty());
}

void ContentWidget::updateStats(const Home::Stats &stats, const QStringList &order)
{
    using Icon = SiteStatsItem::Icon;
    const QHash<QString, SiteStatsItem> available = {
        {"posts", {QStringLiteral("文章"), QString::number(stats.posts), Icon::Article}},
        {"moments", {QStringLiteral("瞬间"), QString::number(stats.moments), Icon::Forum}},
        {"categories", {QStringLiteral("分类"), QString::number(stats.categories), Icon::Folder}},
        {"tags", {QStringLiteral("标签"), QString::number(stats.tags), Icon::Tag}},
        {"series", {QStringLiteral("系列"), QString::number(stats.series), Icon::Stories}},
        {"words", {QStringLiteral("总字数"), QLocale().toString(stats.words), Icon::Edit}},
        {"running_days", {QStringLiteral("运行天数"), QString::number(stats.runningDays), Icon::CalendarMonth}},
        {"last_activity", {QStringLiteral("最近更新"), stats.lastActivity, Icon::Update}},
    };
    QList<SiteStatsItem> items;
    for (const auto &key: order)
        if (available.contains(key))
            items.append(available.value(key));
    _statsCard->setItems(items);
    _statsCard->setVisible(!items.isEmpty());
}

void ContentWidget::updateCategoryBar(const Home::HomeData &data)
{
    QList<CategoryItem> categories;
    categories.reserve(data.categories.size());
    for (const Home::TaxonomyItem &category: data.categories)
        categories.append({category.id, category.name, category.count});
    _categoryBar->setCategories(categories);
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
        data.category = post.category.name;
    data.wordCount = _postList.wordCount && post.wordCount >= 0
                         ? QStringLiteral("%1 字").arg(QLocale().toString(post.wordCount))
                         : QString();
    if (_postList.description)
        data.description = post.description;
    if (_postList.tags)
        for (const Home::TaxonomyItem &tag: post.tags)
            data.tags.append(tag.name);
    data.pinned = post.pinned;
    data.encrypted = post.encrypted;
    data.hasCover = _postList.cover && !post.coverUrl.isEmpty();
    data.coverUrl = QUrl(post.coverUrl);

    auto *card = new PostCard(data, _postContainer);
    connect(card, &PostCard::appearanceChanged, this, [card] { TransitionStackedWidget::invalidateSnapshot(card); });
    connect(card, &PostCard::activated, this, [this](const QString &id) { showPost(id); });
    return card;
}

void ContentWidget::updatePostStatus()
{
    const bool empty = _pages->currentWidget() == _postContainer && _visibleCards.isEmpty();
    _statusLabel->setText(QStringLiteral("暂无文章"));
    _statusBar->setVisible(empty);
}
