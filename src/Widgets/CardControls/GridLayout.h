#pragma once

#include <QtGlobal>
#include <QVector>
#include <algorithm>

// 同行的控件共用最高项的高度。列数和单格宽度由调用方按各自的断点计算。
template <typename Items> int arrangeGridRows(const Items &items, int columns, int width, int gap)
{
    Q_ASSERT(columns > 0);
    int y = 0;
    for (int first = 0; first < items.size(); first += columns)
    {
        const int end = qMin(first + columns, int(items.size()));
        int height = 0;
        for (int i = first; i < end; ++i)
            height = qMax(height, items[i]->heightForWidth(width));
        for (int i = first; i < end; ++i)
            items[i]->setGeometry((i - first) * (width + gap), y, width, height);
        y += height + gap;
    }
    return qMax(0, y - gap);
}

// 参考布局按 8px 网格行向上取整，每次从最短列开始占位，保持条目和键盘顺序。
template <typename Items> int arrangeMasonry(const Items &items, int columns, int width, int gap)
{
    constexpr int row = 8;
    QVector<int> next(columns, 0);
    for (auto *card: items)
    {
        auto column = std::min_element(next.begin(), next.end());
        const int height = card->heightForWidth(width);
        card->setGeometry(int(column - next.begin()) * (width + gap), *column, width, height);
        *column += (height + gap + row - 1) / row * row;
    }
    return qMax(0, *std::max_element(next.cbegin(), next.cend()) - gap);
}
