//
// Created by TX on 2026/6/23.
//

#include "ContentWidget.h"
#include "Core/SizeManager/SizeManager.h"
#include "Core/UiFont.h"
#include "Widgets/AnnouncementCard/AnnouncementCard.h"
#include "Widgets/CalendarCard/CalendarCard.h"
#include "Widgets/CategoryBar/CategoryBar.h"
#include "Widgets/MusicPlayerCard/MusicPlayerCard.h"
#include "Widgets/Pagination/Pagination.h"
#include "Widgets/PostCard/PostCard.h"
#include "Widgets/ProfileCard/ProfileCard.h"
#include "Widgets/SeriesCard/SeriesCard.h"
#include "Widgets/SidebarCards/SidebarCards.h"
#include "Widgets/SiteStatsCard/SiteStatsCard.h"
#include "Widgets/StickyRegion/StickyRegion.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QVBoxLayout>

#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/UiMetrics.h"
#include "Core/Theme/ThemeModeController.h"

namespace
{
QString displayDate(const QDateTime &value)
{
    return value.isValid() ? value.date().toString(QStringLiteral("yyyy-MM-dd")) : QString();
}

} // namespace

ContentWidget::ContentWidget(const Home::HomeData &data, QWidget *parent)
    : QWidget(parent), _contentLayout(new QHBoxLayout(this)), _parcel(new QWidget(this)),
      _parcelLayout(new QHBoxLayout(_parcel)), _leftBar(new QWidget(_parcel)),
      _middleBar(new QWidget(_parcel)), _rightBar(new QWidget(_parcel)),
      _leftBarLayout(new QVBoxLayout(_leftBar)), _leftSticky(new StickyRegion(_leftBar)),
      _profileCard(new ProfileCard(_leftBar)),
      _musicCard(new MusicPlayerCard(_leftBar)), _announcementCard(new AnnouncementCard(_leftBar)),
      _categoriesCard(new CategoriesCard({}, _leftBar)), _seriesCard(new SeriesCard({}, _leftBar)),
      _tagsCard(new TagsCard({}, _leftBar)), _categoryBar(new CategoryBar(_middleBar)), _statusBar(nullptr),
      _statusLabel(nullptr), _postContainer(nullptr), _postLayout(nullptr), _pagination(nullptr),
      _statsCard(new SiteStatsCard({}, _rightBar)), _calendarCard(new CalendarCard(_rightBar)),
      _posts(data.posts)
{
    buildUi();
    connectInteractions();
    applyHome(data);
    showPosts();
}

