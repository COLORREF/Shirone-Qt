#include "Core/Defs.h"
#include "Core/DisplaySettings/DisplaySettings.h"
#include "BannerCarouselWidget.h"
#include <QApplication>
#include <QDebug>
#include <QQmlEngine>
#include <QQmlError>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QUrl>
#include <utility>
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
        if (!DisplaySettings::instance().options().banner)
        {
            emit finished();
            return;
        }
        _request = AppResources::instance().loadImage(_url, this, [this](const QImage &image, const QByteArray &) {
            _request = nullptr;
            _image = image;
            emit finished();
        });
    }

    void cancel() override
    {
        QMetaObject::invokeMethod(
            this,
            [this] {
                if (!_request)
                    return;
                delete std::exchange(_request, nullptr);
                emit finished();
            },
            Qt::QueuedConnection);
    }

private:
    QUrl _url;
    QObject *_request = nullptr;
    QImage _image;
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
    _view(new QQuickWidget(this)),
    _viewport(this, [this](const QRect &area) {
        if (area.isEmpty())
        {
            _viewport.stop();
            if (auto *root = _view->rootObject())
                root->setProperty("resident", false);
        }
    })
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

void BannerCarouselWidget::updatePlayback(bool visible, bool enabled)
{
    // 滚动中暂停动画，只有远离视口或隐藏横幅时才清空双图层。
    if (visible && !_viewport.active())
    {
        _viewport.watch();
        if (auto *root = _view->rootObject())
            root->setProperty("resident", true);
    }
    if (_playbackEnabled == enabled)
        return;
    _playbackEnabled = enabled;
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
