//
// Created by TX on 2026/6/23.
//

#include "Core/Defs.h"
#include "AvatarButton.h"

#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QImage>

namespace Metrics = UiMetrics::Avatar;

AvatarButton::AvatarButton(QWidget *parent) :
    QPushButton(parent)
{
    _resizeTimer.setSingleShot(true);
    _resizeTimer.setInterval(Metrics::ResizeDelayMs);
    connect(&_resizeTimer, &QTimer::timeout, this, &AvatarButton::rebuildCache);
    setFlat(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void AvatarButton::setAvatarPixmap(const QPixmap &pixmap)
{
    _image.setSource(pixmap.toImage());
    recalcSizeAndPixmap();
    rebuildCache();
}

void AvatarButton::resizeEvent(QResizeEvent *event)
{
    QPushButton::resizeEvent(event);
    recalcSizeAndPixmap();
}

void AvatarButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    // 圆角裁剪路径
    QPainterPath clipPath;
    clipPath.addRoundedRect(rect(), Metrics::Radius, Metrics::Radius);
    painter.setClipPath(clipPath);

    const auto &pixmap = _image.pixmap();
    if (!pixmap.isNull())
        painter.drawPixmap(QRectF(rect()), pixmap, QRectF(pixmap.rect()));
}

bool AvatarButton::event(QEvent *event)
{
    const bool handled = QPushButton::event(event);
    if (event->type() == QEvent::DevicePixelRatioChange)
        _resizeTimer.start();
    return handled;
}

void AvatarButton::recalcSizeAndPixmap()
{
    const int wh = qMax(1, width());
    setFixedHeight(wh);

    _resizeTimer.start();
    update();
}

void AvatarButton::rebuildCache()
{
    _image.rebuild(size(), devicePixelRatioF());
    update();
}
