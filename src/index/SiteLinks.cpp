#include "SiteLinks.h"
#include <QUrlQuery>

namespace
{
    QHash<QString, QString> indexItems(const QVector<Home::TaxonomyItem> &items)
    {
        QHash<QString, QString> result;
        for (const auto &item: items)
        {
            result.insert(item.name, item.id);
            result.insert(item.id, item.id);
        }
        return result;
    }
} // namespace

SiteLinks::SiteLinks(const Home::HomeData &data) :
    _categories(indexItems(data.categories)),
    _tags(indexItems(data.tags)),
    _series(indexItems(data.series))
{
    if (!data.albums.enabled)
        _disabledCollections.insert(Kind::Albums);
    if (!data.anime.enabled)
        _disabledCollections.insert(Kind::Anime);
    if (!data.compass.enabled)
        _disabledCollections.insert(Kind::Compass);
    if (!data.timeline.enabled)
        _disabledCollections.insert(Kind::Timeline);
    if (!data.projects.enabled)
        _disabledCollections.insert(Kind::Projects);
    if (!data.devices.enabled)
        _disabledCollections.insert(Kind::Devices);
    if (!data.games.enabled)
        _disabledCollections.insert(Kind::Games);
    if (!data.skills.enabled)
        _disabledCollections.insert(Kind::Skills);
    if (!data.about.enabled)
        _disabledCollections.insert(Kind::About);
    for (const auto &post: data.posts)
        _posts.insert(post.id);
}

SiteLinks::Target SiteLinks::resolve(const QUrl &link, const QUrl &base) const
{
    if (!link.isValid())
        return {};
    auto url = base.resolved(link);
    const auto scheme = url.scheme();
    if (scheme == "mailto")
        return {Kind::External, {}, {}, url};
    if ((scheme != "https" && scheme != "http") || url.host().isEmpty())
        return {};

    // 站点可能挂载在子目录下。只把站点根路径和自身部署前缀内的地址当作路由。
    auto path = url.path(QUrl::FullyDecoded);
    const auto prefix = base.path(QUrl::FullyDecoded);
    if (scheme != base.scheme() || url.authority() != base.authority())
        return {Kind::External, {}, {}, url};
    if (path.startsWith(prefix))
        path.remove(0, prefix.size());
    else if (link.isRelative() && link.authority().isEmpty())
    {
        path.remove(0, 1);
        url.setPath(prefix + path, QUrl::DecodedMode);
    }
    else
        return {Kind::External, {}, {}, url};
    if (path.endsWith('/'))
        path.chop(1);

    const QUrlQuery query(url);
    auto value = [&](const QString &key) { return query.queryItemValue(key, QUrl::FullyDecoded); };
    auto post = [&](const QString &id) -> Target { return _posts.contains(id) ? Target{Kind::Post, id} : Target{}; };
    const bool entry = path.isEmpty() || path == "index.html";
    if (entry && query.hasQueryItem("post"))
        return post(value("post"));
    for (const auto &route: Site::Collections)
    {
        const bool albumPath = route.detailKey && path.startsWith(QString::fromLatin1(route.key) + "/");
        if (path != route.key && !albumPath && !(entry && query.hasQueryItem(route.key)))
            continue;
        if (!enabled(route.kind))
            return {};
        if (route.detailKey && (albumPath || query.hasQueryItem(route.detailKey)))
        {
            // 隐藏相册不在索引中。只允许单段 ID 用作静态详情文件名。
            const auto id = albumPath ? path.section('/', 1) : value(route.detailKey);
            if (!Site::validAlbumId(id))
                return {};
            auto params = query;
            params.removeAllQueryItems(route.detailKey);
            params.addQueryItem(route.detailKey, id);
            url.setQuery(params);
        }
        // 浏览器的表单查询用 + 表示空格，QUrlQuery 则把 + 当作字面量。保留已编码的 %2B。
        url.setQuery(url.query(QUrl::FullyEncoded).replace('+', "%20"));
        return {route.kind, {}, {}, url};
    }
    if (entry)
        return {Kind::Home};

    const auto section = path.section('/', 0, 0);
    const auto name = path.section('/', 1);
    auto archive = [](View index, View detail, const auto &items, const QString &key) -> Target {
        if (key.isEmpty())
            return {Kind::Archive, {}, index};
        const auto id = items.value(key.normalized(QString::NormalizationForm_C));
        return id.isEmpty() ? Target{} : Target{Kind::Archive, id, detail};
    };
    if (path == "archive")
    {
        if (query.hasQueryItem("tag"))
            return archive(View::Tags, View::Tag, _tags, value("tag"));
        if (query.hasQueryItem("category") || value("uncategorized") == "true")
            return archive(View::Categories, View::Category, _categories,
                           value("uncategorized") == "true" ? QStringLiteral("未分类") : value("category"));
        return {Kind::Archive};
    }
    if (section == "categories")
        return archive(View::Categories, View::Category, _categories, name);
    if (section == "tags")
        return archive(View::Tags, View::Tag, _tags, name);
    if (section == "series")
        return archive(View::SeriesIndex, View::Series, _series, name);

    auto id = section == "posts" ? name : path;
    const bool source = id.endsWith(".md") || id.endsWith(".mdx");
    if (source)
    {
        id.truncate(id.lastIndexOf('.'));
        if (id.endsWith("/index"))
            id.chop(6);
    }
    if (source || section == "posts" || _posts.contains(id))
        return post(id);
    return {Kind::External, {}, {}, url};
}
