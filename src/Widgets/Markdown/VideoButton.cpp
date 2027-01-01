#include "VideoButton.h"
#include "Document.h"
#include <QTimer>

namespace Markdown
{
    VideoButton::VideoButton(const QString &url, const Style &style, QWidget *parent) :
        QAbstractButton(parent),
        _style(style),
        _url(safeUrl(url, Resource::Image)),
        _viewport(this, [this](const QRect &area) { releaseOutside(area); })
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
    }

    const QImage &VideoButton::preview(const QRect &frame)
    {
        if (!_viewport.active() && !_url.isEmpty() && _viewport.visibleRect().intersects(frame))
        {
            auto *request = _viewport.watch();
            QTimer::singleShot(0, request, [this, request] { emit imageRequested(_url, request); });
        }
        return _image;
    }

    void VideoButton::setPreview(const QString &url, const QImage &image)
    {
        if (!_viewport.active() || url != _url)
            return;
        _image = image;
        update();
    }

    void VideoButton::releaseOutside(const QRect &area)
    {
        if (!area.intersects(rect()))
        {
            _viewport.stop();
            _image = {};
        }
    }
} // namespace Markdown
