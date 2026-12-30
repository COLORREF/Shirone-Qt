#pragma once
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QAbstractButton>
#include <QPainter>

namespace ArticleEnd
{
    using Icon = SvgIcon::Kind;
    using Role = ColorRole;

    inline QColor color(Role role)
    {
        return Palette::instance()[role];
    }

    inline void rounded(QPainter &p, const QRectF &rect, qreal radius, QColor fill)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(fill);
        p.drawRoundedRect(rect, radius, radius);
    }

    struct Style
    {
        int rem;
        int px(qreal units) const
        {
            return qRound(units * rem);
        }
        QFont font(qreal units = 1, bool bold = false) const
        {
            return UiFont::make(px(units), bold ? QFont::Bold : QFont::Normal);
        }
        int labelWidth(const QString &text, qreal size = 1, bool bold = false) const
        {
            return qCeil(QFontMetricsF(font(size, bold)).horizontalAdvance(text));
        }
        void text(QPainter &p, QRect rect, const QString &label, Role role, qreal size = 1, bool bold = false,
                  Qt::Alignment alignment = Qt::AlignLeft) const
        {
            p.setFont(font(size, bold));
            p.setPen(color(role));
            p.drawText(rect, alignment | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(label, Qt::ElideRight, rect.width()));
        }
    };

    inline void focusRing(QPainter &p, const QWidget *button, qreal radius)
    {
        if (button->hasFocus())
        {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(color(Role::Primary), 2));
            p.drawRoundedRect(button->rect().adjusted(1, 1, -1, -1), radius, radius);
        }
    }

    class Action final : public QAbstractButton
    {
    public:
        enum Variant
        {
            Tonal,
            Filled,
            Plain
        };
        Action(QWidget *parent, Icon icon, const QString &label, Variant variant = Tonal);
        void setLabel(Icon icon, const QString &label);
        int preferredWidth(Style s) const;
        void place(Style s, const QRect &geometry);

    private:
        void paintEvent(QPaintEvent *) override;
        Icon _icon;
        Variant _variant;
        Style _style{UiMetrics::Viewport::NormalRem};
    };
} // namespace ArticleEnd
