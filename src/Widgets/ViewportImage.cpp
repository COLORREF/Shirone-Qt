#include "ViewportImage.h"
#include "Core/AppResources/AppResources.h"
#include <QEvent>
#include <QWidget>

ViewportImage::ViewportImage(QWidget *owner, Ready ready, std::function<void()> clear) :
    ImageViewport(owner,
                  [this](const QRect &area) {
                      if (area.isEmpty())
                          release();
                  }),
    _ready(std::move(ready)),
    _clear(std::move(clear))
{}

void ViewportImage::setSource(const QUrl &url)
{
    if (_url == url)
        return;
    release();
    _url = url;
    static_cast<QWidget *>(parent())->update();
}

bool ViewportImage::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Paint && !active() && !_url.isEmpty() && !visibleRect().isEmpty())
        AppResources::instance().loadImage(_url, watch(), _ready);
    return ImageViewport::eventFilter(watched, event);
}

void ViewportImage::release()
{
    if (!active())
        return;
    stop();
    _clear();
}
