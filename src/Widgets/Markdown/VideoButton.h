#pragma once
#include "Style.h"
#include "../ImageViewport.h"
#include <QAbstractButton>
#include <QImage>

namespace Markdown
{
    // 原生视频的封面和平台外链的图标共用正文图片请求，均不进入文章灯箱。
    class VideoButton : public QAbstractButton
    {
        Q_OBJECT
    public:
        void setPreview(const QString &url, const QImage &image);
        void releaseOutside(const QRect &area);

    signals:
        void imageRequested(const QString &url, QObject *request);

    protected:
        VideoButton(const QString &url, const Style &style, QWidget *parent);
        const QImage &preview(const QRect &frame);
        const Style &_style;

    private:
        const QString _url;
        QImage _image;
        ImageViewport _viewport;
    };
} // namespace Markdown
