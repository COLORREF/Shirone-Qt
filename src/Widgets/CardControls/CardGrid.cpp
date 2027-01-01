#include "CardGrid.h"
#include "GridLayout.h"
#include "GridTile.h"
#include <QSet>
#include <utility>

CardGrid::CardGrid(QWidget *parent, int gap, std::function<int(int)> columns) :
    QWidget(parent),
    _gap(gap),
    _columns(std::move(columns))
{
    setFixedHeight(0);
}

void CardGrid::display(QList<QWidget *> visible)
{
    if (_visible == visible)
        return;
    // 沿用仍在结果中的控件，只有新匹配的卡片需要显示并播放入场动画。
    QSet<QWidget *> entering(visible.cbegin(), visible.cend());
    for (auto *card: std::as_const(_visible))
        if (!entering.remove(card))
            card->hide();
    _visible = std::move(visible);
    arrange();
    int index = 0;
    for (auto *card: std::as_const(_visible))
    {
        if (!entering.contains(card))
            continue;
        if (auto *tile = dynamic_cast<GridTile *>(card))
            tile->reveal(index++);
        card->show();
    }
}

void CardGrid::arrange()
{
    const int cols = _columns(width());
    const int w = qMax(1, (width() + _gap) / cols - _gap);
    setFixedHeight(arrangeGridRows(_visible, cols, w, _gap));
}

void CardGrid::resizeEvent(QResizeEvent *)
{
    arrange();
}
