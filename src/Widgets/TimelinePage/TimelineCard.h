#pragma once

#include "Core/Home/HomeTypes.h"
#include "Widgets/CardControls/GridEntry.h"
#include "Widgets/CardControls/GridReveal.h"
#include <QWidget>

class CardFlow;

class TimelineCard final : public QWidget, public GridEntry
{
    Q_OBJECT
public:
    TimelineCard(const Home::TimelineItem &item, const Home::Category &category, int rem, bool narrow, QWidget *parent);
    int heightForWidth(int width) const override;
    void setEdges(bool first, bool last);
    void reveal(int index) override
    {
        _reveal.play(index);
    }

signals:
    void linkRequested(const QUrl &url);

private:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    int layoutContent(int width, QPainter *painter) const;
    int metadata(int width, QPainter *painter) const;
    int details(int width, QPainter *painter) const;
    void drawRail(QPainter &painter) const;
    int gapAfter() const
    {
        return _last ? 0 : _narrow ? 8 : 16;
    }
    const Home::TimelineItem _item;
    const Home::Category _category;
    const int _rem, _marker, _left, _inset;
    const bool _narrow;
    bool _first = false, _last = false;
    CardFlow *_actions = nullptr;
    GridReveal _reveal{this};
};
