#include "Layout.h"
#include <QPainter>
#include <QPainterPath>

namespace Markdown
{
    using namespace Metrics;

    qreal View::Layout::list(Node &node, int x, qreal y, int width)
    {
        const bool steps = node.data["steps"].toBool(), ordered = node.data["ordered"].toBool();
        const bool annotations = node.data["annotations"].toBool();
        const auto title = node.data["title"].toString();
        const int normal = style.body.listIndent ? style.body.listIndent : qRound((ListIndent + ListPadding) * style.rem);
        const int indent = steps ? 2 * Gap + Medium : annotations ? Large : normal;
        const int line = qRound(style.body.line * style.rem);
        const auto bullet = style.body.prose ? style.marker : style.primary;
        if (!title.isEmpty())
        {
            const QJsonArray spans{QJsonObject{{"text", title}, {"bold", true}}};
            y = paragraph(Node{QJsonObject{{"spans", spans}}}, x, y, width) + Gap;
        }
        int number = node.data["start"].toInt(1);
        for (auto &item: node.children)
        {
            const int top = qRound(y);
            const bool last = &item == &node.children.last();
            const auto task = item.data.value("checked");
            const bool checkbox = task.isBool(), checked = task.toBool();
            y = flow(item.children, x + indent, y, width - indent, true);
            if (steps)
                y = qMax<qreal>(y, top + 2 * Gap);
            if (!last && annotations)
            {
                const QRect divider(x, qRound(y) + Medium, width, 1);
                decorations.append({divider, [this, divider](QPainter &p) { p.fillRect(divider, style.outline); }});
                y += Medium * 2 + 1;
            }
            else if (!last && (steps || !style.body.listIndent))
                y += steps ? Large : style.rem / 2.;
            const QRect marker(x, top, indent, qRound(y) - top);
            decorations.append({marker, [=, this](QPainter &p) {
                                    p.setFont(style.font);
                                    p.setPen(style.primary);
                                    const int center = top + line / 2;
                                    if (annotations)
                                    {
                                        const QRect counter(x, top, NoteSize, NoteSize);
                                        p.setPen(Qt::NoPen);
                                        p.setBrush(style.secondaryContainer);
                                        p.drawEllipse(counter);
                                        auto font = style.font;
                                        font.setPixelSize(qRound(style.rem * LabelSmall));
                                        p.setFont(font);
                                        p.setPen(style.onSecondaryContainer);
                                        p.drawText(counter, Qt::AlignCenter, QString::number(number));
                                    }
                                    else if (steps)
                                    {
                                        const QRect counter(x, top, Gap * 2, Gap * 2);
                                        p.setPen(Qt::NoPen);
                                        p.setBrush(style.secondaryContainer);
                                        p.drawEllipse(counter);
                                        p.setPen(style.onSecondaryContainer);
                                        p.drawText(counter, Qt::AlignCenter, QString::number(number));
                                        if (!last)
                                            p.fillRect(x + Gap - 1, top + 2 * Gap + Bar, 2,
                                                       marker.height() - 2 * Gap - 2 * Bar, style.outline);
                                    }
                                    else if (checkbox)
                                    {
                                        const QRect box(x + Bar, center - Small, Gap, Gap);
                                        p.setBrush(checked ? style.primary : Qt::transparent);
                                        p.drawRoundedRect(box, Bar, Bar);
                                        if (checked)
                                            style.icon(p, Icon::Check, box, style.surface);
                                    }
                                    else if (ordered)
                                        p.drawText(QRect(x, top, indent - Bar, line), Qt::AlignRight | Qt::AlignVCenter,
                                                   QString::number(number) + ".");
                                    else
                                    {
                                        p.setPen(Qt::NoPen);
                                        p.setBrush(bullet);
                                        p.drawEllipse(QPointF(x + style.rem * 0.6, center), style.rem * 0.16,
                                                      style.rem * 0.16);
                                    }
                                }});
            ++number;
        }
        return y;
    }

