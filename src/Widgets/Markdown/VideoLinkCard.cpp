#include "VideoLinkCard.h"
#include <QJsonObject>
#include <QKeyEvent>
#include <QPainter>
#include <QUrl>

namespace Markdown
{
    using namespace Metrics;

    VideoLinkCard::VideoLinkCard(const QJsonObject &data, const Style &style, QWidget *parent) :
        VideoButton(data["logo_url"].toString(), style, parent),
        _host(QUrl(data["href"].toString()).host())
    {
        setText(data["title"].toString());
        setToolTip(data["href"].toString());
        setAccessibleName(tr("在浏览器中打开视频 %1").arg(text()));
        setAccessibleDescription(_host);
    }

    int VideoLinkCard::heightForWidth(int) const
    {
        return 2 * Gap + 3 * _style.rem;
    }

    void VideoLinkCard::paintLogo(QPainter &p, const QRect &tile)
    {
        const auto &logo = preview(tile);
        p.setPen(Qt::NoPen);
        p.setBrush(logo.isNull() ? _style.primaryContainer : _style.lowest);
        p.drawRoundedRect(tile, Radius, Radius);
        if (logo.isNull())
        {
            const int inset = tile.width() / 4;
            _style.icon(p, Icon::Video, tile.adjusted(inset, inset, -inset, -inset), _style.onPrimaryContainer);
            return;
        }
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(tile.adjusted(Small, Small, -Small, -Small), logo);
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
