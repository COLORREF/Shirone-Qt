#pragma once

#include <QtGlobal>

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
