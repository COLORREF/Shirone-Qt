#pragma once
#include <QElapsedTimer>
#include <QImage>
#include <QTimer>

class ShironeCard;

// 纹理固定在视口坐标系中。只缓存一个视口，滚动时无需重新合成。
class PageTexture final : public QObject
{
public:
    explicit PageTexture(QWidget *page);
    void setViewport(QWidget *viewport);
    void setScrolling(bool scrolling);
    void setFadingOut(bool active);
    void refreshBackground();
    void setCards(const QList<ShironeCard *> &cards);
    void paint(QPainter &painter, const QRect &area);

private:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void configure();
    void updatePlayback();
    void rebuild(QSize size, qreal dpr);
    void compose(QPointF offset);
    QPointF currentOffset() const;
    void advance();

    QWidget *_page;
    QWidget *_viewport;
    QList<ShironeCard *> _cards;
    QString _preset;
    QSize _tileSize;
    qreal _scale = 1;
    QImage _mask;
    QImage _colors;
    QImage _frame;
    QPointF _offset;
    qreal _dpr = 1;
    QElapsedTimer _elapsed;
    QTimer _timer;
    int _period = 0;
    int _phaseMs = 0;
    bool _scrolling = false;
    bool _fadingOut = false;
};
