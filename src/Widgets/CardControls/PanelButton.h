#pragma once

#include "Core/SizeManager/Interaction.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include <QAbstractButton>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>

// 分段选择和归档条目使用同一套焦点、按压反馈和键盘激活规则。
class PanelButton : public QAbstractButton
{
public:
    struct Scale
    {
        int rem;
        bool stacked = false;
        int px(int units) const
        {
            return qRound(qreal(units) * rem / UiMetrics::Viewport::NormalRem);
        }
    };

    PanelButton(QWidget *parent, Scale scale, const QString &label, int height = 0) :
        QAbstractButton(parent),
        s(scale)
    {
        setText(label);
        setAccessibleName(label);
        if (height)
            setFixedHeight(Interaction::target(s.px(height)));
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setAttribute(Qt::WA_Hover);
        connect(&colors, &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
    }

protected:
    const Scale s;
    Palette &colors = Palette::instance();
    bool active() const
    {
        return underMouse() || isDown() || hasFocus();
    }
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            return click();
        QAbstractButton::keyPressEvent(event);
    }
    virtual void draw(QPainter &p) = 0;
    virtual QPainterPath shape() const
    {
        QPainterPath path;
        path.addRoundedRect(rect(), s.px(UiMetrics::PanelButton::ItemRadius), s.px(UiMetrics::PanelButton::ItemRadius));
        return path;
    }
    void paintEvent(QPaintEvent *) final
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.save();
        draw(p);
        p.restore();
        if (active())
        {
            auto state = colors[ColorRole::Primary];
            state.setAlphaF(isDown() ? UiMetrics::PanelButton::Pressed : UiMetrics::PanelButton::Hover);
            const auto path = shape();
            p.fillPath(path, state);
            if (hasFocus())
            {
                p.setClipPath(path);
                p.setPen(QPen(colors[ColorRole::Primary], 2 * UiMetrics::PanelButton::Focus));
                p.setBrush(Qt::NoBrush);
                p.drawPath(path);
            }
        }
    }

    void label(QPainter &p, QRect area, const QString &value, ColorRole role, int size,
               QFont::Weight weight = QFont::Normal, Qt::Alignment align = Qt::AlignLeft) const
    {
        p.setFont(UiFont::make(s.px(size), weight));
        p.setPen(colors[role]);
        p.drawText(area, align | Qt::AlignVCenter, p.fontMetrics().elidedText(value, Qt::ElideRight, area.width()));
        p.setPen(Qt::NoPen);
    }
};
