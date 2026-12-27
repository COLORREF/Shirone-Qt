// Created by TX on 2026/6/17.
#ifndef SHIRONE_QT_WAVEWIDGET_H
#define SHIRONE_QT_WAVEWIDGET_H
#include <QElapsedTimer>
#include <QImage>
#include <QWidget>
class QSvgRenderer;

/*
 * Shirone 波浪 SVG 兼容性实验。
 * 曲线路径保存在 qrc SVG 中，动画由 QSvgRenderer 的原生 SVG 动画计时器驱动。
 * 将网页 CSS 变量/三维变换改为 SVG 分组变换和 SMIL animateTransform。
 * Qt 只负责视口尺寸、112%横向溢出、断点资源选择和 PageBg 主题颜色。
 * 不再由 C++ 计算波形、动画相位或四层 Pixmap 缓存。
 */
class WaveWidget : public QWidget
{
    Q_OBJECT

public:
    explicit WaveWidget(QWidget *parent);

    void setAnimationEnabled(bool enabled); // 同时控制显示和 SVG 原生动画。
    void setPlaybackEnabled(bool enabled);  // 仅暂停/恢复自动重绘，不改变显示及布局。
    void setCompact(bool compact);          // 768px以下使用压低波形及远层透明度的资源。
protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void loadSvg(); // 断点/主题变化时重新加载 SVG；原生动画将从起点开始。
    void restoreFrame();
    QSvgRenderer *_renderer;
    QElapsedTimer _elapsed;
    qint64 _playedMs = 0;
    QImage _frame;
    bool _dirty = true;
    bool _animationEnabled = false;
    bool _playbackEnabled = true;
    bool _compact = false;
};
#endif // SHIRONE_QT_WAVEWIDGET_H
