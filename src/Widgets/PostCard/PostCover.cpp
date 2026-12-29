#include "PostCover.h"
#include "Core/Paltette/Palette.h"
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <cmath>

namespace M = UiMetrics::Post;

PostCover::PostCover(QWidget *parent) :
    QAbstractButton(parent)
{
    setCursor(Qt::PointingHandCursor);
    setMouseTracking(true);
    setFocusPolicy(Qt::NoFocus);
    connect(this, &QAbstractButton::pressed, this, &PostCover::transition);
    connect(this, &QAbstractButton::released, this, &PostCover::transition);
    connect(&_scale, &UiMotion::valueChanged, this, [this](const QVariant &value) {
        _zoom = value.toReal();
        update();
    });
    connect(&_opacity, &UiMotion::valueChanged, this, [this](const QVariant &value) {
        _glow = value.toReal();
        update();
    });
    connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, &PostCover::transition);
}

void PostCover::setSource(const QImage &image, bool failed)
{
    _failed = failed;
    _image.setSource(image);
    _image.rebuild(size(), devicePixelRatioF());
    update();
}

void PostCover::place(QRect area, Edge edge, int radius)
{
    _edge = edge;
    _radius = radius;
    setGeometry(area);
    _image.rebuild(size(), devicePixelRatioF());
    update();
}

void PostCover::enterEvent(QEnterEvent *event)
{
    _pointer = event->position();
    QAbstractButton::enterEvent(event);
    transition();
}

void PostCover::leaveEvent(QEvent *event)
{
    QAbstractButton::leaveEvent(event);
    transition();
}

void PostCover::mouseMoveEvent(QMouseEvent *event)
{
    _pointer = event->position();
    QAbstractButton::mouseMoveEvent(event);
    update();
}

void PostCover::mousePressEvent(QMouseEvent *event)
{
    _pointer = event->position();
    QAbstractButton::mousePressEvent(event);
}

void PostCover::hideEvent(QHideEvent *event)
{
    QAbstractButton::hideEvent(event);
    _scale.stop();
    _opacity.stop();
    _zoom = 1;
    _glow = 0;
}

void PostCover::transition()
{
    const bool reduced = DisplaySettings::instance().options().reduceMotion;
    const auto scale = isDown() ? M::PressScale : underMouse() ? M::HoverScale : 1.;
    if (!isVisible())
        return;
    _scale.play(_zoom, reduced ? 1. : scale);
    _opacity.play(_glow, isDown() || underMouse() ? 1. : 0.);
}

void PostCover::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    const auto card = QRectF(parentWidget()->rect()).translated(-pos());
    constexpr auto inset = UiMetrics::ShironeCard::EdgeInset;
    clip.addRoundedRect(card.adjusted(0, 0, -inset, -inset), _radius, _radius);
    p.setClipPath(clip);
    const QRectF area(rect());
    p.fillRect(area, colors[ColorRole::SurfaceContainerLow]);
    if (!_image.pixmap().isNull())
    {
        QRectF target(QPointF(), area.size() * _zoom);
        target.moveCenter(area.center());
        p.drawPixmap(target, _image.pixmap(), QRectF(_image.pixmap().rect()));
    }
    else if (_failed)
    {
        p.setPen(colors[ColorRole::OnSurfaceVariant]);
        p.drawText(rect(), Qt::AlignCenter, tr("封面加载失败"));
    }
    if (_glow > 0)
    {
        // CSS 径向渐变的半径按离指针最远的角计算。
        const auto far = area.center() - _pointer;
        const auto distance = std::hypot(area.width() / 2 + qAbs(far.x()), area.height() / 2 + qAbs(far.y()));
        QRadialGradient glow(_pointer, distance * (isDown() ? M::PressRadius : M::GlowRadius));
        auto primary = colors[ColorRole::Primary];
        primary.setAlphaF(_glow * (isDown() ? M::PressOpacity : M::GlowOpacity));
        glow.setColorAt(0, primary);
        glow.setColorAt(1, Qt::transparent);
        p.fillRect(area, glow);
    }
    // 在图像与光晕上一次叠加卡片底色，缩放时渐隐边界保持固定。
    const bool right = _edge == Edge::Right;
    QLinearGradient fade(right ? area.topRight() : area.topLeft(), right                ? area.topLeft()
                                                                   : _edge == Edge::Top ? area.bottomLeft()
                                                                                        : area.topRight());
    auto bg = colors[ColorRole::CardBg];
    fade.setColorAt(1, bg);
    bg.setAlphaF(1 - M::FadeOpacity);
    fade.setColorAt(M::FadeStop, bg);
    fade.setColorAt(M::FadeStart, Qt::transparent);
    fade.setColorAt(0, Qt::transparent);
    p.fillRect(area, fade);
}
