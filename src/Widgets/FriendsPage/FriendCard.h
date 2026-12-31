#pragma once

#include "Core/Home/HomeTypes.h"
#include "ImageProcessing/ImageRenderCache.h"
#include <QAbstractButton>

class FriendCard final : public QAbstractButton
{
    Q_OBJECT
public:
    FriendCard(const Home::Friend &item, int rem, QWidget *parent);
    QSize sizeHint() const override;
    int heightForWidth(int width) const override;

protected:
    void showEvent(QShowEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    int layoutContent(int width, QPainter *painter) const;
    int _rem;
    Home::Friend _item;
    ImageRenderCache _avatar;
};
