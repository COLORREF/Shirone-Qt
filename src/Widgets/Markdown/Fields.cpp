#include "Layout.h"
#include <QPainter>
#include <QScopedValueRollback>

namespace Markdown
{
    using namespace Metrics;

    namespace
    {
        constexpr int Wrap = Qt::TextWordWrap | Qt::TextWrapAnywhere | Qt::AlignVCenter;

        int textHeight(const QFont &font, const QString &text, int width, int minimum)
        {
            return qMax(minimum, QFontMetrics(font).boundingRect(QRect(0, 0, width, 0), Wrap, text).height());
        }
    } // namespace

    int View::Layout::fieldGroup(Node &node, int x, int y, int width)
    {
        const int inset = (style.narrow ? Gap : Large) + 1;
        const int layer = decorations.size();
        const int bottom = qRound(flow(node.children, x + inset, y + Gap + 1, width - 2 * inset, true)) + Gap + 1;
        const QRect frame(x, y, width, bottom - y);
        decorations.insert(layer, Decoration{frame, [this, frame](QPainter &p) {
                                                 p.setBrush(style.lowest);
                                                 p.setPen(style.outline);
                                                 p.drawRoundedRect(QRectF(frame).adjusted(.5, .5, -.5, -.5), Radius,
                                                                   Radius);
                                             }});
        return bottom;
    }

    int View::Layout::field(Node &node, int x, int y, int width, bool separated)
    {
        if (separated)
        {
            const QRect divider(x, y, width, 1);
            decorations.append({divider, [this, divider](QPainter &p) { p.fillRect(divider, style.outline); }});
            y += Gap + 1;
        }

        const auto name = node.data["name"].toString();
        const auto type = node.data["value_type"].toString();
        const auto value = node.data["default"].toString();
        const auto status = node.data["status"].toString();
        const auto label = status == "required"     ? View::tr("必填")
                           : status == "optional"   ? View::tr("可选")
                           : status == "deprecated" ? View::tr("已弃用")
                                                    : QString();
        const auto color = status == "required" ? style.primary : status == "deprecated" ? style.error : style.muted;
        auto title = style.font, badge = style.font, mono = style.mono;
        title.setWeight(QFont::DemiBold);
        badge.setPixelSize(qRound(style.rem * LabelSmall));
        badge.setWeight(QFont::Medium);
        badge.setItalic(true);
        mono.setPixelSize(qRound(style.rem * CodeSize));

        // 名称与状态相邻，类型在剩余空间不足时单独右对齐。
        const int labelWidth = label.isEmpty() ? 0 : QFontMetrics(badge).horizontalAdvance(label) + 2 * Small + 2;
        const int labelRoom = labelWidth ? Small + labelWidth : 0;
        const int titleWidth = qMin(QFontMetrics(title).horizontalAdvance(name) + 1, qMax(1, width - labelRoom));
        const int typeWidth =
            type.isEmpty() ? 0 : qMin(width, QFontMetrics(mono).horizontalAdvance(type) + 2 * Small + 1);
        const bool wrap = typeWidth && titleWidth + labelRoom + Small + typeWidth > width;
        const int codeLine = qRound(CodeLine * style.rem);
        const int typeHeight = typeWidth ? textHeight(mono, type, qMax(1, typeWidth - 2 * Small), codeLine) + Bar : 0;
        const int labelHeight = qRound(badge.pixelSize() * 1.2) + Bar + 2;
        const int row = qMax(textHeight(title, name, titleWidth, qRound(FieldBody.line * style.rem)),
                             wrap ? labelHeight : qMax(typeHeight, labelHeight));
        const QRect titleRect(x, y, titleWidth, row);
        const QRect labelRect(x + titleWidth + Small, y + (row - labelHeight) / 2, labelWidth, labelHeight);
        const QRect typeRect(x + width - typeWidth, y + (wrap ? row + Small : (row - typeHeight) / 2), typeWidth,
                             typeHeight);
        const int metaEnd = y + row + (wrap ? Small + typeHeight : 0);
        const QRect valueRect(x, metaEnd + Small, width,
                              value.isEmpty() ? 0 : textHeight(mono, value, width, codeLine));
        const int bottom = value.isEmpty() ? metaEnd : valueRect.bottom() + 1;
        decorations.append({QRect(x, y, width, bottom - y), [=, this](QPainter &p) {
                                p.setFont(title);
                                p.setPen(style.text);
                                p.drawText(titleRect, Wrap, name);
                                if (!label.isEmpty())
                                {
                                    p.setBrush(Qt::NoBrush);
                                    p.setPen(color);
                                    p.setFont(badge);
                                    p.drawRoundedRect(QRectF(labelRect).adjusted(.5, .5, -.5, -.5), labelHeight / 2.,
                                                      labelHeight / 2.);
                                    p.drawText(labelRect, Qt::AlignCenter, label);
                                }
                                p.setFont(mono);
                                if (!type.isEmpty())
                                {
                                    p.setPen(Qt::NoPen);
                                    p.setBrush(style.inlineCode);
                                    p.drawRoundedRect(typeRect, Bar, Bar);
                                    p.setPen(style.muted);
                                    p.drawText(typeRect.adjusted(Small, 0, -Small, 0), Wrap | Qt::AlignRight, type);
                                }
                                p.setPen(style.muted);
                                p.drawText(valueRect, Wrap, value);
                            }});
        if (node.children.isEmpty())
            return bottom;
        QScopedValueRollback body(style.body, FieldBody);
        return qRound(flow(node.children, x, bottom + (value.isEmpty() ? Small : Bar), width, true));
    }
} // namespace Markdown
