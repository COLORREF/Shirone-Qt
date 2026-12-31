#include "VideoLinkCard.h"
#include "Document.h"
#include <QJsonObject>
#include <QKeyEvent>
#include <QPainter>
#include <QTimer>
#include <QUrl>

namespace Markdown
{
    using namespace Metrics;

    VideoLinkCard::VideoLinkCard(const QJsonObject &data, const Style &style, QWidget *parent) :
        QAbstractButton(parent),
        _style(style),
        _host(QUrl(data["href"].toString()).host()),
        _logoUrl(safeUrl(data["logo_url"].toString(), Resource::Image)),
        _viewport(this, [this](const QRect &area) {
            if (area.isEmpty())
            {
                _viewport.stop();
                _logo = {};
            }
        })
    {
        setText(data["title"].toString());
        setToolTip(data["href"].toString());
        setAccessibleName(tr("在浏览器中打开视频 %1").arg(text()));
        setAccessibleDescription(_host);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
    }

    int VideoLinkCard::heightForWidth(int) const
    {
        return 2 * Gap + 3 * _style.rem;
    }

    void VideoLinkCard::setLogo(const QString &url, const QImage &image)
    {
        if (!_viewport.active() || url != _logoUrl)
            return;
        _logo = image;
        update();
    }

    void VideoLinkCard::paintLogo(QPainter &p, const QRect &tile)
    {
        if (!_viewport.active() && !_logoUrl.isEmpty() && !_viewport.visibleRect().isEmpty())
        {
            auto *request = _viewport.watch();
            QTimer::singleShot(0, request, [this, request] { emit imageRequested(_logoUrl, request); });
        }
        p.setPen(Qt::NoPen);
        p.setBrush(_logo.isNull() ? _style.primaryContainer : _style.lowest);
        p.drawRoundedRect(tile, Radius, Radius);
        if (_logo.isNull())
        {
            const int inset = tile.width() / 4;
            _style.icon(p, Icon::Video, tile.adjusted(inset, inset, -inset, -inset), _style.onPrimaryContainer);
            return;
        }
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(tile.adjusted(Small, Small, -Small, -Small), _logo);
    }

    void VideoLinkCard::keyPressEvent(QKeyEvent *event)
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        {
            if (!event->isAutoRepeat())
                click();
            return;
        }
        QAbstractButton::keyPressEvent(event);
    }

    void VideoLinkCard::paintEvent(QPaintEvent *)
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool focused = hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange);
        p.setPen(focused ? QPen(_style.primary, 2) : QPen(Qt::NoPen));
        p.setBrush(isDown() ? _style.highest : underMouse() ? _style.high : _style.low);
        p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), Gap, Gap);

        const int rem = _style.rem;
        const int side = height() - 2 * Gap;
        const int arrow = qRound(1.25 * rem);
        const int right = width() - Gap - arrow;
        int left = Gap;
        if (right - left >= side + Medium + 8 * rem)
        {
            paintLogo(p, QRect(left, Gap, side, side));
            left += side + Medium;
        }

        auto font = _style.font;
        font.setPixelSize(qRound(CodeSize * rem));
        font.setWeight(QFont::Medium);
        p.setFont(font);
        const auto action = tr("在浏览器中打开");
        const int actionWidth = p.fontMetrics().horizontalAdvance(action);
        const bool wide = right - left >= actionWidth + Bar + Gap + 10 * rem;
        const int space = right - left - (wide ? actionWidth + Bar + Gap : Small);
        const int line = side / 2;
        p.setPen(_style.primary);
        _style.icon(p, Icon::Outward, QRect(right, (height() - arrow) / 2, arrow, arrow), _style.primary);
        if (wide)
            p.drawText(QRect(right - Bar - actionWidth, 0, actionWidth, height()), Qt::AlignVCenter, action);
        p.setPen(wide ? _style.muted : _style.primary);
        p.drawText(QRect(left, Gap + line, space, line), Qt::AlignVCenter,
                   p.fontMetrics().elidedText(wide ? _host : action, Qt::ElideRight, space));

        font.setPixelSize(rem);
        font.setWeight(QFont::DemiBold);
        p.setFont(font);
        p.setPen(_style.text);
        p.drawText(QRect(left, Gap, space, line), Qt::AlignVCenter,
                   p.fontMetrics().elidedText(text(), Qt::ElideRight, space));
    }
} // namespace Markdown
