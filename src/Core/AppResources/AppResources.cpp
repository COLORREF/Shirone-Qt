#include "Core/Defs.h"
#include "AppResources.h"
#include "Core/ResourceManager/ResourceManager.h"
#include <QApplication>
#include <QDebug>
#include <QFontDatabase>
#include <QFontInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#if QT_CONFIG(thread)
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <private/qguiapplication_p.h>
#include <qpa/qplatformintegration.h>
#endif

namespace
{
    using ResourcePath::Server::ConfigId;

    void parseHomeSection(ConfigId id, const QJsonDocument &json, Home::HomeData *data)
    {
        const auto o = json.object();
        switch (id)
        {
            case ConfigId::home_text: {
                data->homeText.title = o["title"].toString();
                data->homeText.subtitles.clear();
                for (const auto &text: o["subtitles"].toArray())
                    data->homeText.subtitles.append(text.toString());
                data->timezone = o["timezone"].toString("Asia/Shanghai");
                data->today = QDate::fromString(o["today"].toString(), Qt::ISODate);
                break;
            }
            case ConfigId::profile: {
                data->profile = {o["name"].toString(), o["bio"].toString(), o["avatar_url"].toString()};
                break;
            }
            case ConfigId::announcement: {
                auto &a = data->announcement;
                a.id = o["id"].toString();
                a.title = o["title"].toString();
                a.text = o["text"].toString();
                a.enabled = o["enabled"].toBool();
                a.closable = o["closable"].toBool(true);
                a.actionLabel = o["action_label"].toString();
                a.actionUrl = o["action_url"].toString();
                a.actionExternal = o["action_external"].toBool();
                a.hasAction = !a.actionUrl.isEmpty();
                data->hasAnnouncement = a.enabled;
                break;
            }
            case ConfigId::music: {
                auto &m = data->music;
                m.tracks.clear();
                m.enabled = o["enabled"].toBool();
                m.defaultTrackId = o["default_track_id"].toString();
                m.defaultVolume = o["default_volume"].toDouble(ResourceDefaults::MusicVolume);
                m.defaultMode = o["default_mode"].toString("sequence");
                for (const auto &value: o["tracks"].toArray())
                {
                    const auto t = value.toObject();
                    m.tracks.append({t["id"].toString(), t["title"].toString(), t["artist"].toString(),
                                     t["cover_url"].toString(), t["duration_seconds"].toInt(-1)});
                }
                break;
            }
            case ConfigId::categories:
            case ConfigId::series:
            case ConfigId::tags: {
                auto &items = id == ConfigId::categories ? data->categories
                              : id == ConfigId::series   ? data->series
                                                         : data->tags;
                items.clear();
                for (const auto &value: json.array())
                {
                    const auto t = value.toObject();
                    items.append({t["id"].toString(), t["name"].toString(), t["count"].toInt()});
                }
                break;
            }
            case ConfigId::stats: {
                auto &s = data->stats;
                s.posts = o["posts"].toInt();
                s.moments = o["moments"].toInt();
                s.categories = o["categories"].toInt();
                s.tags = o["tags"].toInt();
                s.series = o["series"].toInt();
                s.words = o["words"].toInt();
                s.runningDays = o["running_days"].toInt();
                s.lastActivity = o["last_activity"].toString(QStringLiteral("—"));
                break;
            }
            case ConfigId::calendar: {
                data->calendarDays.clear();
                for (const auto &value: json.array())
                {
                    const auto day = value.toObject();
                    data->calendarDays.append(
                        {QDate::fromString(day["date"].toString(), Qt::ISODate), day["count"].toInt()});
                }
                break;
            }
            case ConfigId::posts: {
                data->posts.clear();
                for (const auto &value: json.array())
                {
                    const auto t = value.toObject();
                    Home::PostSummary p;
                    p.id = t["id"].toString();
                    p.title = t["title"].toString();
                    p.description = t["description"].toString();
                    p.publishedAt = QDateTime::fromString(t["published_at"].toString(), Qt::ISODate);
                    p.updatedAt = QDateTime::fromString(t["updated_at"].toString(), Qt::ISODate);
                    p.category = {t["category_id"].toString(), t["category_name"].toString(), 0};
                    for (const auto &tag: t["tags"].toArray())
                        p.tags.append({QString(), tag.toString(), 0});
                    p.seriesId = t["series_id"].toString();
                    p.wordCount = t["word_count"].toInt(-1);
                    p.pinned = t["pinned"].toBool();
                    p.encrypted = t["encrypted"].toBool();
                    p.coverUrl = t["cover_url"].toString();
                    data->posts.append(p);
                }
                break;
            }
            case ConfigId::banner:
            case ConfigId::fonts:
                break;
        }
    }
} // namespace

