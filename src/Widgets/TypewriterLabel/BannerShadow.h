#pragma once

#include <QGraphicsDropShadowEffect>
#include <QPixmap>

// 横幅移动时复用文字和阴影。只在文字、布局、主题或设备像素比改变后重新生成。
class BannerShadow final : public QGraphicsDropShadowEffect
{
public:
    explicit BannerShadow(QWidget *owner);
    void invalidate();
    void setScrolling(bool active);
    void setTextBounds(const QRect &bounds);

protected:
    void draw(QPainter *painter) override;

private:
    QWidget *_owner;
    QString _text;
    QRect _textBounds;
    QRect _area;
    QPixmap _image;
    bool _scrolling = false;
    bool _deferred = false;
};
