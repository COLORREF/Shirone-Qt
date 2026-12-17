//
// Created by TX on 2026/6/23.
//

#ifndef SHIRONE_QT_CONTENTWIDGET_H
#define SHIRONE_QT_CONTENTWIDGET_H
#include <QHash>
#include <QVariantAnimation>

#include <QWidget>

#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"

class QVBoxLayout;
class QHBoxLayout;
class QLabel;
class QWidget;
class ProfileCard;
class MusicPlayerCard;
class AnnouncementCard;
class CategoriesCard;
class SeriesCard;
class TagsCard;
class SiteStatsCard;
class CalendarCard;
class CategoryBar;
class PostCard;
class PostListWidget;
class Pagination;
class FooterBar;
class PageTexture;
class StickyRegion;
class QScrollArea;

// 首页视图：展示已加载的数据，直接处理分类选择和文章分页。
// 构造时接收已加载的完整配置，图片请求和更新由各卡片自行处理。
class ContentWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ContentWidget(const Home::HomeData &data, QWidget *parent = nullptr);

    void applyLayout(const ResponsiveLayout::Metrics &metrics);

    void setScrollArea(QScrollArea *area);

public slots:
    // 分类栏、侧栏和后续顶部导航共用这些入口。
    void showHome();
    void showArchive();
    void selectCategory(const QString &id);

signals:
    void pageChanged();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    void buildUi();
    void arrangeSidebar(const Home::HomeData &data);

    void connectInteractions();

    void applyHome(const Home::HomeData &data);

    void showPosts(const QString &categoryId, int number);
    bool gridFits() const;
    void layoutPosts();
    void switchPostLayout();
    void finishPostTransition();

    void updateAnnouncement(const Home::Announcement &announcement);

    void updateDirectory(const Home::HomeData &data);

    void updateStats(const Home::Stats &stats, const QStringList &order);

    void updateCategoryBar(const Home::HomeData &data);

    void createPostCards(const QVector<Home::PostSummary> &posts);

    PostCard *createPostCard(const Home::PostSummary &post);

    void updatePostStatus();

    QHBoxLayout *_contentLayout;
    QWidget *_parcel;
    QHBoxLayout *_parcelLayout;
    QWidget *_leftBar;
    QWidget *_middleBar;
    QWidget *_rightBar;

    QVBoxLayout *_leftBarLayout;
    StickyRegion *_leftSticky;
    ProfileCard *_profileCard = nullptr;
    bool _hasRight = false;
    Home::PostList _postList;
    AnnouncementCard *_announcementCard;
    CategoriesCard *_categoriesCard;
    SeriesCard *_seriesCard;
    TagsCard *_tagsCard;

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

    // 空键对应全部文章，分类索引复用同一批由 _postContainer 持有的卡片。
    QHash<QString, QList<PostCard *>> _cardsByCategory;
    QList<PostCard *> _visibleCards;
    bool _compact = false;
    int _bannerOverlap = 0;
};

#endif // SHIRONE_QT_CONTENTWIDGET_H