    int View::Layout::admonition(Node &node, int x, int y, int width)
    {
        const auto kind = node.data["kind"].toString();
        const auto color = accent(style, kind);
        const bool details = kind == "details", expanded = !details || node.selected;
        auto title = node.data["title"].toString();
        if (title.isEmpty() && !kind.isEmpty())
            title = kind.left(1).toUpper() + kind.mid(1);
        const int padding = style.narrow ? Medium : Gap;
        const int indent = padding + Small + (style.narrow ? Small : Medium);
        auto font = style.font;
        font.setWeight(QFont::DemiBold);
        const int room = qMax(1, width - indent - padding - (details ? Gap : 0));
        const int h = QFontMetrics(font)
                          .boundingRect(QRect(0, 0, room, 0), Qt::TextWordWrap | Qt::TextWrapAnywhere, title)
                          .height();
        const QRect header(x, y, width, qMax(2 * Gap + Small, h + Gap));
        const int layer = decorations.size();
        int bottom = y + header.height();
        if (expanded)
        {
            const int left = style.narrow ? padding : indent;
            bottom = qRound(flow(node.children, x + left, bottom + (details ? Medium : 0), width - left - padding, true)) + Gap;
        }
        const QRect frame(x, y, width, bottom - y);
        decorations.insert(layer,
                           Decoration{frame, [=, this](QPainter &p) {
                                          auto tint = color;
                                          tint.setAlphaF(0.1);
                                          QPainterPath path;
                                          path.addRoundedRect(frame.adjusted(0, 0, -1, -1), Gap, Gap);
                                          p.fillPath(path, style.codeBackground);
                                          p.fillPath(path, tint);
                                          p.setPen(style.outline);
                                          p.drawPath(path);
                                          p.setClipPath(path);
                                          p.fillRect(x, y, Bar, frame.height(), color);
                                          p.setPen(Qt::NoPen);
                                          p.setBrush(color);
                                          p.drawEllipse(QPoint(x + padding + Bar, header.center().y()), Bar, Bar);
                                          p.setPen(color);
                                          p.setFont(font);
                                          p.drawText(QRect(x + indent, y, room, header.height()),
                                                     Qt::AlignVCenter | Qt::TextWordWrap | Qt::TextWrapAnywhere, title);
                                          if (details)
                                          {
                                              if (expanded)
                                                  p.fillRect(x, header.bottom(), width, 1, style.outline);
                                              p.translate(header.right() - padding - Small, header.center().y());
                                              if (expanded)
                                                  p.rotate(180);
                                              style.icon(p, Icon::Expand, QRect(-Small, -Small, Gap, Gap), color);
                                          }
                                      }});
        if (details)
            actions.append({header, [this, &node] {
                                node.selected = !node.selected;
                                reflow();
                            }});
        return bottom;
    }

    // 按需展开目标所在的路径，目录滚动跟踪只读取已有坐标。
    bool View::Layout::reveal(Node &node, const QString &id)
    {
        if (node.data["id"] == id && node.data["type"] != "tabs")
            return true;
        for (const auto span: node.data["spans"].toArray())
            if (span.toObject()["id"] == id)
                return true;
        for (int i = 0; i < node.children.size(); ++i)
        {
            auto &child = node.children[i];
            if (!reveal(child, id))
                continue;
            if (node.data["type"] == "tabs")
            {
                node.selected = i;
                if (const auto group = node.data["id"].toString(); !group.isEmpty())
                    tabValues.insert(group, child.data["value"].toString());
            }
            else if (node.data["type"] == "collapse")
            {
                if (node.data["accordion"].toBool())
                    for (auto &other: node.children)
                        other.selected = false;
                child.selected = true;
            }
            else if (node.data["kind"] == "details")
                node.selected = true;
            return true;
        }
        return false;
    }

