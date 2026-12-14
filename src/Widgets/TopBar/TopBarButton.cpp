#include "TopBarButton.h"

#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QPainter>
#include <cmath>

namespace M = UiMetrics::TopBar;
using Icon = UiMetrics::IconKind;

TopBarButton::TopBarButton(Role role, const QString &label, Icon icon, QWidget *parent) :
    QAbstractButton(parent),
    _role(role),
    _icon(icon)
{
    setText(label);
    setAccessibleName(label);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    setRem(_rem);
    connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
}

void TopBarButton::setRem(int rem)
{
    _rem = rem;
    const bool navigation = _role == Role::Brand || _role == Role::Link;
    const auto weight = navigation ? M::NavWeight : _role == Role::Child ? M::BodyWeight : M::LabelWeight;
    setFont(UiFont::make(rem * (_role == Role::Brand ? M::BrandFontRem : M::LabelRem), weight, this));
}

void TopBarButton::setLink(const Home::NavLink &link)
{
    if (!link.children.isEmpty())
        _trailing = Icon::ArrowDown;
    else if (!link.url.isRelative())
        _trailing = Icon::Outward;
}

void TopBarButton::setSymbol(Icon icon)
{
    _icon = icon;
    update();
}

void TopBarButton::setBannerRatio(qreal ratio)
{
    _bannerRatio = ratio;
    update();
}

void TopBarButton::setSelected(bool selected)
{
    _selected = selected;
    update();
}

int TopBarButton::preferredWidth() const
{
    const int label = qCeil(QFontMetricsF(font()).horizontalAdvance(text()));
    if (_role == Role::ThemeItem)
        return label + qRound(_rem * (3 * M::LinkPaddingRem + M::ActionIconRem));
    if (_role == Role::Brand)
        return label + qRound(_rem * (1.5 + M::GapRem));
    const auto leading = _icon == Icon::Count ? 0 : M::LinkIconRem + M::GapRem;
    const auto trailing = _trailing == Icon::Count ? 0 : 1 + M::GapRem;
    return label + qRound(_rem * (2 * M::LinkPaddingRem + leading + trailing));
}

void TopBarButton::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    const bool hover = underMouse() || hasFocus();
    const bool themeItem = _role == Role::ThemeItem;
    const bool menu = themeItem || _role == Role::Menu;
    const bool row = menu || _role == Role::Drawer || _role == Role::Child;
    const bool variant = _role == Role::Link && !_selected && !hover;
    auto role = variant ? ColorRole::OnSurfaceVariant : ColorRole::OnSurface;
    if (_selected)
        role = themeItem ? ColorRole::OnTertiaryContainer : row ? ColorRole::OnSecondaryContainer : ColorRole::Primary;
    const auto blend = [&](ColorRole base) {
        auto white = colors[ColorRole::BannerText];
        if (variant)
            white.setAlphaF(M::BannerVariantOpacity);
        return QColor::fromRgbF(std::lerp(colors[base].redF(), white.redF(), _bannerRatio),
                                std::lerp(colors[base].greenF(), white.greenF(), _bannerRatio),
                                std::lerp(colors[base].blueF(), white.blueF(), _bannerRatio),
                                std::lerp(1., white.alphaF(), _bannerRatio));
    };
    auto ink = blend(role);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    const qreal r = _rem;
    const qreal mid = height() / 2.;
    const qreal gap = r * M::GapRem;
    const qreal radius = menu ? r * M::LinkPaddingRem : mid;
    if (row && _selected)
    {
        p.setBrush(colors[themeItem ? ColorRole::TertiaryContainer : ColorRole::SecondaryContainer]);
        p.drawRoundedRect(rect(), radius, radius);
    }
    if ((hover || isDown()) && _role != Role::Brand && !(themeItem && _selected))
    {
        auto layer = ink;
        layer.setAlphaF(isDown() ? M::PressedOpacity : M::HoverOpacity);
        p.setBrush(layer);
        p.drawRoundedRect(rect(), radius, radius);
    }
    if (_role == Role::Action)
    {
        const qreal size = r * M::ActionIconRem;
        SvgIcon::paint(p, _icon, {(width() - size) / 2, mid - size / 2, size, size}, ink);
        return;
    }

    const qreal inset = _role == Role::Menu ? M::MenuItemPaddingRem : row && !menu ? 1 : M::LinkPaddingRem;
    qreal x = r * inset;
    if (_role == Role::Brand)
    {
        const qreal h = r * (hover ? M::MarkHoverRem : M::MarkHeightRem);
        p.setBrush(blend(ColorRole::Primary));
        p.drawRoundedRect(QRectF(r / 2, mid - h / 2, gap, h), gap / 2, gap / 2);
        if (hover)
            ink = p.brush().color();
        x = r + gap;
    }
    if (_role == Role::Link && _selected)
    {
        p.setBrush(ink);
        p.drawRoundedRect(QRectF(x, height() - M::Underline, width() - 2 * x, M::Underline), M::Underline,
                          M::Underline);
    }
    if (_role == Role::Child)
        x += r;
    if (_icon != Icon::Count)
    {
        const qreal size = r * (themeItem ? M::ActionIconRem
                                : menu    ? M::MenuIconRem
                                : row     ? M::DrawerIconRem
                                          : M::LinkIconRem);
        SvgIcon::paint(p, _icon, {x, mid - size / 2, size, size},
                       row && !menu && !_selected ? colors[ColorRole::OnSurfaceVariant] : ink);
        x += size + (row ? r * M::LinkPaddingRem : gap);
    }
    qreal end = width() - (row ? r * inset : 0);
    if (_trailing != Icon::Count)
    {
        const qreal size = _trailing == Icon::Outward ? r * M::LabelRem : row ? r * M::ActionIconRem : r;
        end -= size + (row ? 0 : r * M::LinkPaddingRem);
        p.save();
        if (isChecked())
        {
            p.translate(2 * end + size, height());
            p.rotate(180);
        }
        SvgIcon::paint(p, _trailing, {end, mid - size / 2, size, size}, ink);
        p.restore();
    }
    p.setPen(ink);
    p.drawText(QRectF(x, 0, end - x, height()), Qt::AlignVCenter | Qt::AlignLeft,
               QFontMetricsF(font()).elidedText(text(), Qt::ElideRight, qMax(0., end - x)));
}
