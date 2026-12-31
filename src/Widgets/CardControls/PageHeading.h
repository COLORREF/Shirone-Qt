#pragma once
#include "Core/Defs.h"
#include <QTextLayout>
#include <QWidget>

class PageHeading final : public QWidget
{
public:
    enum class Level
    {
        Page,
        Section
    };
    PageHeading(QWidget *parent, int rem, UiMetrics::IconKind icon, const QString &title, const QString &summary,
                Level level = Level::Page);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *) override;

private:
    int px(int units) const
    {
        return qRound(units * _scale);
    }
    const qreal _scale;
    const UiMetrics::IconKind _icon;
    const int _side, _indent, _titleStep, _summaryGap, _summaryStep;
    QTextLayout _title, _summary;
};