    int View::Layout::collapse(Node &node, int x, int y, int width)
    {
        const int top = y, layer = decorations.size();
        const int inset = style.narrow ? Medium : Gap;
        const int indent = inset + 2 * Gap;
        QFont font = style.font;
        font.setWeight(QFont::Medium);
        for (auto &item: node.children)
        {
            const auto title = item.data.value("title").toString();
            const int flags = Qt::AlignVCenter | Qt::TextWordWrap | Qt::TextWrapAnywhere;
            const int room = qMax(1, width - indent - inset);
            const int lines = QFontMetrics(font).boundingRect(QRect(0, 0, room, 0), flags, title).height();
            const QRect header(x, y, width, qMax(3 * Gap, lines + Gap));
            const bool expanded = item.selected;
            decorations.append({header, [=, this](QPainter &p) {
                                    if (expanded)
                                    {
                                        p.fillRect(header.adjusted(1, 1, -1, -1), style.codeHeader);
                                        p.fillRect(x, header.bottom(), width, 1, style.outline);
                                    }
                                    if (header.top() > top)
                                        p.fillRect(x, header.top(), width, 1, style.outline);
                                    p.setPen(style.text);
                                    p.setFont(font);
                                    p.drawText(header.adjusted(indent, 0, -inset, 0), flags, title);
                                    p.translate(x + inset + Small, header.center().y());
                                    if (!expanded)
                                        p.rotate(-90);
                                    style.icon(p, Icon::Expand, QRect(-Small, -Small, Gap, Gap), style.muted);
                                }});
            actions.append({header, [this, &node, &item] {
                                const bool open = !item.selected;
                                if (node.data.value("accordion").toBool())
                                    for (auto &other: node.children)
                                        other.selected = false;
                                item.selected = open;
                                reflow();
                            }});
            y += header.height();
            if (expanded)
            {
                const int left = style.narrow ? inset : indent;
                y = qRound(flow(item.children, x + left, y + inset, width - left - inset, true)) + inset;
            }
        }
        const QRect frame(x, top, width, y - top);
        decorations.insert(layer, Decoration{frame, [this, frame](QPainter &p) {
                                                 p.setBrush(style.codeBackground);
                                                 p.setPen(style.outline);
                                                 p.drawRoundedRect(frame.adjusted(0, 0, -1, -1), Gap, Gap);
                                             }});
        return y;
    }

    int View::Layout::tabs(Node &node, int x, int y, int width)
    {
        if (node.children.isEmpty())
            return y;
        const auto id = node.data.value("id").toString();
        if (!id.isEmpty())
        {
            if (!tabValues.contains(id))
                tabValues.insert(id, node.children[node.selected].data.value("value").toString());
            for (int i = 0; i < node.children.size(); ++i)
                if (node.children[i].data.value("value").toString() == tabValues.value(id))
                    node.selected = i;
        }
        const int layer = decorations.size(), top = y;
        auto font = style.font;
        font.setPixelSize(qRound(style.rem * CodeSize));
        font.setWeight(QFont::Medium);
        const QFontMetrics fm(font);
        int left = Small;
        y += Small;
        const int row = 2 * Gap + Small;
        for (int i = 0; i < node.children.size(); ++i)
        {
            const auto title = node.children[i].data["title"].toString();
            const int w = qMin(fm.horizontalAdvance(title) + 2 * Medium, qMax(1, width - 2 * Small));
            if (left > Small && left + w > width - Small)
            {
                y += row;
                left = Small;
            }
            const QRect tab(x + left, y, w, row);
            const bool selected = i == node.selected;
            actions.append({tab,
                            [this, &node, i, id] {
                                node.selected = i;
                                if (!id.isEmpty())
                                    tabValues.insert(id, node.children[i].data.value("value").toString());
                                reflow();
                            },
                            fm.horizontalAdvance(title) > w - Small ? title : QString()});
            decorations.append({tab, [=, this](QPainter &p) {
                                    p.setFont(font);
                                    p.setPen(selected ? style.primary : style.muted);
                                    p.drawText(tab, Qt::AlignCenter, fm.elidedText(title, Qt::ElideRight, w - Small));
                                    if (selected)
                                        p.fillRect(tab.left() + Medium, tab.bottom() - 3, w - 2 * Medium, 3,
                                                   style.primary);
                                }});
            left += w;
        }
        y += row + Small;
        const QRect header(x, top, width, y - top);
        const int bottom = qRound(flow(node.children[node.selected].children, x + Gap, y + Gap, width - 2 * Gap, true)) + Gap;
        const QRect frame(x, top, width, bottom - top);
        decorations.insert(layer, Decoration{frame, [this, frame, header](QPainter &p) {
                                                 QPainterPath path;
                                                 path.addRoundedRect(frame.adjusted(0, 0, -1, -1), Radius, Radius);
                                                 p.fillPath(path, style.codeBackground);
                                                 p.setClipPath(path);
                                                 p.fillRect(header, style.codeHeader);
                                                 p.setClipping(false);
                                                 p.setPen(style.outline);
                                                 p.drawPath(path);
                                                 p.drawLine(header.bottomLeft(), header.bottomRight());
                                             }});
        return bottom;
    }
} // namespace Markdown
