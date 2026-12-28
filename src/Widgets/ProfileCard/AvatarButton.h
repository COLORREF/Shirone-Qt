//
// Created by TX on 2026/6/23.
//

#ifndef SHIRONE_QT_AVATARBUTTON_H
#define SHIRONE_QT_AVATARBUTTON_H

#include <QPushButton>
#include "Widgets/UiMotion.h"
#include <QTimer>
#include "ImageProcessing/ImageRenderCache.h"

/**
 * 头像按钮 — 圆角图片 + 可点击跳转
 *
 * 参考 Shirone Profile 卡片的头像区域：
 *   - 不绘制 QPushButton 默认样式，只在 paintEvent 中绘制图片
 *   - 12px 圆角、等比缩放居中显示
 *   - 按目标物理像素预缩放，缓存同时跟踪控件尺寸与 DPR
 */
class AvatarButton : public QPushButton
{
    Q_OBJECT

public:
    explicit AvatarButton(QWidget *parent);

    /// 设置原始头像图片
    void setAvatarPixmap(const QPixmap &pixmap);

protected:
    void resizeEvent(QResizeEvent *event) override;

    void paintEvent(QPaintEvent *event) override;

    bool event(QEvent *event) override;

private slots:
    /// 保持正方形并请求重绘
    void recalcSizeAndPixmap();

private:
    void updateFeedback();
    UiMotion _feedback{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
    qreal _progress = 0;
    ImageRenderCache _image;
    QTimer _resizeTimer;

    void rebuildCache();
};

#endif // SHIRONE_QT_AVATARBUTTON_H
