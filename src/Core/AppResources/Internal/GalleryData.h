#pragma once

#include "Core/Home/HomeTypes.h"
#include <QJsonObject>

namespace GalleryData
{
    Home::Photo photo(const QJsonObject &item);
    Home::Album album(const QJsonObject &item);
    std::optional<Home::AlbumDetail> detail(const QString &id, const QJsonObject &data);
} // namespace GalleryData
