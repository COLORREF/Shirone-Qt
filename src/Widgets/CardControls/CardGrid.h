#pragma once

#include <QWidget>
#include <functional>

// 同行等高、按内容收缩列数或将下一项排入最短列，筛选时沿用已有卡片。
class CardGrid final : public QWidget
{
public:
    enum class Layout { Rows, AutoFit, Masonry };
    CardGrid(QWidget *parent, int gap, std::function<int(int)> columns, Layout layout = Layout::Rows);
    void display(QList<QWidget *> visible);
    void arrange();

private:
    void resizeEvent(QResizeEvent *) override;

    const int _gap;
    const std::function<int(int)> _columns;
    const Layout _layout;
    QList<QWidget *> _visible;
};
