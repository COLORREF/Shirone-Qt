#pragma once

#include "../Style.h"
#include <QJsonObject>

namespace Markdown::Mdx
{
    // 仅识别参考文章使用的排版类。颜色保留为 Style 成员，换主题时无需重新解析节点。
    using Color = QColor Style::*;
    struct TypeStyle
    {
        Color ink = &Style::prose;
        qreal size = 1, line = Metrics::Line;
        bool bold = false, center = false;
    };

    struct BoxStyle
    {
        BoxStyle(const QJsonObject &node, const TypeStyle &inherited);

        TypeStyle type;
        Color background = nullptr;
        bool row = false, wrap = false, centered = false, between = false;
        bool collapseMargins = false;
        bool border = false, elevated = false, outlined = false;
        int columns = 1;
        // 下列长度以 rem 表示，跟随阅读页字号与断点。
        qreal inset = 0, gap = 0, radius = 0, width = 0, height = 0, top = 0, bottom = 0;
    };
} // namespace Markdown::Mdx
