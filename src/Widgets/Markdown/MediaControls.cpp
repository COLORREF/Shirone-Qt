#include "MediaControls.h"
#include <QApplication>
#include <QKeyEvent>
#include <QPainter>
#include <QScroller>

namespace Markdown
{
    MediaButton::MediaButton(QWidget *parent, const Style &style, Icon icon, const QString &label, bool photo) :
        QAbstractButton(parent),
        _style(style),
        _photo(photo)
    {
        setAction(icon, label);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
    }

    void MediaButton::setAction(Icon icon, const QString &label)
    {
        _icon = icon;
        setToolTip(label);
        setAccessibleName(label);
        update();
    }

    void MediaButton::setRevealed(bool revealed)
    {
        if (_revealed == revealed)
            return;
        _revealed = revealed;
        update();
    }

    void MediaButton::paintEvent(QPaintEvent *)
    {
        if (!_revealed && !underMouse() && !hasFocus() && _icon == Icon::Link)
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor ink = _photo ? Qt::white : _style.onPrimaryContainer;
        const qreal radius = _photo ? (_style.compact ? 8 : 12) : width() / 2.;
        QColor bg = _photo ? QColor(Qt::black) : ink;
        bg.setAlphaF(_photo ? (isDown() ? .65 : underMouse() ? .55 : .4) : (isDown() ? .12 : underMouse() ? .08 : 0));
        p.setBrush(bg);
        p.setPen(hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange) ? QPen(ink, 2) : QPen(Qt::NoPen));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), radius, radius);
        const int size = qMin(width() - 4, _photo ? 24 : width() <= 32 ? (_icon == Icon::More ? 20 : 18) : 22);
        QRectF target(0, 0, size, size);
        target.moveCenter(QRectF(rect()).center());
        if (!isEnabled())
            p.setOpacity(.45);
        _style.icon(p, _icon, target, ink);
    }

    MediaOverlay::MediaOverlay(QWidget *owner) :
        QWidget(owner->window()),
        _previousFocus(QApplication::focusWidget())
    {
        setAttribute(Qt::WA_DeleteOnClose);
        setFocusPolicy(Qt::StrongFocus);
        parentWidget()->installEventFilter(this);
        connect(owner, &QObject::destroyed, this, &QWidget::close);
    }

    void MediaOverlay::open()
    {
        for (auto *scroller: QScroller::activeScrollers())
            scroller->stop();
        setGeometry(parentWidget()->rect());
        show();
        raise();
        setFocus();
    }

    bool MediaOverlay::eventFilter(QObject *watched, QEvent *event)
    {
        if (watched == parentWidget() && event->type() == QEvent::Resize)
            setGeometry(parentWidget()->rect());
        return false;
    }

    bool MediaOverlay::focusNextPrevChild(bool next)
    {
        auto *item = focusWidget();
        if (!item)
            item = this;
        do
        {
            item = next ? item->nextInFocusChain() : item->previousInFocusChain();
            if ((item == this || isAncestorOf(item)) && item->isVisible() && item->isEnabled() &&
                (item->focusPolicy() & Qt::TabFocus))
            {
                item->setFocus(next ? Qt::TabFocusReason : Qt::BacktabFocusReason);
                return true;
            }
        } while (item != this);
        return true;
    }

    void MediaOverlay::keyPressEvent(QKeyEvent *event)
    {
        if (event->key() == Qt::Key_Escape)
            close();
        event->accept();
    }
    void MediaOverlay::hideEvent(QHideEvent *)
    {
        if (_previousFocus && _previousFocus->isVisible())
            _previousFocus->setFocus();
    }
    void MediaOverlay::wheelEvent(QWheelEvent *event)
    {
        event->accept();
    }
    void MediaOverlay::mousePressEvent(QMouseEvent *event)
    {
        event->accept();
    }
} // namespace Markdown