void ContentWidget::buildUi()
{
    // 三栏命名供断点测试/调试定位
    _leftBar->setObjectName(QStringLiteral("leftColumn"));
    _middleBar->setObjectName(QStringLiteral("middleColumn"));
    _rightBar->setObjectName(QStringLiteral("rightColumn"));
    _profileCard->setObjectName(QStringLiteral("profileCard"));
    _musicCard->setObjectName(QStringLiteral("musicCard"));
    _announcementCard->setObjectName(QStringLiteral("announcementCard"));
    _categoriesCard->setObjectName(QStringLiteral("categoriesCard"));
    _seriesCard->setObjectName(QStringLiteral("seriesCard"));
    _tagsCard->setObjectName(QStringLiteral("tagsCard"));
    _statsCard->setObjectName(QStringLiteral("statsCard"));
    _calendarCard->setObjectName(QStringLiteral("calendarCard"));

    _contentLayout->setContentsMargins(0, 0, 0, 0);
    _contentLayout->setSpacing(0);

    constexpr QSizePolicy parcel_policy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Preferred);
    _parcel->setSizePolicy(parcel_policy);
    _parcel->setMaximumWidth(UiMetrics::PageWidth);
    _middleBar->setMinimumWidth(0);

    _parcelLayout->setSpacing(15);
    _parcelLayout->setContentsMargins(13, 0, 13, 0);

    constexpr QSizePolicy leftBar_policy(QSizePolicy::Policy::Fixed, QSizePolicy::Policy::Preferred);
    _leftBar->setSizePolicy(leftBar_policy);
    constexpr QSizePolicy middleBar_policy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Preferred);
    _middleBar->setSizePolicy(middleBar_policy);
    constexpr QSizePolicy rightBar_policy(QSizePolicy::Policy::Fixed, QSizePolicy::Policy::Preferred);
    _rightBar->setSizePolicy(rightBar_policy);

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
    _leftBarLayout->addWidget(_profileCard);
    _leftBarLayout->addWidget(_musicCard);
    _leftBarLayout->addWidget(_announcementCard);
    _leftSticky->setObjectName(QStringLiteral("leftStickyRegion"));
    _leftSticky->setTopOffset(UiMetrics::Sidebar::StickyTop);
    _leftSticky->contentLayout()->setSpacing(UiMetrics::Gap);
    _leftSticky->contentLayout()->addWidget(_categoriesCard);
    _leftSticky->contentLayout()->addWidget(_seriesCard);
    _leftSticky->contentLayout()->addWidget(_tagsCard);
    _leftBarLayout->addWidget(_leftSticky, 1);

    auto *middle = new QVBoxLayout(_middleBar);
    middle->setContentsMargins(0, 0, 0, 0);
    middle->setSpacing(UiMetrics::Gap);

    middle->addWidget(_categoryBar);

    // 配置已在启动前加载；这里仅显示空文章列表。
    _statusBar = new QWidget(_middleBar);
    auto *statusLayout = new QHBoxLayout(_statusBar);
    statusLayout->setContentsMargins(4, 0, 4, 0);
    statusLayout->setSpacing(8);
    _statusLabel = new QLabel(_statusBar);
    _statusLabel->setObjectName(QStringLiteral("statusLabel"));
    _statusLabel->setFont(UiFont::make(14));
    QPalette statusPalette = _statusLabel->palette();
    statusPalette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurfaceVariant]);
    _statusLabel->setPalette(statusPalette);
    statusLayout->addWidget(_statusLabel);
    statusLayout->addStretch();
    _statusBar->setVisible(false);
    middle->addWidget(_statusBar);

    _postContainer = new QWidget(_middleBar);
    _postContainer->setObjectName(QStringLiteral("postContainer"));
    _postLayout = new QVBoxLayout(_postContainer);
    _postLayout->setContentsMargins(0, 0, 0, 0);
    _postLayout->setSpacing(UiMetrics::Gap);
    _pagination = new Pagination(_postContainer);
    _postLayout->addWidget(_pagination);
    _postLayout->addStretch();
    middle->addWidget(_postContainer);
    middle->addStretch();

    auto *right = new QVBoxLayout(_rightBar);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(UiMetrics::Gap);
    right->addWidget(_statsCard);
    right->addWidget(_calendarCard);
    right->addStretch();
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
    connect(_categoryBar, &CategoryBar::categorySelected, this,
            [this](const QString &categoryId) { selectCategory(categoryId); });
    connect(_categoryBar, &CategoryBar::homeRequested, this, [this] { selectCategory(QString()); });
    connect(_categoryBar, &CategoryBar::archiveRequested, this,
            [] { qInfo() << "归档页尚未实现，暂不跳转"; });
    connect(_categoriesCard, &CategoriesCard::itemActivated, this,
            [this](const QString &categoryId) { selectCategory(categoryId); });
    connect(_categoriesCard, &CategoriesCard::viewAllRequested, this,
            [] { qInfo() << "分类总览页尚未实现，暂不跳转"; });
    connect(_seriesCard, &CategoriesCard::itemActivated, this, [](const QString &seriesId) {
        // 系列目标页面尚未实现。
        qInfo() << "系列筛选尚未实现:" << seriesId;
    });
    connect(_seriesCard, &CategoriesCard::viewAllRequested, this,
            [] { qInfo() << "系列总览页尚未实现，暂不跳转"; });
    connect(_tagsCard, &TagsCard::tagActivated, this, [](const QString &tagId) {
        // 标签目标页面尚未实现。
        qInfo() << "标签筛选尚未实现:" << tagId;
    });
    connect(_tagsCard, &TagsCard::viewAllRequested, this, [] { qInfo() << "标签总览页尚未实现，暂不跳转"; });
    connect(_pagination, &Pagination::pageRequested, this, [this](int page) {
        _currentPage = page;
        showPosts();
        emit pageChanged();
    });
    connect(_announcementCard, &AnnouncementCard::dismissRequested, this,
            [](const QString &announcementId) { qInfo() << "公告已在本次会话中关闭:" << announcementId; });
    connect(_announcementCard, &AnnouncementCard::actionRequested, this, [](const QString &announcementId) {
        qInfo() << "公告动作目标不在本阶段范围:" << announcementId;
    });
}

