#pragma once

#include "Core/Home/HomeTypes.h"
#include "ImageProcessing/ImageRenderCache.h"
#include "Widgets/ViewportImage.h"
#include <QAbstractButton>

namespace Markdown
{
    class Lightbox;
    struct Style;
}

// 图集控件负责排版和绘制。按钮持有当前显示位置的图片，并为灯箱提供可复用的缩略图。
class PhotoButton : public QAbstractButton
{
    Q_OBJECT
public:
    enum class Mode
    {
        Preview,
        Original
    };

    explicit PhotoButton(QWidget *parent, Mode mode = Mode::Preview);
    void setPhoto(const Home::Photo &item, int index = 0);
    void reuseOriginal(const PhotoButton &preview);
    Markdown::Lightbox *openLightbox(const Markdown::Style &style, const QList<PhotoButton *> &tiles, int index) const;
    const QImage &image() const
    {
        return _image;
    }

signals:
    void imageLoaded(QSize sourceSize);

protected:
    const QPixmap &pixmap(ImageScaler::Fit fit = ImageScaler::Fit::Cover);
    bool loaded() const
    {
        return _loaded;
    }

private:
    void keyPressEvent(QKeyEvent *event) override;
    void setImage(const QImage &image, const QByteArray &animation);
    void clear();

    const Mode _mode;
    QUrl _original, _source;
    QImage _image;
    QByteArray _animation;
    bool _loaded = false, _hasOriginal = false;
    ImageRenderCache _cache;
    ViewportImage _request;
};
