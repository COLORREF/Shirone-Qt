#pragma once

// 卡片既可以整张可点击，也可以包含多个独立操作。
class GridEntry
{
public:
    virtual ~GridEntry() = default;
    virtual void reveal(int index) = 0;
};