void ContentWidget::applyHome(const Home::HomeData &data)
{
    updateAnnouncement(data.announcement);
    updateCategoryBar(data);
    updateDirectory(data);
    updateStats(data.stats);
    _categoryBar->setSelectedCategory(_selectedCategoryId);
    _calendarCard->setData(data.calendarDays, data.today);
    _calendarCard->setVisible(true);
    updatePostStatus();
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

void ContentWidget::updateCategoryBar(const Home::HomeData &data)
{
    QList<CategoryItem> categories;
    categories.reserve(data.categories.size());
    for (const Home::TaxonomyItem &category : data.categories)
        categories.append({category.id, category.name, category.count});
    _categoryBar->setCategories(categories);
}

void ContentWidget::updateDirectory(const Home::HomeData &data)
{
    QList<CategoryItem> categories;
    categories.reserve(data.categories.size());
    for (const Home::TaxonomyItem &category : data.categories)
        categories.append({category.id, category.name, category.count});
    _categoriesCard->setItems(categories);

    QList<CategoryItem> series;
    series.reserve(data.series.size());
    for (const Home::TaxonomyItem &item : data.series)
        series.append({item.id, item.name, item.count});
    _seriesCard->setItems(series);

    // 标签保留稳定 id 供后续筛选使用，显示名只用于展示。
    QList<TagItem> tags;
    tags.reserve(data.tags.size());
    for (const Home::TaxonomyItem &tag : data.tags)
        tags.append({tag.id, tag.name});
    _tagsCard->setTags(tags);
    _tagsCard->setVisible(!tags.isEmpty());
}

void ContentWidget::updateStats(const Home::Stats &stats)
{
    using Icon = SiteStatsItem::Icon;
    const QList<SiteStatsItem> items = {
        {QStringLiteral("文章"), QString::number(stats.posts), Icon::Article},
        {QStringLiteral("瞬间"), QString::number(stats.moments), Icon::Forum},
        {QStringLiteral("分类"), QString::number(stats.categories), Icon::Folder},
        {QStringLiteral("标签"), QString::number(stats.tags), Icon::Tag},
        {QStringLiteral("系列"), QString::number(stats.series), Icon::Stories},
        {QStringLiteral("总字数"), QLocale().toString(stats.words), Icon::Edit},
        {QStringLiteral("运行天数"), QString::number(stats.runningDays), Icon::CalendarMonth},
        {QStringLiteral("最近更新"), stats.lastActivity, Icon::Update},
    };
    _statsCard->setItems(items);
    _statsCard->setVisible(true);
}

void ContentWidget::selectCategory(const QString &id)
{
    if (id == _selectedCategoryId)
        return;
    _selectedCategoryId = id;
    _currentPage = 1;
    _categoryBar->setSelectedCategory(id);
    showPosts();
}

void ContentWidget::showPosts()
{
    QVector<Home::PostSummary> filtered;
    for (const auto &post : _posts)
        if (_selectedCategoryId.isEmpty() || post.category.id == _selectedCategoryId)
            filtered.append(post);
    const int pageSize = UiMetrics::Pagination::PageSize;
    const int total = (filtered.size() + pageSize - 1) / pageSize;
    _currentPage = qBound(1, _currentPage, qMax(1, total));
    const int start = (_currentPage - 1) * pageSize;
    rebuildPostCards(filtered.sliced(start, qMin(pageSize, int(filtered.size()) - start)));
    _pagination->setPage(_currentPage, total);
    updatePostStatus();
}

void ContentWidget::rebuildPostCards(const QVector<Home::PostSummary> &items)
{
    // 保留分页控件和末尾伸缩项，每次只创建当前页文章。
    while (_postLayout->count() > 2)
    {
        auto *item = _postLayout->takeAt(0);
        item->widget()->hide();
        item->widget()->deleteLater();
        delete item;
    }
    int index = 0;
    for (const auto &post : items)
        _postLayout->insertWidget(index++, createPostCard(post));
}

PostCard *ContentWidget::createPostCard(const Home::PostSummary &post)
{
    PostCardData data;
    data.id = post.id;
    data.title = post.title;
    data.date = displayDate(post.publishedAt);
    data.category = post.category.name;
    data.wordCount =
        post.wordCount >= 0 ? QStringLiteral("%1 字").arg(QLocale().toString(post.wordCount)) : QString();
    data.description = post.description;
    for (const Home::TaxonomyItem &tag : post.tags)
        data.tags.append(tag.name);
    data.pinned = post.pinned;
    data.encrypted = post.encrypted;
    data.hasCover = !post.coverUrl.isEmpty();
    data.coverUrl = QUrl(post.coverUrl);

    auto *card = new PostCard(data, _postContainer);
    card->setCompact(SizeManager::manager()->metrics().compactPostCards);
    return card;
}

void ContentWidget::updatePostStatus()
{
    const bool empty = _postLayout->count() <= 2;
    _statusLabel->setText(QStringLiteral("暂无文章"));
    _statusBar->setVisible(empty);
}

void ContentWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setPen(Qt::PenStyle::NoPen);
    painter.fillRect(rect().adjusted(0, _bannerOverlap, 0, 0), Palette::instance()[ColorRole::PageBg]);
}

