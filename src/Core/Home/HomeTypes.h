//
// 首页数据类型
//
// 首页的纯数据类型；JSON 解析由 AppResources 完成，控件接收结构化数据。
// null 语义用哨兵表达（-1 表示无字数，无效 QDateTime 表示无时间），
// 调用方无需层层判空。
//

#ifndef SHIRONE_QT_HOMETYPES_H
#define SHIRONE_QT_HOMETYPES_H

#include "Core/Defs.h"
#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>
#include <optional>

namespace Home
{
    struct TaxonomyItem
    {
        QString id;
        QString name;
        int count = 0;
    };

    struct License
    {
        bool enabled = true;
        QString name, url, author, authorUrl, source;
    };

    struct ArticleOptions
    {
        License license;
        bool share = true;
        bool includeCover = true;
        int minimumAgeDays = 90; // -1 表示关闭
    };

    struct ReadingLinks
    {
        QString previous, next;
        QStringList related, random;
    };

    struct PostSummary
    {
        QString id;
        QString title;
        QString description;
        QDateTime publishedAt;
        QDateTime updatedAt; // 无效表示 null
        TaxonomyItem category;
        QVector<TaxonomyItem> tags;
        QString seriesId;
        int wordCount = -1; // -1 表示 null（加密或未统计）
        bool pinned = false;
        bool encrypted = false;
        QString coverUrl; // 空表示无封面
        QString bodyUrl; // 公开正文按需下载，不参与启动配置加载
        ReadingLinks reading;
        std::optional<License> license;
    };

    struct ArchiveGroup
    {
        QString name;
        QStringList posts;
    };

    struct Archive
    {
        QVector<ArchiveGroup> years, categories, tags;
    };

    struct Stats
    {
        int posts = 0;
        int moments = 0;
        int categories = 0;
        int tags = 0;
        int series = 0;
        int words = 0;
        int runningDays = 0;
        QString lastActivity; // 部署时生成的日期显示文本
    };

    struct NavLink
    {
        QString label;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count; // 无图标
        QUrl url;
        QList<NavLink> children;
    };

    struct TopBar
    {
        QString title;
        QString subtitle;
        bool centered = true;
        QString search;
        QString settings;
        QString theme;
        QString lightLabel;
        QString darkLabel;
        QString systemLabel;
        QList<NavLink> links;
    };

    struct DisplayOptions
    {
        int hue = UiMetrics::ThemeColors::DefaultHue;
        QString style = "tonalSpot";
        QString spec = "2025";
        bool banner = true;
        bool grid = false;
        QString texture = "starlight";
        qreal textureScale = 1.;
        qreal textureOpacity = UiMetrics::Display::TextureOpacity;
        bool reduceMotion = false;
        bool operator==(const DisplayOptions &) const = default;
    };

    struct Footer
    {
        QString copyright;
        QStringList links;
        QString prefix;
        QStringList poweredBy;
        QString suffix;
        QString versionLabel;
        QString version;
    };

    struct HomeText
    {
        QString title;
        QStringList subtitles;
    };

    struct Friend
    {
        QString title, description, host, avatarUrl;
        QUrl url;
        QStringList tags;
    };

    struct Category
    {
        QString key, label;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
    };

    struct Collection
    {
        QString title, description;
        int pageSize = 12;
        QStringList tags;
        QVector<Category> categories;
    };

    struct TimelineLink
    {
        QString label;
        QUrl url;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
    };

    struct TimelineItem
    {
        QString title, date, category, subtitle, location, description;
        QStringList highlights, tags;
        QVector<TimelineLink> links;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
        bool featured = false;
    };

    struct Project
    {
        QString key, title, summary, category, phase;
        QStringList technologies;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
        QString coverUrl, coverAlt;
        bool featured = false;
        QUrl website, repository;
        QString year;
    };

    struct DeviceSpec
    {
        QString key, label, value;
    };

    struct Device
    {
        QString id, name, brand, category, status, specs;
        QVector<DeviceSpec> specDetails;
        QString description, imageUrl;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
        QUrl link;
        bool featured = false;
        QString year;
    };

    struct Game
    {
        QString id, name, developer, category, status, coverUrl;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
        double rating = -1, hours = -1;
        QString platform, year;
        QStringList tags;
        QString description;
        QUrl link;
        bool featured = false;
    };

    struct Skill
    {
        QString name, description, category, level;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
    };

    template <typename Item> struct Catalog : Collection
    {
        bool enabled = true;
        QVector<Item> items;
    };
    using Timeline = Catalog<TimelineItem>;
    using Projects = Catalog<Project>;
    using Devices = Catalog<Device>;
    using Games = Catalog<Game>;
    using Skills = Catalog<Skill>;

