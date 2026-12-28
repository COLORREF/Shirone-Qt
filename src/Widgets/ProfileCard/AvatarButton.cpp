//
// Created by TX on 2026/6/23.
//

#include "Core/Defs.h"
#include "AvatarButton.h"
#include "Core/Paltette/Palette.h"
#include "Widgets/SvgIcon/SvgIcon.h"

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
    setAccessibleName(tr("作者资料"));
    setFocusPolicy(Qt::TabFocus);
    connect(this, &QPushButton::pressed, this, &AvatarButton::updateFeedback);
    connect(this, &QPushButton::released, this, &AvatarButton::updateFeedback);
    connect(&_feedback, &UiMotion::valueChanged, this, [this](const QVariant &value) {
        _progress = value.toReal();
        update();
    });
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
    const auto &colors = Palette::instance();
    if (_progress > 0)
    {
        auto shade = colors[ColorRole::Scrim];
        shade.setAlphaF((isDown() ? Metrics::PressShade : Metrics::HoverShade) * _progress);
        painter.fillRect(rect(), shade);
        painter.setOpacity(_progress);
        const auto side = Metrics::FeedbackIcon * (Metrics::FeedbackScale + (1 - Metrics::FeedbackScale) * _progress);
        QRectF icon(0, 0, side, side);
        icon.moveCenter(QRectF(rect()).center());
        SvgIcon::paint(painter, SvgIcon::Kind::AddressCard, icon, colors[ColorRole::BannerText]);
    }
    if (hasFocus())
    {
        painter.setOpacity(1);
        painter.setPen(QPen(colors[ColorRole::Primary], UiMetrics::Button::FocusWidth));
        painter.drawPath(clipPath);
    }
}

void AvatarButton::updateFeedback()
{
    _feedback.play(_progress, underMouse() || hasFocus() || isDown() ? 1 : 0);
}

bool AvatarButton::event(QEvent *event)
{
    const bool handled = QPushButton::event(event);
    if (event->type() == QEvent::DevicePixelRatioChange)
        _resizeTimer.start();
    if (event->type() == QEvent::Enter || event->type() == QEvent::Leave || event->type() == QEvent::FocusIn ||
        event->type() == QEvent::FocusOut)
        updateFeedback();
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
