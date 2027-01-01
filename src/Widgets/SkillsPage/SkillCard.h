#pragma once

#include "Core/Home/HomeTypes.h"
#include "Widgets/CardControls/GridEntry.h"
#include "Widgets/CardControls/GridReveal.h"
#include <QWidget>

class QProgressBar;

class SkillCard final : public QWidget, public GridEntry
{
    Q_OBJECT
public:
    SkillCard(const Home::Skill &item, int rem, QWidget *parent);
    int heightForWidth(int width) const override;
    void reveal(int index) override
    {
        _reveal.play(index);
    }

private:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    int layoutContent(int width, QPainter *painter) const;
    const Home::Skill _item;
    const int _rem;
    GridReveal _reveal{this};
    QProgressBar *_meter;
};
