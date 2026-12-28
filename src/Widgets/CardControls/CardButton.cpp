#include "Core/Defs.h"
#include "CardButton.h"
#include "Core/Paltette/Palette.h"
#include <QEvent>
#include <QPainter>

namespace ButtonMetrics = UiMetrics::Button;

CardButton::CardButton(SvgIcon::Kind icon, const QString &label, Style style, int size, QWidget *parent) :
    QAbstractButton(parent),
    _icon(icon),
    _style(style)
{
    setAccessibleName(label);
    setToolTip(label);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setFixedSize(size, size);
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
}

void CardButton::setIconKind(SvgIcon::Kind icon)
{
    _icon = icon;
    update();
}

void CardButton::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    QColor foreground = colors[ColorRole::OnSurfaceVariant];
    QColor background = Qt::transparent;
    qreal radius = width() / 2.0;
    if (_style == Style::Filled)
    {
        background = colors[ColorRole::Primary];
        foreground = colors[ColorRole::OnPrimary];
    }
    else if (underMouse() || isChecked())
        foreground = colors[ColorRole::Primary];
    QPainter painter(this);
    if (!isEnabled())
        painter.setOpacity(UiMetrics::Button::DisabledOpacity);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(background);
    painter.drawRoundedRect(rect(), radius, radius);
    if (underMouse() || isDown() || isChecked())
    {
        QColor overlay = foreground;
        overlay.setAlphaF(isDown() ? ButtonMetrics::PressedOpacity : ButtonMetrics::HoverOpacity);
        painter.setBrush(overlay);
        painter.drawRoundedRect(rect(), radius, radius);
    }
    const int iconSize = width() <= ButtonMetrics::SmallMax    ? ButtonMetrics::SmallIcon
                         : width() <= ButtonMetrics::MediumMax ? ButtonMetrics::MediumIcon
                                                               : ButtonMetrics::LargeIcon;
    QRectF iconRect((width() - iconSize) / 2.0, (height() - iconSize) / 2.0, iconSize, iconSize);
    SvgIcon::paint(painter, _icon, iconRect, foreground);
    if (hasFocus())
    {
        painter.setPen(QPen(colors[ColorRole::Primary], ButtonMetrics::FocusWidth));
        painter.setBrush(Qt::NoBrush);
        const int inset = ButtonMetrics::FocusWidth / 2;
        painter.drawRoundedRect(rect().adjusted(inset, inset, -inset, -inset), radius, radius);
    }
}

void CardButton::enterEvent(QEnterEvent *event)
{
    QAbstractButton::enterEvent(event);
    update();
}

void CardButton::leaveEvent(QEvent *event)
{
    QAbstractButton::leaveEvent(event);
    update();
}
