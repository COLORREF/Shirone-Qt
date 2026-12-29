#pragma once
#include "ImageProcessing/ImageRenderCache.h"
#include "Widgets/UiMotion.h"
#include <QAbstractButton>

// 封面只负责图像缓存与指针反馈。文章身份和请求生命周期由卡片管理。
class PostCover final : public QAbstractButton
{
public:
    enum class Edge
    {
        Top,
        Right,
        Left
    };
    explicit PostCover(QWidget *parent);
    void setSource(const QImage &image, bool failed = false);
    void place(QRect area, Edge edge, int radius);

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void transition();
    ImageRenderCache _image;
    bool _failed = false;
    Edge _edge = Edge::Right;
    int _radius = 0;
    QPointF _pointer;
    qreal _zoom = 1, _glow = 0;
    UiMotion _scale{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
    UiMotion _opacity{this, UiMetrics::Motion::ShortMs, UiMetrics::Motion::Emphasized};
};
