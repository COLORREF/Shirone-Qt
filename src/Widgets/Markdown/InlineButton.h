#pragma once
#include "Style.h"
#include <QAbstractButton>
#include <QKeyEvent>
#include <QPainter>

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

    protected:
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
    };
} // namespace Markdown
