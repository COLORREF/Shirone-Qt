#pragma once

#include "Core/Home/HomeTypes.h"
#include "ImageProcessing/ImageRenderCache.h"
#include "Widgets/UiMotion.h"
#include <QAbstractButton>

class CompassTile final : public QAbstractButton
{
public:
    CompassTile(const Home::CompassEntry &entry, int rem, QWidget *parent);
    int heightForWidth(int width) const override;
    void reveal(int index);

private:
    bool event(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *) override;
    int layoutContent(int width, QPainter *painter) const;
    void requestImage();
    void paintIcon(QPainter &p, const QRect &box) const;

    const int _rem;
    const UiMetrics::IconKind _icon;
    QString _initial, _note, _imageUrl;
    ImageRenderCache _image;
    UiMotion _hover{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
    UiMotion _reveal{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
};
