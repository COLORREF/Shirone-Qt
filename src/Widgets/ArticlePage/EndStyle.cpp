#include "EndStyle.h"

namespace ArticleEnd
{
    Action::Action(QWidget *parent, Icon icon, const QString &label, Variant variant) :
        QAbstractButton(parent),
        _variant(variant)
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setLabel(icon, label);
    }

    void Action::setLabel(Icon icon, const QString &label)
    {
        _icon = icon;
        setText(label);
        setAccessibleName(label);
        update();
    }

    int Action::preferredWidth(Style s) const
    {
        return text().isEmpty() ? s.px(2.5) : s.labelWidth(text(), .875) + s.px(3.25);
    }

    void Action::place(Style s, const QRect &geometry)
    {
        _style = s;
        setGeometry(geometry);
        update();
    }

    void Action::paintEvent(QPaintEvent *)
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto s = _style;
        const int radius = height() > 40 ? 12 : height() / 2;
        const auto ink = color(_variant == Filled  ? Role::OnPrimary
                               : _variant == Plain ? Role::OnSurfaceVariant
                                                   : Role::OnSecondaryContainer);
        if (!isEnabled())
            p.setOpacity(.45);
        if (_variant != Plain)
            rounded(p, rect(), radius, color(_variant == Filled ? Role::Primary : Role::SecondaryContainer));
        if (underMouse() || isDown())
        {
            auto layer = ink;
            layer.setAlphaF(isDown() ? .14 : .08);
            rounded(p, rect(), radius, layer);
        }
        focusRing(p, this, radius);
        p.setFont(s.font(.875));
        const int size = s.px(text().isEmpty() ? 1.25 : 1.125);
        const int gap = text().isEmpty() ? 0 : s.px(.5);
        const auto label = p.fontMetrics().elidedText(text(), Qt::ElideRight, qMax(0, width() - size - gap - s.rem));
        const int x = (width() - size - gap - p.fontMetrics().horizontalAdvance(label)) / 2;
        SvgIcon::paint(p, _icon, QRect(x, (height() - size) / 2, size, size), ink);
        p.setPen(ink);
        p.drawText(rect().adjusted(x + size + gap, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, label);
    }
} // namespace ArticleEnd
