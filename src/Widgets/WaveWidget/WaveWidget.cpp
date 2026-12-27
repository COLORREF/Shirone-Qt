// Created by TX on 2026/6/17.
#include "Core/Defs.h"
#include "WaveWidget.h"
#include <QFile>
#include <QPainter>
#include <QSvgRenderer>
#include <limits>
#include <QDebug>
#include "Core/Paltette/Palette.h"
#include "Core/ResourcePath.h"

namespace Metrics = UiMetrics::Wave;

WaveWidget::WaveWidget(QWidget *parent) :
    QWidget(parent),
    _renderer(new QSvgRenderer(this))
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    _renderer->setAspectRatioMode(Qt::IgnoreAspectRatio);
    connect(_renderer, &QSvgRenderer::repaintNeeded, this, [this] {
        if (_animationEnabled && _playbackEnabled)
        {
            _dirty = true;
            update();
        }
    });
    connect(&Palette::instance(), &Palette::appColorChange, this, &WaveWidget::loadSvg);
    hide(); // 等待首页统一尺寸通知，避免尚未布局就播放动画。
}

void WaveWidget::setAnimationEnabled(bool enabled)
{
    if (_animationEnabled == enabled)
        return;
    _animationEnabled = enabled;
    if (enabled)
        loadSvg();
    else
        _frame = {};
    setVisible(enabled);
    _renderer->setAnimationEnabled(enabled && _playbackEnabled);
    if (enabled)
        update();
}

void WaveWidget::setPlaybackEnabled(bool enabled)
{
    if (_playbackEnabled == enabled)
        return;
    _playbackEnabled = enabled;
    _renderer->setAnimationEnabled(_animationEnabled && enabled);
    if (!_animationEnabled)
        return;
    if (enabled)
    {
        restoreFrame();
        _elapsed.start();
    }
    else if (_elapsed.isValid())
        _playedMs += _elapsed.elapsed();
}

void WaveWidget::restoreFrame()
{
    // 关闭 SVG 计时器不会暂停 SMIL 时钟。按实际播放时间续播，避免长时间停留后跳帧。
    // Qt 6.12 的 currentFrame() 最多返回首轮帧数，setCurrentFrame 内部使用 int 乘法。
    if (!_renderer->isValid() || !_renderer->animated())
        return;
    const int duration = _renderer->animationDuration();
    const qint64 frame = _playedMs * Metrics::FramesPerSecond / 1000;
    if (duration > 0 && frame <= std::numeric_limits<int>::max() / duration)
        _renderer->setCurrentFrame(int(frame));
}

void WaveWidget::setCompact(bool compact)
{
    if (_compact == compact)
        return;
    _compact = compact;
    loadSvg();
}

void WaveWidget::paintEvent(QPaintEvent *)
{
    if (!_animationEnabled || !_renderer->isValid())
        return;
    const auto dpr = devicePixelRatioF();
    const QSize pixels = size() * dpr;
    if (_frame.size() != pixels || _frame.devicePixelRatioF() != dpr)
    {
        _frame = QImage(pixels, QImage::Format_ARGB32_Premultiplied);
        _frame.setDevicePixelRatio(dpr);
        _dirty = true;
    }
    // SVG 仍按自身的 30 Hz 时间轴播放。滚动和其他控件引起的额外重绘复用当前帧。
    if (_dirty)
    {
        _dirty = false;
        if (!_playbackEnabled)
            restoreFrame();
        _frame.fill(Qt::transparent);
        QPainter frame(&_frame);
        _renderer->render(&frame, QRectF(-width() * Metrics::Overhang, 0, width() * Metrics::WidthFactor, height()));
    }
    QPainter painter(this);
    painter.drawImage(QPoint(), _frame);
}

void WaveWidget::loadSvg()
{
    if (!_animationEnabled)
        return;
    QFile file(_compact ? ResourcePath::Local::BannerWaveCompact : ResourcePath::Local::BannerWave);
    if (!file.open(QIODevice::ReadOnly))
    {
        qWarning() << "[WaveSvg] Cannot open" << file.fileName();
        return;
    }
    auto svg = file.readAll();
    // SVG 独立保存有效的白色填充；加载时替换为当前页面背景色。
    svg.replace("#ffffff", Palette::instance()[ColorRole::PageBg].name().toUtf8());
    const bool valid = _renderer->load(svg);
    _playedMs = 0;
    _elapsed.start();
    _dirty = true;
    _renderer->setFramesPerSecond(Metrics::FramesPerSecond);
    _renderer->setAnimationEnabled(_animationEnabled && _playbackEnabled);
    qInfo() << "[WaveSvg]" << file.fileName() << "valid=" << valid << "animated=" << _renderer->animated();
    update();
}
