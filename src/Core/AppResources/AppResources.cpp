#include "AppResources.h"
#include "Internal/ConfigManager.h"
#include "Internal/FontManager.h"
#include "Internal/GalleryData.h"
#include "Internal/ImageManager.h"
#include "Core/Home/CollectionRoute.h"
#include "Core/NetworkManager/NetworkManager.h"
#include <QJsonDocument>
#include <QCoreApplication>
#include <utility>

AppResources &AppResources::instance()
{
    static auto *resources = new AppResources;
    return *resources;
}

void AppResources::initialize(const QUrl &baseUrl)
{
    if (_state != InitializationState::Idle && _state != InitializationState::Failed)
        return;
    _baseUrl = baseUrl;
    _state = InitializationState::LoadingConfigs;
    ConfigManager::instance().initialize(_baseUrl);
}

const Home::HomeData &AppResources::home() const
{
    return ConfigManager::instance().home();
}

const QList<QUrl> &AppResources::bannerImages(bool mobile, bool dark) const
{
    return ConfigManager::instance().bannerImages(mobile, dark);
}

void AppResources::requestImage(const QUrl &url, QObject *requester, int timeoutMs)
{
    ImageManager::instance().requestImage(resourceUrl(url), requester, timeoutMs);
}

QObject *AppResources::loadImage(const QUrl &url, QObject *context,
                                 std::function<void(const QImage &, const QByteArray &)> ready)
{
    if (!context)
        return nullptr;
    auto *request = new QObject(context);
    connect(this, &AppResources::imageReady, request,
            [request, ready = std::move(ready)](QObject *owner, const QUrl &, const QImage &image,
                                                const QByteArray &animation) {
                if (owner != request)
                    return;
                request->deleteLater();
                ready(image, animation);
            });
    requestImage(url, request);
    return request;
}

void AppResources::requestJson(const QUrl &url, QObject *requester, std::function<void(const QJsonObject &)> ready)
{
    NetworkManager::instance().get(resourceUrl(url), requester, [ready = std::move(ready)](const QByteArray &bytes) {
        ready(QJsonDocument::fromJson(bytes).object());
    });
}

void AppResources::requestAlbum(const QString &id, QObject *requester,
                                std::function<void(const std::optional<Home::AlbumDetail> &)> ready)
{
    if (!Site::validAlbumId(id))
        return ready(std::nullopt);
    requestJson(QUrl("config/albums/" + id + ".json"), requester,
                [id, ready = std::move(ready)](const QJsonObject &data) { ready(GalleryData::detail(id, data)); });
}

AppResources::AppResources() :
    QObject(qApp)
{
    auto &config = ConfigManager::instance();
    auto &fonts = FontManager::instance();
    auto &images = ImageManager::instance();
    connect(&config, &ConfigManager::ready, this, &AppResources::onConfigReady);
    connect(&config, &ConfigManager::failed, this, &AppResources::onInitializationFailed);
    connect(&fonts, &FontManager::ready, this, &AppResources::onFontsReady);
    connect(&fonts, &FontManager::failed, this, &AppResources::onInitializationFailed);
    connect(&images, &ImageManager::imageReady, this, &AppResources::imageReady);
}

void AppResources::onConfigReady()
{
    _state = InitializationState::LoadingFonts;
    const auto &config = ConfigManager::instance();
    UiFont::families = config.families();
    FontManager::instance().initialize(_baseUrl, config.fonts());
}

void AppResources::onFontsReady()
{
    _state = InitializationState::Ready;
    emit ready();
}

void AppResources::onInitializationFailed(const QString &file)
{
    _state = InitializationState::Failed;
    emit failed(file);
}
