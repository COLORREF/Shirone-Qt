#pragma once

#include "ImageProcessing/ImageRenderCache.h"
#include "Widgets/ViewportImage.h"
#include <functional>

// 随宿主进入视口加载，离开保留范围时同时释放源图和缩放结果。
class CardImage final
{
public:
    CardImage(QWidget *owner, const QString &url, int maxSide = 0, std::function<void()> failed = {});
    const QPixmap &pixmap(QSize size, qreal dpr, ImageScaler::Fit fit = ImageScaler::Fit::Cover) const;

private:
    mutable ImageRenderCache _cache;
    ViewportImage _request;
};
