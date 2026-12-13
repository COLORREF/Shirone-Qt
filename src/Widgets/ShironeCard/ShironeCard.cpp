//
// Created by TX on 2026/6/26.
//

#include "ShironeCard.h"

#include <QPainter>
#include <QPainterPath>

#include "Core/Paltette/Palette.h"
#include "Core/Theme/ThemeModeController.h"

ShironeCard::ShironeCard(QWidget *parent) :
    QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground, false);
    setAutoFillBackground(false);

    // 主题 / 色相切换 → 重绘
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&ShironeCard::update));
    connect(&ThemeModeController::controller(), &ThemeModeController::appThemeChange, this,
            QOverload<>::of(&ShironeCard::update));
}

void ShironeCard::setCornerRadius(const int radius)
{
    _cornerRadius = radius;
    update();
}

int ShironeCard::cornerRadius() const
{
    return _cornerRadius;
}

void ShironeCard::setBorderVisible(bool visible)
{
    _borderVisible = visible;
    update();
}

// ── 绘制圆角背景 + 边框（颜色从 Palette 获取） ──
void ShironeCard::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::RenderHint::Antialiasing);

    const QRectF r =
        rect().toRectF().adjusted(0, 0, -UiMetrics::ShironeCard::EdgeInset, -UiMetrics::ShironeCard::EdgeInset);

    // 背景
    QPainterPath bgPath;
    bgPath.addRoundedRect(r, _cornerRadius, _cornerRadius);
    painter.fillPath(bgPath, Palette::instance()[ColorRole::CardBg]);

    if (!_borderVisible)
        return;

    // 边框
    const QPen borderPen(Palette::instance()[ColorRole::LineDivider], UiMetrics::ShironeCard::BorderWidth);
    painter.setPen(borderPen);
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(r, _cornerRadius, _cornerRadius);
}
