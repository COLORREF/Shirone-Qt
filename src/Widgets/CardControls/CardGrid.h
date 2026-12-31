#pragma once

#include <QWidget>
#include <functional>

// 按可用宽度决定列数，同一行的卡片取最高内容高度。筛选不改变列宽。
class CardGrid final : public QWidget
{
public:
    CardGrid(QWidget *parent, int gap, std::function<int(int)> columns);
    void display(QList<QWidget *> visible);
    void arrange();

private:
    void resizeEvent(QResizeEvent *) override;

    const int _gap;
    const std::function<int(int)> _columns;
    QList<QWidget *> _visible;
};
