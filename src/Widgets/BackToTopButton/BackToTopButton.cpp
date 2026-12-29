#include "BackToTopButton.h"

#include "Core/DisplaySettings/DisplaySettings.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>

namespace Metrics = UiMetrics::BackToTop;

BackToTopButton::BackToTopButton(QScrollArea *area) :
    QAbstractButton(area->viewport()),
    _area(area),
    _shadow(new QGraphicsDropShadowEffect(this))
{
    setAccessibleName(tr("返回顶部"));
    setToolTip(accessibleName());
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    hide();
    _shadow->setBlurRadius(Metrics::ShadowBlur);
    _shadow->setOffset(0, Metrics::ShadowOffset);
    setGraphicsEffect(_shadow);
    updateShadow();
    connect(&Palette::instance(), &Palette::appColorChange, this, [this] {
        updateShadow();
        update();
    });

    const auto &ease = Metrics::Easing;
    const auto &standard = UiMetrics::Display::LayoutEasing;
    _travel.addCubicBezierSegment(ease[0], ease[1], {1, 1});
    _fade.addCubicBezierSegment(standard[0], standard[1], {1, 1});
    _motion.setStartValue(0.);
    _motion.setEndValue(1.);
    _motion.setDuration(Metrics::MotionMs);
    connect(&_motion, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &frame) { applyFrame(frame.toReal()); });
    connect(&_motion, &QVariantAnimation::finished, this, [this] { setVisible(_shown); });
    connect(&DisplaySettings::instance(), &DisplaySettings::motionChanged, this, [this](bool reduced) {
        if (reduced)
        {
            _motion.stop();
            _motion.setCurrentTime(_shown ? _motion.duration() : 0);
            setVisible(_shown);
        }
    });
    area->viewport()->installEventFilter(this);
    connect(area->verticalScrollBar(), &QScrollBar::valueChanged, this, &BackToTopButton::trackScroll);
    resizeToViewport();
}

bool BackToTopButton::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Resize)
        resizeToViewport();
    return QAbstractButton::eventFilter(watched, event);
}

void BackToTopButton::resizeToViewport()
{
    _rem = ResponsiveLayout::forWidth(parentWidget()->width()).rootFontSize();
    const int side = qRound(Metrics::SizeRem * _rem);
    setFixedSize(side, side);
    applyFrame(_motion.currentValue().toReal());
    trackScroll(_area->verticalScrollBar()->value());
}

void BackToTopButton::setSuppressed(bool suppressed)
{
    _suppressed = suppressed;
    trackScroll(_area->verticalScrollBar()->value());
}

void BackToTopButton::trackScroll(int position)
{
    // 移动端累计足够的滚动距离后才改变方向，避免触控板微小抖动反复显隐。
    if (parentWidget()->width() >= UiMetrics::Viewport::Medium || position < Metrics::MobileAnchor)
    {
        _hiddenOnScroll = false;
        _anchor = position;
    }
    else if (qAbs(position - _anchor) >= Metrics::DirectionDistance)
    {
        _hiddenOnScroll = position > _anchor;
        _anchor = position;
    }
    setShown(!_suppressed && !_hiddenOnScroll && position > parentWidget()->height() * Metrics::Threshold);
}

void BackToTopButton::setShown(bool shown)
{
    if (_shown == shown)
        return;
    _shown = shown;
    setAttribute(Qt::WA_TransparentForMouseEvents, !shown);
    setEnabled(shown);
    if (DisplaySettings::instance().options().reduceMotion)
    {
        _motion.setCurrentTime(shown ? _motion.duration() : 0);
        setVisible(shown);
        return;
    }
    if (shown)
        show();
    _motion.setDirection(shown ? QAbstractAnimation::Forward : QAbstractAnimation::Backward);
    _motion.start();
}

void BackToTopButton::applyFrame(qreal progress)
{
    const qreal remaining = 1 - _travel.valueForProgress(progress);
    _scale = 1 - remaining * (1 - Metrics::InitialScale);
    _opacity = _fade.valueForProgress(qMin(1., progress * Metrics::MotionMs / Metrics::FadeMs));
    move(parentWidget()->width() - width() - Metrics::Right,
         parentWidget()->height() - height() - Metrics::Bottom + qRound(remaining * Metrics::Travel));
    update();
}

void BackToTopButton::updateShadow()
{
    QColor color = Palette::instance()[ColorRole::Shadow];
    color.setAlphaF(Metrics::ShadowOpacity);
    _shadow->setColor(color);
}

void BackToTopButton::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    const QColor ink = colors[ColorRole::OnPrimaryContainer];
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setOpacity(_opacity);
    painter.translate(width() / 2., height());
    painter.scale(_scale, _scale);
    painter.translate(0, -height() / 2.);
    const QRectF bounds(-width() / 2., -height() / 2., width(), height());
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors[ColorRole::PrimaryContainer]);
    painter.drawRoundedRect(bounds, Metrics::Radius, Metrics::Radius);
    if (isDown() || underMouse() || hasFocus())
    {
        QColor overlay = ink;
        overlay.setAlphaF(isDown() || hasFocus() ? Metrics::PressedOpacity : Metrics::HoverOpacity);
        painter.setBrush(overlay);
        if (hasFocus())
            painter.setPen(QPen(ink, Metrics::FocusWidth));
        painter.drawRoundedRect(bounds, Metrics::Radius, Metrics::Radius);
    }
    const qreal size = _rem * Metrics::IconRem;
    painter.rotate(180);
    SvgIcon::paint(painter, SvgIcon::Kind::ArrowDown, {-size / 2, -size / 2, size, size}, ink);
}
