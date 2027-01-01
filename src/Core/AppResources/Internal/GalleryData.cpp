#include "GalleryData.h"
#include <QJsonArray>

Home::Photo GalleryData::photo(const QJsonObject &photo)
{
    return {photo["url"].toString(),
            photo["thumbnail"].toString(),
            photo["alt"].toString(),
            {photo["width"].toInt(), photo["height"].toInt()}};
}

Home::Album GalleryData::album(const QJsonObject &item)
{
    return {item["id"].toString(),
            item["title"].toString(),
            item["description"].toString(),
            item["date"].toString(),
            item["location"].toString(),
            item["cover_url"].toString(),
            item["tags"].toVariant().toStringList(),
            item["photo_count"].toInt(),
            item["protected"].toBool()};
}

std::optional<Home::AlbumDetail> GalleryData::detail(const QString &id, const QJsonObject &data)
{
    if (data["id"] != id)
        return std::nullopt;
    Home::AlbumDetail result;
    result.album = album(data);
    if (result.album.isProtected)
        return result;
    if (!data["photos"].isArray())
        return std::nullopt;
    result.masonry = data["layout"] == "masonry";
    result.columns = qBound(2, data["columns"].toInt(3), 4);
    const auto list = data["photos"].toArray();
    result.photos.reserve(list.size());
    for (const auto &entry: list)
        result.photos.append(photo(entry.toObject()));
    return result;
}
