#ifndef SHIRONE_QT_CONFIGMANAGER_H
#define SHIRONE_QT_CONFIGMANAGER_H

#include "../AppResourceTypes.h"
#include "Core/UiFont.h"
#include "Core/Home/HomeTypes.h"
#include "Core/ResourcePath.h"
#include <QJsonDocument>
#include <QObject>

class ConfigManager final : public QObject
{
    Q_OBJECT

public:
    static ConfigManager &instance();

    void initialize(const QUrl &baseUrl);

    [[nodiscard]] const Home::HomeData &home() const
    {
        return _home;
    }

    [[nodiscard]] const QList<QUrl> &bannerImages(bool mobile, bool dark) const;

    [[nodiscard]] const QList<QUrl> &fonts() const
    {
        return _fonts;
    }

    const UiFont::Families &families() const
    {
        return _families;
    }

signals:
    void ready();

    void failed();

private:
    ConfigManager();

    void applyConfig(ResourcePath::Server::ConfigId id, const QJsonDocument &json);

    Home::HomeData _home;
    BannerSources _banner;
    QList<QUrl> _fonts;
    UiFont::Families _families;
    int _pending = 0;
};

#endif // SHIRONE_QT_CONFIGMANAGER_H
