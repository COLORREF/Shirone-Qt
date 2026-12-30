#include "Layout.h"
#include "OptionBar.h"
#include "InlineButton.h"
#include <QScopedValueRollback>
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
        for (const auto row: node.data["rows"].toArray())
            for (const auto cell: row.toArray())
                for (const auto span: cell.isArray() ? cell.toArray() : cell.toObject()["spans"].toArray())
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
        QScopedValueRollback body(style.body, PanelBody);
        for (auto &item: node.children)
        {
            const auto title = item.data["title"].toString();
            if (!item.widget)
            {
                auto *button = new InlineButton(style, view);
                button->setAccessibleName(title);
                button->setCheckable(true);
                QObject::connect(button, &QAbstractButton::clicked, view, [this, &node, &item] {
                    const bool open = !item.selected;
                    if (node.data["accordion"].toBool())
                        for (auto &other: node.children)
                            other.selected = false;
                    item.selected = open;
                    reflow();
                });
                item.widget = button;
            }
            const int room = qMax(1, width - indent - inset);
            if (!item.data.contains("spans"))
                item.data.insert("spans", QJsonArray{QJsonObject{{"text", title}}});
            const int h = qCeil(paragraph(item, x + indent, y + Medium, room)) - y + Medium;
            const QRect header(x, y, width, h);
            auto *button = static_cast<InlineButton *>(item.widget);
            button->setChecked(item.selected);
            button->setGeometry(header);
            button->lower();
            button->show();
            visible.insert(button);
            const bool expanded = item.selected;
            decorations.append({header, [=, this](QPainter &p) {
                                    if (expanded)
                                    {
                                        p.fillRect(header.adjusted(1, 1, -1, -1), style.codeHeader);
                                        p.fillRect(x, header.bottom(), width, 1, style.outline);
                                    }
                                    if (header.top() > top)
                                        p.fillRect(x, header.top(), width, 1, style.outline);
                                    p.translate(x + inset + Small, header.center().y());
                                    if (!expanded)
                                        p.rotate(-90);
                                    style.icon(p, Icon::Expand, QRect(-Small, -Small, Gap, Gap), style.muted);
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
        if (!node.widget)
        {
            QStringList titles;
            for (const auto &child: std::as_const(node.children))
                titles.append(child.data["title"].toString());
            auto *bar = new OptionBar(titles, style, view);
            QObject::connect(bar, &OptionBar::chosen, view, [this, &node, id](int index) {
                node.selected = index;
                if (!id.isEmpty())
                {
                    const auto value = node.children[index].data["value"].toString();
                    tabValues.insert(id, value);
                    OptionBar::remember(id, value);
                }
                reflow();
            });
            node.widget = bar;
        }
        if (!id.isEmpty())
        {
            if (!tabValues.contains(id))
            {
                const auto saved = OptionBar::preference(id);
                const bool found = std::any_of(node.children.cbegin(), node.children.cend(), [&](const Node &child) {
                    return child.data["value"] == saved;
                });
                tabValues.insert(id, found ? saved : node.children[node.selected].data["value"].toString());
            }
            for (int i = 0; i < node.children.size(); ++i)
                if (node.children[i].data["value"] == tabValues.value(id))
                    node.selected = i;
        }
        const int layer = decorations.size(), top = y;
        y += 2 * Small + qMax(2 * Gap + Small, style.touchTarget);
        static_cast<OptionBar *>(node.widget)->arrange({x + 1, top, width - 2, y - top}, node.selected);
        visible.insert(node.widget);
        QScopedValueRollback body(style.body, PanelBody);
        const QRect header(x, top, width, y - top);
        const int bottom = qRound(flow(node.children[node.selected].children, x + Gap, y + Medium, width - 2 * Gap, true)) + Gap;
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
