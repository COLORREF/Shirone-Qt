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

    [[nodiscard]] const QStringList &fonts() const
    {
        return _fonts;
    }

    const UiFont::Families &families() const
    {
        return _families;
    }

signals:
    void ready();

    void failed(const QString &file);

private:
    ConfigManager();

    void applyConfig(ResourcePath::Server::ConfigId id, const QJsonDocument &json);

    Home::HomeData _home;
    BannerSources _banner;
    QStringList _fonts;
    UiFont::Families _families;
};

#endif // SHIRONE_QT_CONFIGMANAGER_H
