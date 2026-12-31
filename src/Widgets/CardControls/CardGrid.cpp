#include "CardGrid.h"
#include <utility>

CardGrid::CardGrid(QWidget *parent, int gap, std::function<int(int)> columns) :
    QWidget(parent),
    _gap(gap),
    _columns(std::move(columns))
{}

void CardGrid::display(QList<QWidget *> visible)
{
    for (auto *card: std::as_const(_visible))
        if (!visible.contains(card))
            card->hide();
    _visible = std::move(visible);
    arrange();
    for (auto *card: std::as_const(_visible))
        card->show();
}

void CardGrid::arrange()
{
    const int cols = _columns(width());
    const int w = qMax(1, (width() + _gap) / cols - _gap);
    int y = 0;
    for (int i = 0; i < _visible.size(); i += cols)
    {
        const int end = qMin(i + cols, int(_visible.size()));
        int height = 0;
        for (int j = i; j < end; ++j)
            height = qMax(height, _visible[j]->heightForWidth(w));
        for (int j = i; j < end; ++j)
            _visible[j]->setGeometry((j - i) * (w + _gap), y, w, height);
        y += height + _gap;
    }
    setFixedHeight(qMax(0, y - _gap));
}

void CardGrid::resizeEvent(QResizeEvent *)
{
    arrange();
}