AppResources &AppResources::instance()
{
    static AppResources resources;
    return resources;
}

void AppResources::initialize(const QUrl &baseUrl)
{
    if (_loading || _ready)
        return;
    _loading = true;
    _home = {};
    _banner = {};
    _fonts = {};
    _home.resourceBase = baseUrl;
    _baseUrl = baseUrl;
    const auto configs = QMetaEnum::fromType<ConfigId>();
    for (int i = 0; i < configs.keyCount(); ++i)
    {
        const auto id = static_cast<ConfigId>(configs.value(i));
        const auto path = ResourcePath::Server::configPath(id);
        _configRequests.insert(ResourceManager::manager().loadResource(baseUrl.resolved(QUrl(path)), this), id);
    }
}

const QList<QUrl> &AppResources::bannerImages(bool mobile, bool dark) const
{
    if (mobile)
        return dark ? _banner.mobileDark : _banner.mobileLight;
    return dark ? _banner.desktopDark : _banner.desktopLight;
}

QNetworkReply *AppResources::requestImage(const QUrl &url, QObject *requester, bool needPixmap, int timeoutMs)
{
    const auto resolvedUrl = resourceUrl(url);
    auto *request = ResourceManager::manager().loadResource(resolvedUrl, this, timeoutMs);
    _imageRequests.insert(request, {requester, resolvedUrl, needPixmap});
    connect(requester, &QObject::destroyed, request, [this, request] {
        // 先移除请求者记录再取消，避免向析构中的控件发送图片。
        _imageRequests.remove(request);
        request->abort();
    });
    return request;
}

AppResources::AppResources()
{
    connect(&ResourceManager::manager(), &ResourceManager::resourceFinished, this, &AppResources::onResourceFinished);
}

void AppResources::fail(const QString &error)
{
    // 先清除本批次记录再取消，避免 abort 触发的 finished 被当作有效结果。
    const auto requests = _configRequests.keys() + _fontRequests.keys();
    _configRequests.clear();
    _fontRequests.clear();
    _loading = false;
    for (auto *request: requests)
        request->abort();
    emit failed(error);
}

void AppResources::applyConfig(ConfigId id, const QJsonDocument &json)
{
    if (id == ConfigId::fonts)
    {
        _fonts = json.array();
        return;
    }
    if (id != ConfigId::banner)
    {
        parseHomeSection(id, json, &_home);
        return;
    }
    const auto object = json.object();
    // Media paths are relative to the site entry, not the config/ directory.
    const auto base = _baseUrl;
    const auto urls = [&object, &base](const char *viewport, const char *theme) {
        QList<QUrl> result;
        for (const auto &value: object[viewport].toObject()[theme].toArray())
            if (!value.toString().isEmpty())
                result.append(base.resolved(QUrl(value.toString())));
        return result;
    };
    _banner = {urls("desktop", "light"), urls("desktop", "dark"), urls("mobile", "light"), urls("mobile", "dark")};
}

void AppResources::loadFonts()
{
    const auto base = _baseUrl;
    for (const auto &value: _fonts)
    {
        const auto path = value.toString();
        qDebug() << "[Fonts] downloading" << base.resolved(QUrl(path));
        auto *request = ResourceManager::manager().loadResource(base.resolved(QUrl(path)), this);
        _fontRequests.insert(request, path);
    }
    if (_fontRequests.isEmpty())
        finishInitialization();
}

