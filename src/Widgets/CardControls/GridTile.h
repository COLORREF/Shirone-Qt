#pragma once

#include "ImageProcessing/ImageRenderCache.h"
#include "Widgets/UiMotion.h"
#include <QAbstractButton>

// 仅在卡片首次绘制时请求资源，控件销毁后自动断开回调。
class CardImage final
{
public:
    explicit CardImage(const QString &url) :
        _url(url)
    {}
    const QPixmap &pixmap(QWidget *owner, QSize size, ImageScaler::Fit fit = ImageScaler::Fit::Cover);

private:
    QString _url;
    ImageRenderCache _cache;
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
