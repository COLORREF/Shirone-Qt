#pragma once

#include <QStringList>
#include <QStringView>
#include <algorithm>
#include <initializer_list>

namespace Home
{
    // 友链、番剧和动态逐字段匹配。相册和罗盘允许搜索词跨越相邻字段。
    inline bool matchesField(QStringView term, std::initializer_list<QStringView> fields, const QStringList &keywords)
    {
        const auto found = [term](QStringView value) { return value.contains(term, Qt::CaseInsensitive); };
        return term.isEmpty() || std::any_of(fields.begin(), fields.end(), found) ||
               std::any_of(keywords.cbegin(), keywords.cend(), found);
    }
} // namespace Home
