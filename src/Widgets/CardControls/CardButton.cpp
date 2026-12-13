#include "Core/Defs.h"
#include "CardButton.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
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
    setFont(UiFont::make(ButtonMetrics::FontSize, ButtonMetrics::LabelWeight));
    if (style == Style::TonalText)
    {
        setFixedHeight(ButtonMetrics::TextHeight);
        QAbstractButton::setText(label);
        updateTextMetrics();
    }
    else
        setFixedSize(size, size);
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
}

void CardButton::setIconKind(SvgIcon::Kind icon)
{
    _icon = icon;
    update();
}

void CardButton::setLabel(const QString &label)
{
    QAbstractButton::setText(label);
    setAccessibleName(label);
    setToolTip(label);
    updateTextMetrics();
}

void CardButton::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    QColor foreground = colors[ColorRole::OnSurfaceVariant];
    QColor background = Qt::transparent;
    qreal radius = width() / 2.0;
    if (_style == Style::Standard)
    {
        foreground = colors[ColorRole::OnSurface];
    }
    else if (_style == Style::Filled)
    {
        background = colors[ColorRole::Primary];
        foreground = colors[ColorRole::OnPrimary];
    }
    else if (_style == Style::TonalText)
    {
        background = colors[ColorRole::SecondaryContainer];
        foreground = colors[ColorRole::OnSecondaryContainer];
        radius = ButtonMetrics::Radius;
    }
    else if (_style == Style::Close)
    {
        background = colors[ColorRole::BtnRegularBg];
        if (underMouse())
        {
            background = colors[ColorRole::ErrorContainer];
            foreground = colors[ColorRole::Error];
        }
    }
    else if (underMouse() || isChecked())
        foreground = colors[ColorRole::Primary];
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(background);
    painter.drawRoundedRect(rect(), radius, radius);
    if (underMouse() || isDown() || isChecked() || (_style == Style::Standard && hasFocus()))
    {
        QColor overlay = foreground;
        overlay.setAlphaF(isDown() || (_style == Style::Standard && hasFocus()) ? ButtonMetrics::PressedOpacity
                                                                                : ButtonMetrics::HoverOpacity);
        painter.setBrush(overlay);
        painter.drawRoundedRect(rect(), radius, radius);
    }
    const int iconSize = _style == Style::Standard ? UiMetrics::IconButton::StandardIconSize
                         : _style == Style::TonalText || width() <= ButtonMetrics::SmallMax ? ButtonMetrics::SmallIcon
                         : width() <= ButtonMetrics::MediumMax                              ? ButtonMetrics::MediumIcon
                                                                                            : ButtonMetrics::LargeIcon;
    QRectF iconRect((width() - iconSize) / 2.0, (height() - iconSize) / 2.0, iconSize, iconSize);
    if (_style == Style::TonalText)
    {
        painter.setFont(font());
        painter.setPen(foreground);
        painter.drawText(rect().adjusted(ButtonMetrics::TextLeft, 0, -ButtonMetrics::TextRight, 0), Qt::AlignVCenter,
                         text());
        iconRect.moveLeft(width() - ButtonMetrics::IconOffset);
    }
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

void CardButton::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::FontChange)
        updateTextMetrics();
    QAbstractButton::changeEvent(event);
}

void CardButton::updateTextMetrics()
{
    if (_style != Style::TonalText)
        return;
    // 与 paintEvent 的内边距保持一致：左右各 12px、文本与图标间隔 4px、图标 16px。
    setFixedWidth(fontMetrics().horizontalAdvance(text()) + ButtonMetrics::TextInsets);
}
