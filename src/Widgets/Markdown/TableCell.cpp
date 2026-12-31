#include "Table.h"
#include "Document.h"
#include "Typography.h"
#include <QPainter>

namespace Markdown
{
    using namespace Metrics;

    // 块间分隔不进入行内排版。每个块独立复用控件，重排、命中和锚点都以同一文本原点为准。
    void Table::prepareCell(Cell &cell, const QJsonArray &spans, int width, int &itemIndex)
    {
        const qreal em = _style.rem * CodeSize;
        const int step = qRound(em * (ListIndent + ListPadding));
        QJsonArray line;
        QJsonObject layout;
        auto append = [&] {
            const bool pre = layout["pre"].toBool();
            const int depth = qBound(0, layout["listDepth"].toInt(), 8);
            const auto number = layout.contains("number") ? QString::number(layout["number"].toInt()) + "." : QString();
            int indent = depth * step;
            if (!number.isEmpty())
            {
                const QFontMetrics fm(Typography::sized(_style.font, em));
                indent += qMax(0, fm.horizontalAdvance(number) + Bar - step);
            }
            if (itemIndex == _items.size())
                createItems(line);
            auto style = _style;
            if (pre)
            {
                style.font = style.mono;
                style.rem = qRound(em);
            }
            InlineText text(line, style, 0, true, cell.header && !pre, false, &_items.at(itemIndex++));
            const int inset = indent + (pre ? 2 * qRound(em) : 0);
            text.layout(qMax(1, width - inset));
            cell.idealWidth = qMax(cell.idealWidth, text.idealWidth() + inset);
            cell.minimumWidth = qMax(cell.minimumWidth, inset + qCeil(em));
            cell.parts.append({text, indent, layout["bullet"].toBool(), pre, number, {}, {}});
        };
        for (const auto span: spans)
        {
            const auto data = displaySpan(span.toObject());
            if (data["blockBreak"].toBool())
            {
                append();
                line = {};
                layout = {};
                continue;
            }
            if (data.contains("listDepth") || data.contains("pre"))
                layout = data;
            line.append(data);
        }
        append();
    }

    bool Table::Cell::hasBlocks() const
    {
        return parts.size() > 1 || parts.first().indent || parts.first().pre;
    }

    void Table::Cell::layout(int width, bool wrap, const Style &style)
    {
        const qreal em = style.rem * CodeSize;
        const int padding = header ? Medium : Small;
        qreal y = padding;
        qreal previousMargin = 0;
        bool inList = false;
        for (auto &part: parts)
        {
            const bool list = part.indent > 0;
            const qreal margin = part.pre ? CellLine : hasBlocks() ? ParagraphGap : 0;
            y += em * (list && inList && !part.pre ? ListGap : qMax(previousMargin, margin));
            const int inset = part.pre ? qRound(em) : 0;
            const int w = width - 2 * Gap - part.indent;
            part.text.layout(qMax(1, w - 2 * inset), alignment, wrap);
            const qreal pad = part.pre ? em * PrePaddingY : 0;
            part.position = {Gap + part.indent + inset, qRound(y + pad)};
            if (part.pre)
                part.background = {Gap + part.indent, qRound(y), w, part.text.height() + qRound(2 * pad)};
            y += part.text.preciseHeight() + 2 * pad;
            previousMargin = margin;
            inList = list && !part.pre;
        }
        height = qRound(y + previousMargin * em) + padding + 1;
        const auto &first = parts.first();
        firstLine = first.position.y() + qRound(first.text.firstLineBounds().center().y());
    }

    void Table::Cell::paint(QPainter &p, const Style &style, QPoint offset) const
    {
        for (const auto &part: parts)
        {
            const auto origin = part.position - offset;
            if (part.pre)
            {
                p.setPen(Qt::NoPen);
                p.setBrush(style.preBackground);
                p.drawRoundedRect(part.background.translated(-offset), InlineRadius, InlineRadius);
            }
            if (part.bullet || !part.number.isEmpty())
            {
                const qreal em = style.rem * CodeSize;
                const auto line = part.text.firstLineBounds().translated(origin);
                const qreal x = part.pre ? part.background.left() - offset.x() : line.left();
                if (part.bullet)
                {
                    // 缩进随单元格字号缩放，圆点使用与正文相同的尺寸。
                    const qreal left = x - qRound(em * (ListIndent + ListPadding));
                    const QPointF center(left + style.rem * BulletOffset, line.center().y());
                    p.setPen(Qt::NoPen);
                    p.setBrush(style.marker);
                    p.drawEllipse(center, style.rem * BulletRadius, style.rem * BulletRadius);
                }
                else
                {
                    p.setPen(style.muted);
                    p.setFont(Typography::sized(style.font, em));
                    p.drawText(QRectF(x - part.indent, line.y(), part.indent - Bar, line.height()),
                               Qt::AlignRight | Qt::AlignVCenter, part.number);
                }
            }
            p.setPen(part.pre ? style.preText : header ? style.text : style.muted);
            part.text.paint(p, style, origin);
        }
    }
} // namespace Markdown
