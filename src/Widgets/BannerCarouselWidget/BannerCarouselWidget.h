#ifndef SHIRONE_QT_BANNERCAROUSELWIDGET_H
#define SHIRONE_QT_BANNERCAROUSELWIDGET_H
#include <QQuickWidget>

// 容器只转发图片列表、主题和可见性；轮播与图层生命周期由 QML 管理。
class BannerCarouselWidget : public QWidget
{
    Q_OBJECT
    friend class TestNetwork;

public:
    explicit BannerCarouselWidget(QWidget *parent = nullptr);

    void setPlaybackEnabled(bool enabled);

    [[nodiscard]] QImage grabFramebuffer() const
    {
        return _view->grabFramebuffer();
    }

protected:
    void resizeEvent(QResizeEvent *event) override;

    void hideEvent(QHideEvent *event) override;

    void showEvent(QShowEvent *event) override;

private:
    class ImageProvider;
    class ImageResponse;

    static QString imageSourceUrl(const QUrl &url);

    void updateSources();

    void updateVisibility();

    QQuickWidget *_view;
    bool _playbackEnabled = true;
};
#endif // SHIRONE_QT_BANNERCAROUSELWIDGET_H
