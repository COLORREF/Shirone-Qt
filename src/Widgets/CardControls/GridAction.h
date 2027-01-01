#pragma once

#include "GridReveal.h"
#include "PanelButton.h"
#include "Widgets/SvgIcon/SvgIcon.h"

// 卡片的文字链接跟随宿主入场，链接目标和打开方式由宿主决定。
class GridAction final : public PanelButton
{
public:
    enum class Style
    {
        Compact,
        Pill
    };

    GridAction(const QString &label, SvgIcon::Kind icon, int rem, const GridReveal &reveal, QWidget *parent,
               Style style = Style::Compact) :
        PanelButton(parent, {rem}, label),
        _icon(icon),
        _reveal(reveal),
        _pill(style == Style::Pill),
        _inset(_pill ? 12 : rem),
        _side(_pill ? rem : s.px(20)),
        _lead(_inset + _side + (_pill ? 4 : s.px(8)))
    {
        setFont(UiFont::make(s.px(14), QFont::Medium));
    }

    QSize sizeHint() const override
    {
        const int width = qCeil(QFontMetricsF(font()).horizontalAdvance(text()));
        return {_lead + width + _inset, Interaction::target(_pill ? 40 : s.px(32))};
    }

private:
    QPainterPath shape() const override
    {
        QPainterPath path;
        const qreal radius = _pill ? height() / 2. : 12.;
        path.addRoundedRect(rect(), radius, radius);
        return path;
    }

    void draw(QPainter &p) override
    {
        _reveal.apply(p, s.rem);
        SvgIcon::paint(p, _icon, QRect(_inset, (height() - _side) / 2, _side, _side), colors[ColorRole::Primary]);
        label(p, rect().adjusted(_lead, 0, -_inset, 0), text(), ColorRole::Primary, 14, QFont::Medium);
    }

    const SvgIcon::Kind _icon;
    const GridReveal &_reveal;
    const bool _pill;
    const int _inset, _side, _lead;
};
