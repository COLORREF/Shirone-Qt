#pragma once

#include <QImage>

// 与相册生成器的缩略图长边一致。原图留给主图和灯箱使用。
inline constexpr int PreviewImageSide = 640;

inline QImage scaledPreview(const QImage &image, int maxSide = PreviewImageSide)
{
    if (maxSide <= 0 || qMax(image.width(), image.height()) <= maxSide)
        return image;
    return image.scaled(maxSide, maxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}
