#include "CollectionRoute.h"
#include <QRegularExpression>
#include <QUrlQuery>

namespace Site
{
    bool CollectionRoute::usesTags() const
    {
        return QLatin1StringView(filterKey) == "tag";
    }

    CollectionState CollectionRoute::read(const QUrl &url, const QStringList &tags) const
    {
        const QUrlQuery query(url);
        const auto value = [&](const char *name) { return query.queryItemValue(name, QUrl::FullyDecoded); };
        CollectionState state;
        if (searchable)
            state.query = value("q");
        if (filterKey)
            state.selection = value(filterKey);
        // 不存在的标签回退到全部。明确指定的状态和分组依旧按原值匹配。
        if (usesTags() && !tags.contains(state.selection))
            state.selection.clear();
        if (paginated)
            state.page = qMax(1, value("page").toInt());
        if (detailKey)
            state.detail = value(detailKey);
        return state;
    }

    QUrl CollectionRoute::location(const CollectionState &state) const
    {
        QUrl url(QStringLiteral("/") + key + "/");
        QUrlQuery query;
        auto add = [&](const char *name, const QString &value) {
            if (name && !value.isEmpty())
                query.addQueryItem(name, QString::fromLatin1(QUrl::toPercentEncoding(value)));
        };
        if (searchable)
            add("q", state.query);
        add(filterKey, state.selection);
        add(detailKey, state.detail);
        if (paginated && state.page > 1)
            add("page", QString::number(state.page));
        url.setQuery(query);
        return url;
    }

    bool validAlbumId(const QString &id)
    {
        static const QRegularExpression validId(QStringLiteral(R"(\A[A-Za-z0-9][A-Za-z0-9_-]*\z)"));
        return validId.match(id).hasMatch();
    }

    bool hasCollection(const QUrlQuery &query)
    {
        for (const auto &route: Collections)
            if (query.hasQueryItem(route.key))
                return true;
        return false;
    }

    QUrl browserLocation(QUrl entry, const QUrl &active)
    {
        const auto section = active.path().section('/', 1, 1);
        QUrlQuery query(entry);
        bool collection = false, changed = false;
        for (const auto &route: Collections)
        {
            if (section != route.key && !query.hasQueryItem(route.key))
                continue;
            changed = true;
            if (section == route.key)
                collection = true;
            if (route.filterKey)
                query.removeAllQueryItems(route.filterKey);
            if (route.detailKey)
                query.removeAllQueryItems(route.detailKey);
            query.removeAllQueryItems(route.key);
        }
        if (!changed)
            return entry;
        // 清理旧版链接的通用条件，保留静态入口路径和无关参数。
        for (const auto *key: {"q", "tag", "page"})
            query.removeAllQueryItems(key);
        if (collection)
        {
            entry.setFragment({});
            query.removeAllQueryItems("post");
            query.addQueryItem(section, "1");
            for (const auto &item: QUrlQuery(active).queryItems(QUrl::FullyEncoded))
                query.addQueryItem(item.first, item.second);
        }
        entry.setQuery(query);
        return entry;
    }
} // namespace Site
