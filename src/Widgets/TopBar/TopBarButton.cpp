#include "TopBarButton.h"

#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Widgets/UiMotion.h"
#include <QPainter>
#include <cmath>
#include <QKeyEvent>

namespace M = UiMetrics::TopBar;
using Icon = UiMetrics::IconKind;

TopBarButton::TopBarButton(Role role, const QString &label, Icon icon, QWidget *parent) :
    QAbstractButton(parent),
    _role(role),
    _icon(icon)
{
    setText(label);
    setFocusPolicy(Qt::TabFocus);
    setAccessibleName(label);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    setRem(_rem);
    connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
}

void TopBarButton::setRem(int rem)
{
    _rem = rem;
    const auto weight = _role == Role::Brand ? M::NavWeight : _role == Role::Child ? M::BodyWeight : M::LabelWeight;
    if (_role == Role::Drawer || _role == Role::Child)
    {
        setFont(UiFont::make(_role == Role::Drawer ? M::DrawerFont : M::ChildFont,
                             _selected ? QFont::Bold : QFont::Medium));
        return;
    }
    setFont(UiFont::make(rem * (_role == Role::Brand ? M::BrandFontRem : M::LabelRem), weight, this));
}

void TopBarButton::setLink(const Home::NavLink &link)
{
    if (!link.children.isEmpty())
    {
        _trailing = _role == Role::Drawer ? Icon::ArchiveChevron : Icon::ArrowDown;
        if (_role == Role::Link)
        {
            auto *rotation = new UiMotion(this, M::ShortMs, M::Standard);
            connect(this, &QAbstractButton::toggled, rotation,
                    [this, rotation](bool open) { rotation->play(_arrowAngle, open ? 180 : 0); });
            connect(rotation, &UiMotion::valueChanged, this, [this](const QVariant &v) {
                _arrowAngle = v.toReal();
                update();
            });
        }
    }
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
    setRem(_rem);
    update();
}

int TopBarButton::preferredWidth() const
{
    const int label = qCeil(QFontMetricsF(font()).horizontalAdvance(text()));
    if (_role == Role::ThemeItem || _role == Role::Menu)
    {
        const auto leading = _icon == Icon::Count ? 0 : M::ActionIconRem + M::LinkPaddingRem;
        const auto trailing = _trailing == Icon::Count ? 0 : 1 + M::LinkPaddingRem;
        return label + qRound(_rem * (2 * M::MenuItemPaddingRem + leading + trailing));
    }
    if (_role == Role::Brand)
        return label + qRound(_rem * (1.5 + M::GapRem));
    const auto leading = _icon == Icon::Count ? 0 : M::LinkIconRem + 2 * M::GapRem;
    const auto trailing = _trailing == Icon::Count ? 0 : 1 + 2 * M::GapRem;
    return label + qRound(_rem * (2 * M::LinkPaddingRem + leading + trailing));
}

void TopBarButton::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        return click();
    QAbstractButton::keyPressEvent(event);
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
        role = themeItem ? ColorRole::OnTertiaryContainer : ColorRole::OnSecondaryContainer;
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
    const qreal radius = (menu && !_selected) || (row && isDown()) ? M::PressRadius : mid;
    if (_selected)
    {
        auto fill = blend(themeItem ? ColorRole::TertiaryContainer : ColorRole::SecondaryContainer);
        if (_role == Role::Link)
            fill.setAlphaF(std::lerp(1., M::ActiveBannerOpacity, _bannerRatio));
        p.setBrush(fill);
        p.drawRoundedRect(rect(), radius, radius);
    }
    if ((hover || isDown()) && _role != Role::Brand && !(themeItem && _selected))
    {
        auto layer = ink;
        layer.setAlphaF(isDown() ? M::PressedOpacity : M::HoverOpacity);
        p.setBrush(layer);
        p.drawRoundedRect(rect(), radius, radius);
    }
    if (hasFocus() && row)
    {
        p.setPen(QPen(colors[ColorRole::Primary], M::MenuFocus));
        p.setBrush(Qt::NoBrush);
        constexpr auto d = M::MenuFocus / 2;
        p.drawRoundedRect(rect().adjusted(d, d, -d, -d), radius, radius);
        p.setPen(Qt::NoPen);
    }
    if (_role == Role::Action)
    {
        const qreal size = r * M::ActionIconRem;
        SvgIcon::paint(p, _icon, {(width() - size) / 2, mid - size / 2, size, size}, ink);
        return;
    }

    const qreal inset = menu ? M::MenuItemPaddingRem : M::LinkPaddingRem;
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
    if (row && !menu)
        x = _role == Role::Child ? M::DrawerIcon : M::DrawerInset;
    if (_icon != Icon::Count)
    {
        const qreal size = menu                   ? r * M::ActionIconRem
                           : _role == Role::Child ? M::ChildIcon
                           : row                  ? M::DrawerIcon
                                                  : r * M::LinkIconRem;
        SvgIcon::paint(p, _icon, {x, mid - size / 2, size, size},
                       row && !menu && !_selected ? colors[ColorRole::OnSurfaceVariant] : ink);
        x += size + (menu                    ? r * M::LinkPaddingRem
                     : _role == Role::Drawer ? M::DrawerIcon
                     : row                   ? M::DrawerInset
                                             : 2 * gap);
    }
    qreal end = width() - (row ? r * inset : 0);
    if (_trailing != Icon::Count)
    {
        const qreal size = _role == Role::Menu          ? r
                           : _trailing == Icon::Outward ? r * M::LabelRem
                           : row                        ? r * M::ActionIconRem
                                                        : r;
        end -= size + (row ? 0 : r * M::LinkPaddingRem);
        p.save();
        const qreal angle = _role == Role::Drawer && isChecked() ? 180 : _arrowAngle;
        if (angle != 0)
        {
            const QPointF center(end + size / 2, mid);
            p.translate(center);
            p.rotate(angle);
            p.translate(-center);
        }
        SvgIcon::paint(p, _trailing, {end, mid - size / 2, size, size}, ink);
        p.restore();
    }
    p.setPen(ink);
    p.drawText(QRectF(x, 0, end - x, height()), Qt::AlignVCenter | Qt::AlignLeft,
               QFontMetricsF(font()).elidedText(text(), Qt::ElideRight, qMax(0., end - x)));
}
