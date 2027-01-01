#pragma once

#include "Core/Home/HomeTypes.h"
#include <QJsonObject>

namespace CollectionData
{
    UiMetrics::IconKind iconKind(const QString &name);
    void readCollection(Home::Collection &collection, const QJsonObject &data, const QString &filters = "tags");
    Home::Timeline timeline(const QJsonObject &data);
    Home::Projects projects(const QJsonObject &data);
    Home::Devices devices(const QJsonObject &data);
    Home::Games games(const QJsonObject &data);
    Home::Skills skills(const QJsonObject &data);
} // namespace CollectionData
