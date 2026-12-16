// Created by TX on 2026/6/17.
#include "Core/Defs.h"
#include "WaveWidget.h"
#include <QFile>
#include <QPainter>
#include <QSvgRenderer>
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
            update();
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
    if (_animationEnabled && enabled)
        update();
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
    QPainter painter(this);
    // SVG viewBox仍为240×42；容器裁切掉左右各6%的溢出区域。
    _renderer->render(&painter, QRectF(-width() * Metrics::Overhang, 0, width() * Metrics::WidthFactor, height()));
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
    _renderer->setFramesPerSecond(Metrics::FramesPerSecond);
    _renderer->setAnimationEnabled(_animationEnabled && _playbackEnabled);
    qInfo() << "[WaveSvg]" << file.fileName() << "valid=" << valid << "animated=" << _renderer->animated();
    update();
}
