#pragma once

#include <QStringList>
#include <QUrl>

class QUrlQuery;

namespace Site
{
    enum class Kind
    {
        Ignore,
        Home,
        Post,
        Archive,
        Friends,
        Moments,
        Albums,
        Anime,
        Compass,
        Timeline,
        Projects,
        Devices,
        Games,
        Skills,
        About,
        External
    };

    struct CollectionState
    {
        QString query, selection;
        int page = 1;
        QString detail;
        bool operator==(const CollectionState &) const = default;
    };

    // 地址只包含可分享的状态。动态的追加批次、番剧的布局偏好留在页面内。
    struct CollectionRoute
    {
        Kind kind;
        const char *key;
        const char *filterKey = "tag";
        bool paginated = false;
        const char *detailKey = nullptr;
        bool searchable = true;

        bool usesTags() const;
        CollectionState read(const QUrl &url, const QStringList &tags) const;
        QUrl location(const CollectionState &state) const;
    };

    inline constexpr CollectionRoute Moments{Kind::Moments, "moments"};
    inline constexpr CollectionRoute Friends{Kind::Friends, "friends", "tag", true};
    inline constexpr CollectionRoute Albums{Kind::Albums, "albums", "tag", false, "album"};
    inline constexpr CollectionRoute Anime{Kind::Anime, "anime", "status", true};
    inline constexpr CollectionRoute Compass{Kind::Compass, "compass", "group"};
    inline constexpr CollectionRoute Timeline{Kind::Timeline, "timeline", "category", false, nullptr, false};
    inline constexpr CollectionRoute Projects{Kind::Projects, "projects", "category"};
    inline constexpr CollectionRoute Devices{Kind::Devices, "devices", "category"};
    inline constexpr CollectionRoute Games{Kind::Games, "games", "category"};
    inline constexpr CollectionRoute Skills{Kind::Skills, "skills", "category", false, nullptr, false};
    inline constexpr CollectionRoute About{Kind::About, "about", nullptr, false, nullptr, false};
    inline constexpr CollectionRoute Collections[] = {Moments, Friends, Albums, Anime, Compass, Timeline,
                                                       Projects, Devices, Games, Skills, About};

    bool validAlbumId(const QString &id);
    bool hasCollection(const QUrlQuery &query);
    QUrl browserLocation(QUrl entry, const QUrl &active);
} // namespace Site
