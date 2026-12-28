#pragma once
#include "Core/Defs.h"
#include <QAbstractButton>
#include <QSlider>

namespace DisplayControls
{
    using Icon = UiMetrics::IconKind;

    class Slider final : public QSlider
    {
    public:
        enum Field
        {
            Hue,
            Scale,
            Opacity
        };
        Slider(Field field, const QString &label, QWidget *parent);

    private:
        void paintEvent(QPaintEvent *) override;
        void mousePressEvent(QMouseEvent *event) override;
        void mouseMoveEvent(QMouseEvent *event) override;
        void mouseReleaseEvent(QMouseEvent *) override;
        void mouseDoubleClickEvent(QMouseEvent *) override;
        void keyPressEvent(QKeyEvent *event) override;
        void wheelEvent(QWheelEvent *event) override;
        void seek(qreal x);
        void applyValue(bool reset);

        Field _field;
    };

    class Button final : public QAbstractButton
    {
    public:
        enum Kind
        {
            Tab,
            Style,
            Texture,
            Segment,
            Motion,
            Reset,
            Close,
            Action
        };
        Button(QWidget *parent, int rem, Kind kind, const QString &label, Icon icon = Icon::Count);

    private:
        void nextCheckState() override {}
        void paintEvent(QPaintEvent *) override;
        void keyPressEvent(QKeyEvent *event) override;
        void paintPreview(QPainter &p, QRectF box, QColor ink) const;

        qreal _scale;
        Kind _kind;
        Icon _icon;
    };
} // namespace DisplayControls
