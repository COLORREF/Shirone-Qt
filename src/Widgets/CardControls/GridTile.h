#pragma once

#include "ImageProcessing/ImageRenderCache.h"
#include "Widgets/UiMotion.h"
#include "Widgets/ViewportImage.h"
#include <QAbstractButton>

// 绘制时按需加载，离开保留范围时同时释放源图和缩放结果。
class CardImage final
{
public:
    static constexpr int PreviewSide = 640;
    CardImage(QWidget *owner, const QString &url, int maxSide = 0);
    const QPixmap &pixmap(QSize size, qreal dpr, ImageScaler::Fit fit = ImageScaler::Fit::Cover) const;

private:
    mutable ImageRenderCache _cache;
    ViewportImage _request;
};

class GridTile : public QAbstractButton
{
public:
    GridTile(const QString &title, int rem, QWidget *parent);
    void reveal(int index);

protected:
    qreal hover() const
    {
        return _hover.currentValue().toReal();
    }
    const int _rem;

private:
    virtual void paintContent(QPainter &painter) = 0;
    bool event(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *) override;
    UiMotion _hover{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
    UiMotion _reveal{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
};
