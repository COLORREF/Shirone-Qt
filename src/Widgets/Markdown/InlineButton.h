#pragma once
#include "Style.h"
#include <QAbstractButton>
#include <QKeyEvent>
#include <QPainter>
#include <QToolTip>

namespace Markdown
{
    // 文字由共享排版器绘制，焦点、键盘激活和触摸点击交给原生按钮。
    class InlineButton final : public QAbstractButton
    {
    public:
        InlineButton(const Style &style, QWidget *parent) :
            QAbstractButton(parent),
            _style(style)
        {
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
        }

        bool exposed() const
        {
            return isChecked() || _preview;
        }
        void addContent(QWidget *child)
        {
            _content.append(child);
        }
        void refresh()
        {
            for (auto *child: std::as_const(_content))
                child->setVisible(exposed());
            parentWidget()->update(geometry());
        }
        void enableSpoiler()
        {
            _spoiler = true;
            setCheckable(true);
            setAccessibleName(tr("剧透"));
            connect(this, &QAbstractButton::clicked, this, [this] {
                _preview = false;
                refresh();
            });
        }

    protected:
        void focusInEvent(QFocusEvent *event) override
        {
            QAbstractButton::focusInEvent(event);
            if (!toolTip().isEmpty() &&
                (event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason))
                QToolTip::showText(mapToGlobal(rect().bottomLeft()), toolTip(), this);
        }
        void focusOutEvent(QFocusEvent *event) override
        {
            if (!toolTip().isEmpty())
                QToolTip::hideText();
            QAbstractButton::focusOutEvent(event);
        }
        void enterEvent(QEnterEvent *) override
        {
            if (_spoiler && !_style.touchTarget)
            {
                _preview = true;
                refresh();
            }
        }
        void leaveEvent(QEvent *) override
        {
            if (_preview)
            {
                _preview = false;
                refresh();
            }
        }
        void keyPressEvent(QKeyEvent *event) override
        {
            if (event->key() == Qt::Key_Enter || event->key() == Qt::Key_Return)
                click();
            else
                QAbstractButton::keyPressEvent(event);
        }
        void paintEvent(QPaintEvent *) override
        {
            if (!hasFocus())
                return;
            QPainter p(this);
            p.setPen(QPen(_style.primary, 2));
            if (mask().isEmpty())
                p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), Metrics::InlineRadius, Metrics::InlineRadius);
            else
                for (const auto &line: mask())
                    p.drawLine(line.bottomLeft(), line.bottomRight());
        }

    private:
        const Style &_style;
        bool _spoiler = false, _preview = false;
        QList<QWidget *> _content;
    };
} // namespace Markdown