void ContentWidget::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    _parcelLayout->setSpacing(metrics.gap);
    _parcelLayout->setContentsMargins(metrics.margin, 0, metrics.margin, metrics.gap);
    _bannerOverlap = metrics.bannerPanelOverlap;
    update();
    _leftBarLayout->setSpacing(metrics.gap);
    _leftSticky->contentLayout()->setSpacing(metrics.gap);
    _leftSticky->setStickyEnabled(!metrics.stacked);
    _profileCard->setCompact(metrics.stacked);
    for (auto *card : _postContainer->findChildren<PostCard *>(QString(), Qt::FindDirectChildrenOnly))
        card->setCompact(metrics.compactPostCards);
    for (QWidget *column : {_middleBar, _rightBar})
        column->layout()->setSpacing(metrics.gap);
    _postLayout->setSpacing(metrics.gap);
    _pagination->applyLayout(metrics);
    _leftBar->setVisible(metrics.leftVisible);
    _rightBar->setVisible(metrics.rightVisible);
    // Below lg, Shirone places the primary sidebar after the main content.
    _parcelLayout->setDirection(metrics.stacked ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    _parcelLayout->removeWidget(_leftBar);
    _parcelLayout->insertWidget(metrics.stacked ? 1 : 0, _leftBar);
    _leftBar->setSizePolicy(metrics.stacked ? QSizePolicy::Expanding : QSizePolicy::Fixed,
                            QSizePolicy::Preferred);
    _leftBar->setMinimumWidth(metrics.stacked ? 0 : UiMetrics::SidebarWidth);
    _leftBar->setMaximumWidth(metrics.stacked ? QWIDGETSIZE_MAX : UiMetrics::SidebarWidth);
    _rightBar->setFixedWidth(UiMetrics::SidebarWidth);
}

void ContentWidget::setScrollArea(QScrollArea *area)
{
    _leftSticky->setScrollArea(area);
}
