#include "CollectionData.h"

namespace CollectionData
{
    UiMetrics::IconKind iconKind(const QString &name)
    {
        const auto suffix = "/" + name.section(':', -1);
        for (int i = 0; i < int(UiMetrics::IconPaths.size()); ++i)
            if (QLatin1StringView(UiMetrics::IconPaths[i]).endsWith(suffix))
                return static_cast<UiMetrics::IconKind>(i);
        return UiMetrics::IconKind::Count;
    }

    void readCollection(Home::Collection &collection, const QJsonObject &data, const QString &filters)
    {
        collection.title = data["title"].toString();
        collection.description = data["description"].toString();
        collection.pageSize = qMax(1, data["page_size"].toInt(collection.pageSize));
        collection.tags = data[filters].toVariant().toStringList();
    }

    template <typename Item, typename Parse>
    static Home::Catalog<Item> catalog(const QJsonObject &data, Parse parse)
    {
        Home::Catalog<Item> result;
        readCollection(result, data);
        result.enabled = data["enabled"].toBool(true);
        for (const auto &value: data["categories"].toArray())
        {
            const auto row = value.toObject();
            result.categories.append({row["key"].toString(), row["label"].toString(), iconKind(row["icon"].toString())});
        }
        for (const auto &value: data["items"].toArray())
        {
            const auto row = value.toObject();
            auto &item = result.items.emplaceBack();
            item.category = row["category"].toString();
            item.icon = iconKind(row["icon"].toString());
            parse(item, row);
        }
        return result;
    }

    Home::Timeline timeline(const QJsonObject &data)
    {
        return catalog<Home::TimelineItem>(data, [](auto &item, const QJsonObject &row) {
            item.title = row["title"].toString();
            item.date = row["date"].toString();
            item.subtitle = row["subtitle"].toString();
            item.location = row["location"].toString();
            item.description = row["description"].toString();
            item.highlights = row["highlights"].toVariant().toStringList();
            item.tags = row["tags"].toVariant().toStringList();
            item.featured = row["featured"].toBool();
            for (const auto &value: row["links"].toArray())
            {
                const auto link = value.toObject();
                item.links.append({link["label"].toString(), QUrl(link["url"].toString()), iconKind(link["icon"].toString())});
            }
        });
    }

    Home::Projects projects(const QJsonObject &data)
    {
        return catalog<Home::Project>(data, [](auto &item, const QJsonObject &row) {
            item.key = row["key"].toString();
            item.title = row["title"].toString();
            item.summary = row["summary"].toString();
            item.phase = row["phase"].toString();
            item.technologies = row["technologies"].toVariant().toStringList();
            item.coverUrl = row["cover_url"].toString();
            item.coverAlt = row["cover_alt"].toString();
            item.featured = row["featured"].toBool();
            item.website = QUrl(row["website"].toString());
            item.repository = QUrl(row["repository"].toString());
            item.year = row["year"].toString();
        });
    }

    Home::Devices devices(const QJsonObject &data)
    {
        return catalog<Home::Device>(data, [](auto &item, const QJsonObject &row) {
            item.id = row["id"].toString();
            item.name = row["name"].toString();
            item.brand = row["brand"].toString();
            item.status = row["status"].toString();
            item.specs = row["specs"].toString();
            for (const auto &value: row["spec_details"].toArray())
            {
                const auto spec = value.toObject();
                item.specDetails.append({spec["key"].toString(), spec["label"].toString(), spec["value"].toString()});
            }
            item.description = row["description"].toString();
            item.imageUrl = row["image_url"].toString();
            item.link = QUrl(row["link"].toString());
            item.featured = row["featured"].toBool();
            item.year = row["year"].toString();
        });
    }

    Home::Games games(const QJsonObject &data)
    {
        return catalog<Home::Game>(data, [](auto &item, const QJsonObject &row) {
            item.id = row["id"].toString();
            item.name = row["name"].toString();
            item.developer = row["developer"].toString();
            item.status = row["status"].toString();
            item.coverUrl = row["cover_url"].toString();
            item.rating = row["rating"].toDouble(-1);
            item.hours = row["hours"].toDouble(-1);
            item.platform = row["platform"].toString();
            item.year = row["year"].toString();
            item.tags = row["tags"].toVariant().toStringList();
            item.description = row["description"].toString();
            item.link = QUrl(row["link"].toString());
            item.featured = row["featured"].toBool();
        });
    }

    Home::Skills skills(const QJsonObject &data)
    {
        return catalog<Home::Skill>(data, [](auto &item, const QJsonObject &row) {
            item.name = row["name"].toString();
            item.description = row["description"].toString();
            item.level = row["level"].toString();
        });
    }
} // namespace CollectionData