    struct About
    {
        bool enabled = true;
        QString title, description;
        QJsonArray blocks;
    };

    struct Friends : Collection
    {
        QVector<Friend> items;
    };

    struct Photo
    {
        QString url, thumbnail, alt;
        QSize size;
    };

    struct Moment
    {
        QString id;
        QDateTime publishedAt;
        bool pinned = false;
        QString location;
        UiMetrics::IconKind mood = UiMetrics::IconKind::Count;
        QStringList tags;
        QString text;
        QJsonArray blocks;
        QVector<Photo> images;
    };

    struct Moments : Collection
    {
        QVector<Moment> items;
    };

    struct Album
    {
        QString id, title, description, date, location, coverUrl;
        QStringList tags;
        int photoCount = 0;
        bool isProtected = false;
    };

    struct AlbumDetail
    {
        Album album;
        QVector<Photo> photos;
        bool masonry = false;
        int columns = 3;
    };

    struct Albums : Collection
    {
        bool enabled = true;
        QVector<Album> items;
    };

    struct AnimeItem
    {
        QString title, coverUrl, status, description, year, studio;
        QUrl url;
        double rating = 0;
        int watched = 0, total = 0;
        QStringList genres;
    };

    struct Anime : Collection
    {
        bool enabled = true;
        QVector<AnimeItem> items;
    };

    struct CompassEntry
    {
        QString label, note, host, imageUrl;
        QUrl url;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
    };

    struct CompassGroup
    {
        QString key, name, blurb;
        UiMetrics::IconKind icon = UiMetrics::IconKind::Count;
        QVector<CompassEntry> entries;
    };

    struct Compass : Collection
    {
        bool enabled = true;
        QVector<CompassGroup> groups;
    };

    struct Profile
    {
        QString name;
        QString bio;
        QString avatarUrl;
        QString drawerIllustration;
        QList<NavLink> links;
    };

    struct Announcement
    {
        QString id;
        QString title;
        QString text;
        bool enabled = false;
        bool closable = true;
        bool hasAction = false;
        QString actionLabel;
        QString actionUrl;
        bool actionExternal = false;
    };

    struct MusicTrack
    {
        QString id;
        QString title;
        QString artist;
        QString coverUrl;
        int durationSeconds = -1; // -1 表示未知时长
        QString audioUrl;
    };

    struct Music
    {
        bool enabled = false;
        QString defaultTrackId;
        double defaultVolume = ResourceDefaults::MusicVolume;
        QString defaultMode = QStringLiteral("sequence");
        QVector<MusicTrack> tracks;
    };

    struct CalendarDay
    {
        QDate date;
        int count = 0;
    };

    struct PostList
    {
        int pageSize = UiMetrics::Pagination::PageSize;
        bool cover = true;
        bool coverLeft = false;
        bool date = true;
        bool category = true;
        bool wordCount = true;
        bool description = true;
        bool tags = true;
    };

    struct Sidebar
    {
        QStringList left{"profile", "music", "announcement"};
        QStringList sticky{"categories", "series", "tags"};
        QStringList right{"stats", "calendar"};
        QStringList statistics{"posts",  "moments", "categories",   "tags",
                               "series", "words",   "running_days", "last_activity"};
        int categoryLimit = UiMetrics::Sidebar::CategoryLimit;
        int seriesLimit = UiMetrics::Sidebar::CategoryLimit;
        int tagLimit = UiMetrics::Sidebar::TagLimit;
    };

    struct HomeData
    {
        QUrl resourceBase;
        QString timezone;
        QDate today;
        HomeText homeText;
        TopBar topBar;
        Footer footer;
        Friends friends;
        Moments moments;
        Albums albums;
        Anime anime;
        Compass compass;
        Timeline timeline;
        Projects projects;
        Devices devices;
        Games games;
        Skills skills;
        About about;
        DisplayOptions display;
        QString themeMode = "system";
        PostList postList;
        ArticleOptions article;
        Sidebar sidebar;
        Profile profile;
        Announcement announcement;
        bool hasAnnouncement = false;
        Music music;
        QVector<TaxonomyItem> categories;
        QVector<TaxonomyItem> tags;
        QVector<TaxonomyItem> series;
        Stats stats;
        QVector<PostSummary> posts;
        Archive archive;
        QVector<CalendarDay> calendarDays;
    };
} // namespace Home

#endif // SHIRONE_QT_HOMETYPES_H