void AppResources::finishInitialization()
{
    QFont font;
    font.setFamilies(UiMetrics::Font::families());
    font.setPixelSize(UiMetrics::Font::DefaultSize);
    QApplication::setFont(font);
    const QFontInfo actual(QApplication::font());
    qDebug() << "[Fonts] application font" << font.families() << "pixelSize=" << font.pixelSize()
             << "weight=" << font.weight() << "resolvedFamily=" << actual.family()
             << "resolvedStyle=" << actual.styleName() << "exactMatch=" << actual.exactMatch();
    _loading = false;
    _ready = true;
    emit ready();
}

void AppResources::onResourceFinished(QNetworkReply *request, const QByteArray &bytes, const QString &error)
{
    if (_configRequests.contains(request))
    {
        const auto id = _configRequests.take(request);
        if (!error.isEmpty())
        {
            fail(error);
            return;
        }
        QJsonParseError parseError;
        const auto json = QJsonDocument::fromJson(bytes, &parseError);
        if (parseError.error != QJsonParseError::NoError)
        {
            fail(QStringLiteral("静态配置格式错误：%1").arg(ResourcePath::Server::configPath(id)));
            return;
        }
        applyConfig(id, json);
        if (_configRequests.isEmpty())
            loadFonts();
    }
    else if (_fontRequests.contains(request))
    {
        const auto path = _fontRequests.take(request);
        if (!error.isEmpty())
        {
            qDebug() << "[Fonts] download failed" << path << error;
            fail(error);
            return;
        }
        const int fontId = QFontDatabase::addApplicationFontFromData(bytes);
        qDebug() << "[Fonts] registered" << path << "bytes=" << bytes.size() << "id=" << fontId
                 << "families=" << QFontDatabase::applicationFontFamilies(fontId);
        if (fontId < 0)
        {
            fail(QStringLiteral("无法注册字体：%1").arg(path));
            return;
        }
        if (_fontRequests.isEmpty())
            finishInitialization();
    }
    else if (_imageRequests.contains(request))
    {
        const auto [requester, url, needPixmap] = _imageRequests.take(request);
        if (!requester)
            return;
        if (!error.isEmpty())
        {
            deliverImage({}, requester, url, needPixmap);
            return;
        }
#if QT_CONFIG(thread)
        auto *watcher = new QFutureWatcher<QImage>(this);
        connect(watcher, &QFutureWatcher<QImage>::finished, this, [this, watcher, requester, url, needPixmap] {
            watcher->deleteLater();
            deliverImage(watcher->result(), requester, url, needPixmap);
        });
        watcher->setFuture(QtConcurrent::run([bytes] { return QImage::fromData(bytes); }));
#else
        // 单线程套件没有工作线程，直接在下载完成的槽中解码。
        deliverImage(QImage::fromData(bytes), requester, url, needPixmap);
#endif
    }
}

void AppResources::deliverImage(const QImage &image, const QPointer<QObject> &requester, const QUrl &url,
                                bool needPixmap)
{
    if (!requester)
        return;
    emit imageReady(requester, url, image);
    // 接收 imageReady 的槽可能销毁请求者，此时不再安排转换。
    if (needPixmap && requester)
        convertPixmap(image, requester, url);
}

void AppResources::convertPixmap(const QImage &image, const QPointer<QObject> &requester, const QUrl &url)
{
    if (image.isNull())
    {
        emit pixmapReady(requester, url, {});
        return;
    }
#if QT_CONFIG(thread)
    const auto *integration = QGuiApplicationPrivate::platformIntegration();
    if (!integration || !integration->hasCapability(QPlatformIntegration::ThreadedPixmaps))
    {
        // 不支持工作线程 QPixmap 的平台必须在 GUI 线程转换。
        emit pixmapReady(requester, url, QPixmap::fromImage(image));
        return;
    }
    auto *watcher = new QFutureWatcher<QPixmap>(this);
    connect(watcher, &QFutureWatcher<QPixmap>::finished, this, [this, watcher, requester, url] {
        watcher->deleteLater();
        if (requester)
            emit pixmapReady(requester, url, watcher->result());
    });
    watcher->setFuture(QtConcurrent::run([image] { return QPixmap::fromImage(image); }));
#else
    emit pixmapReady(requester, url, QPixmap::fromImage(image));
#endif
}
