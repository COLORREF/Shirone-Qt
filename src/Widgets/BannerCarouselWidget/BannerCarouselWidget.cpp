#include "Core/Defs.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "BannerCarouselWidget.h"
#include <QApplication>
#include <QDebug>
#include <QPointer>
#include <QQmlEngine>
#include <QQmlError>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QUrl>
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/SizeManager.h"
#include "Core/Theme/ThemeModeController.h"

// 两个私有适配类型只实现 Qt Quick 协议，不下载字节、不解码图片。
// Provider 由 QML 引擎拥有；Response 完成后由引擎释放，生命周期独立于 QWidget。
class BannerCarouselWidget::ImageResponse : public QQuickImageResponse
{
public:
    explicit ImageResponse(QUrl url) :
        _url(std::move(url))
    {}

    [[nodiscard]] QQuickTextureFactory *textureFactory() const override
    {
        // 空图同样完成请求，不附带错误信息；QML 根据加载后的零尺寸识别空图。
        return _image.isNull() ? nullptr : QQuickTextureFactory::textureFactoryForImage(_image);
    }

    void start()
    {
        if (_cancelled || !DisplaySettings::instance().options().banner)
        {
            emit finished();
            return;
        }
        auto &resources = AppResources::instance();
        connect(&resources, &AppResources::imageReady, this,
                [this](QObject *requester, const QUrl &, const QImage &image) {
                    if (requester != this)
                        return;
                    _reply = nullptr;
                    if (!_cancelled)
                        _image = image;
                    emit finished();
                });
        _reply = resources.requestImage(_url, this, false);
    }

    void cancel() override
    {
        QMetaObject::invokeMethod(
            this,
            [this] {
                _cancelled = true;
                if (_reply)
                    _reply->abort();
                // 已在解码时，等待 AppResources 完成通知后再交回引擎释放。
            },
            Qt::QueuedConnection);
    }

private:
    QUrl _url;
    QPointer<QNetworkReply> _reply;
    QImage _image;
    bool _cancelled = false;
};

class BannerCarouselWidget::ImageProvider : public QQuickAsyncImageProvider
{
public:
    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &) override
    {
        auto *response = new BannerCarouselWidget::ImageResponse(
            QUrl::fromEncoded(QByteArray::fromBase64(id.toLatin1(), QByteArray::Base64UrlEncoding)));
        // Quick 可从加载线程调用此接口；AppResources 的请求入口位于 GUI 线程。
        response->moveToThread(qApp->thread());
        QMetaObject::invokeMethod(response, [response] { response->start(); }, Qt::QueuedConnection);
        return response;
    }
};

BannerCarouselWidget::BannerCarouselWidget(QWidget *parent) :
    QWidget(parent),
    _view(new QQuickWidget(this))
{
    _view->setAttribute(Qt::WA_TransparentForMouseEvents);
    _view->lower();
    // TODO: 空图失败时，在整个 Banner 最顶层覆盖重新加载图标（盖住文字及波浪）。
    // 仅左键单击后重新请求，清除 QML 的 loadingFailed 并 reset，重新开始动画流程；不自动重试。
    const auto updateBackground = [this] {
        _view->setClearColor(Palette::instance()[ColorRole::SurfaceContainerLowest]);
    };
    updateBackground();
    connect(&Palette::instance(), &Palette::appColorChange, this, updateBackground);
    connect(_view, &QQuickWidget::statusChanged, this, [this](QQuickWidget::Status status) {
        if (status == QQuickWidget::Error)
            for (const auto &error: _view->errors())
                qWarning().noquote() << "[BannerQuick]" << error.toString();
    });
    connect(_view, &QQuickWidget::sceneGraphError, this, [](auto, const QString &message) {
        qWarning().noquote() << "[BannerQuick] Scene graph initialization failed:" << message;
    });
    _view->engine()->addImageProvider(QStringLiteral("banner"), new ImageProvider);
    _view->setResizeMode(QQuickWidget::SizeRootObjectToView);
    _view->setInitialProperties(UiMetrics::Banner::initialProperties());
    _view->setSource(QUrl(QStringLiteral("qrc:/qml/BannerCarousel.qml")));
    connect(&AppResources::instance(), &AppResources::ready, this, &BannerCarouselWidget::updateSources);
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this,
            &BannerCarouselWidget::updateSources);
    connect(SizeManager::manager(), &SizeManager::layoutMetricsChanged, this, &BannerCarouselWidget::updateSources);
    connect(qApp, &QGuiApplication::applicationStateChanged, this, &BannerCarouselWidget::updateVisibility);
    auto &settings = DisplaySettings::instance();
    connect(&settings, &DisplaySettings::bannerChanged, this, &BannerCarouselWidget::updateSources);
    connect(&settings, &DisplaySettings::motionChanged, this, &BannerCarouselWidget::updateSources);
    if (AppResources::instance().isReady())
        updateSources();
}

void BannerCarouselWidget::setPlaybackEnabled(bool enabled)
{
    if (_playbackEnabled == enabled)
        return;
    _playbackEnabled = enabled;
    qDebug() << "[BannerPlayback]" << (enabled ? "resumed" : "paused");
    updateVisibility();
}

void BannerCarouselWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    _view->setGeometry(rect());
}

void BannerCarouselWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    updateVisibility();
}

void BannerCarouselWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updateVisibility();
}

QString BannerCarouselWidget::imageSourceUrl(const QUrl &url)
{
    const auto id = url.toEncoded().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    return QStringLiteral("image://banner/") + QString::fromLatin1(id);
}

void BannerCarouselWidget::updateSources()
{
    const auto &resources = AppResources::instance();
    if (!resources.isReady())
        return;
    auto *root = _view->rootObject();
    if (!root)
        return;
    // 清空两层 source 会触发 ImageResponse::cancel，停止下载。隐藏时主题或尺寸变化也不能重新供图。
    const auto &options = DisplaySettings::instance().options();
    if (!options.banner)
    {
        root->setProperty("imageSources", QStringList{});
        return;
    }
    root->setProperty("reducedMotion", options.reduceMotion);
    const bool dark = ThemeModeController::controller().isAppDark();
    QStringList sources;
    for (const auto &url: resources.bannerImages(SizeManager::manager()->metrics().stacked, dark))
        sources.append(imageSourceUrl(resources.resourceUrl(url)));
    root->setProperty("darkMode", dark);
    // 布局通知可能只改变高度；相同列表不重置正在运行的轮播。
    if (root->property("imageSources").toStringList() != sources)
        root->setProperty("imageSources", sources);
}

void BannerCarouselWidget::updateVisibility()
{
    if (auto *root = _view->rootObject())
    {
        const auto state = QGuiApplication::applicationState();
        root->setProperty("playbackEnabled", _playbackEnabled && isVisible() && state != Qt::ApplicationHidden &&
                                                 state != Qt::ApplicationSuspended);
    }
}
