//
// Created by TX on 2026/6/12.
//

#include "Core/Defs.h"
#include "ScrollArea.h"

#include "ScrollAreaStyle.h"
#include "Widgets/ScrollBar/ScrollBar.h"

#include <QApplication>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QWheelEvent>

ScrollArea::ScrollArea(QWidget *parent) :
    QScrollArea(parent)
{
    QPalette p = palette();
    p.setColor(QPalette::Base, Qt::transparent);
    p.setColor(QPalette::Window, Qt::transparent);
    setPalette(p);
    setStyle(new ScrollAreaStyle(this));

    // 替换默认滚动条为自定义圆角滚动条
    setVerticalScrollBar(new ScrollBar(Qt::Vertical, this));
    setHorizontalScrollBar(new ScrollBar(Qt::Horizontal, this));

    auto *bar = verticalScrollBar();
    _wheelAnimation.setDuration(UiMetrics::Scrolling::WheelDurationMs);
    _wheelAnimation.setEasingCurve(UiMetrics::Scrolling::WheelCurve);
    connect(&_wheelAnimation, &QVariantAnimation::valueChanged, this, [this, bar](const QVariant &frame) {
        const QScopedValueRollback applyingFrame(_applyingWheelFrame, true);
        bar->setValue(qRound(frame.toReal()));
    });
    connect(bar, &QScrollBar::valueChanged, this, [this] {
        if (!_applyingWheelFrame)
            _wheelAnimation.stop();
    });
    connect(bar, &QScrollBar::sliderPressed, &_wheelAnimation, &QVariantAnimation::stop);
    connect(bar, &QScrollBar::rangeChanged, &_wheelAnimation, &QVariantAnimation::stop);
}

void ScrollArea::wheelEvent(QWheelEvent *event)
{
    const QPoint pixels = event->pixelDelta();
    const QPoint delta = pixels.isNull() ? event->angleDelta() : pixels;
    // 桌面触控板已提供逐帧像素位移；WASM 的无阶段滚轮事件也可能携带像素位移。
#ifdef Q_OS_WASM
    const bool interpolate = event->phase() == Qt::NoScrollPhase;
#else
    const bool interpolate = event->phase() == Qt::NoScrollPhase && pixels.isNull();
#endif
    if (!interpolate || qAbs(delta.y()) <= qAbs(delta.x()) || event->modifiers() != Qt::NoModifier)
    {
        _wheelAnimation.stop();
        QScrollArea::wheelEvent(event);
        return;
    }

    const auto *bar = verticalScrollBar();
    const qreal distance = pixels.isNull() ? delta.y() / UiMetrics::Scrolling::WheelStep *
                                                 QApplication::wheelScrollLines() * bar->singleStep()
                                           : delta.y();
    const bool running = _wheelAnimation.state() == QAbstractAnimation::Running;
    const qreal pending = running ? _wheelAnimation.endValue().toReal() : bar->value();
    // 同向累积尚未走完的距离；反向滚动立即从当前画面位置开始。
    const qreal start = (pending - bar->value()) * distance > 0 ? bar->value() : pending;
    const qreal target =
        qBound(static_cast<qreal>(bar->minimum()), start - distance, static_cast<qreal>(bar->maximum()));
    if (running && target == pending)
    {
        event->accept();
        return;
    }

    _wheelAnimation.stop();
    if (target == bar->value())
    {
        event->ignore();
        return;
    }
    {
        // 重设端点时 QVariantAnimation 会按旧进度发值，屏蔽这些中间值。
        const QSignalBlocker blockFrames(&_wheelAnimation);
        _wheelAnimation.setCurrentTime(0);
        _wheelAnimation.setStartValue(static_cast<qreal>(bar->value()));
        _wheelAnimation.setEndValue(target);
    }
    _wheelAnimation.start();
    event->accept();
}
