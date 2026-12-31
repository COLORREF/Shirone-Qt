//
// Created by TX on 2026/6/23.
//

#ifndef SHIRONE_QT_CONTENTWIDGET_H
#define SHIRONE_QT_CONTENTWIDGET_H
#include "SiteLinks.h"
#include <QHash>
#include <QVariantAnimation>

#include <QWidget>

#include "Core/Home/HomeTypes.h"
#include "Widgets/ArchivePage/ArchivePage.h"
#include "Core/SizeManager/ResponsiveLayout.h"

class QVBoxLayout;
class QHBoxLayout;
class QLabel;
class QWidget;
class ProfileCard;
class MusicPlayerCard;
class AnnouncementCard;
class DirectoryCard;
class SiteStatsCard;
class CalendarCard;
class CategoryBar;
class PostCard;
class ArticlePage;
class CollectionPage;
class ReadingControls;
class PostListWidget;
class Pagination;
class FooterBar;
class PageTexture;
class StickyRegion;
class QScrollArea;

// 站点内容区负责页面导航、侧栏编排和分页。资源请求和内容绘制由各页面自行处理。
class ContentWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ContentWidget(const Home::HomeData &data, QWidget *parent = nullptr);

    void applyLayout(const ResponsiveLayout::Metrics &metrics);

    void setScrollArea(QScrollArea *area);
    void setScrolling(bool active);
    bool reading() const;
    void leaveReading();
    [[nodiscard]] const Home::PostSummary *currentArticle() const;

public slots:
    // 分类栏、侧栏和后续顶部导航共用这些入口。
    void openLink(const QUrl &url);
    void showHome();
    void showArchive();
    void showPost(const QString &id, const QString &anchor = {});
    void selectCategory(const QString &id);

signals:
    void readingChanged();
    void pageChanged();
    void scrollRequested(int y);
    void activeLinkChanged(const QUrl &url);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    void buildUi(const Home::HomeData &data);
    enum class ScrollPolicy
    {
        Preserve,
        Top
    };
    void navigateHome(int number, ScrollPolicy scroll);
    void navigateArchive(ArchivePage::View view, const QString &id = {}, ScrollPolicy scroll = ScrollPolicy::Top);
    ScrollPolicy _pendingScroll = ScrollPolicy::Preserve;
    void placeFooter();
    void updateCategoryBar();
    TransitionStackedWidget *_pages = nullptr;
    ArchivePage *_archive = nullptr;
    ArticlePage *_article = nullptr;
    CollectionPage *_friends = nullptr;
    CollectionPage *_moments = nullptr;
    bool _stacked = false;
    void arrangeSidebar(const Home::HomeData &data);

    void connectInteractions();

    void applyHome(const Home::HomeData &data);

    void showPosts(int number);
    bool gridFits() const;
    void layoutPosts();
    void switchPostLayout();
    void finishPostTransition();

    void updateStats(const Home::Stats &stats, const QStringList &order, QDate today);

    void createPostCards(const QVector<Home::PostSummary> &posts);

    PostCard *createPostCard(const Home::PostSummary &post);

    void updatePostStatus();

    SiteLinks _links;
    QHBoxLayout *_contentLayout;
    QWidget *_parcel;
    QHBoxLayout *_parcelLayout;
    QWidget *_leftBar;
    QWidget *_middleBar;
    QWidget *_rightBar;

    QVBoxLayout *_leftBarLayout;
    StickyRegion *_leftSticky;
    StickyRegion *_tocRegion;
    QList<QWidget *> _hiddenOnArticle;
    ProfileCard *_profileCard = nullptr;
    ReadingControls *_controls = nullptr;
    bool _hasLeft = false;
    bool _hasRight = false;
    Home::PostList _postList;
    AnnouncementCard *_announcementCard;
    DirectoryCard *_categoriesCard;
    DirectoryCard *_seriesCard;
    DirectoryCard *_tagsCard;

    CategoryBar *_categoryBar;
    QWidget *_statusBar = nullptr;
    QLabel *_statusLabel = nullptr;
    PostListWidget *_postContainer = nullptr;
    QVBoxLayout *_postLayout = nullptr;
    Pagination *_pagination = nullptr;
    FooterBar *_footer;
    PageTexture *_texture;
    QHBoxLayout *_grid = nullptr;
    struct PostMove
    {
        PostCard *card;
        QPoint start;
        QPoint end;
    };
    QList<PostMove> _postMoves;
    QVariantAnimation _postTransition;
    SiteStatsCard *_statsCard;
    CalendarCard *_calendarCard;

    QList<PostCard *> _cards;
    QList<PostCard *> _visibleCards;
    bool _compact = false;
    int _bannerOverlap = 0;
};

#endif // SHIRONE_QT_CONTENTWIDGET_H
