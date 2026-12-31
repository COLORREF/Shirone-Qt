#pragma once

#include <QPainter>
#include <QTextLayout>

// 自动换行，允许在长词内断开。限制行数时末行省略超长内容。
struct CardText
{
    QFont font;
    int step;
    QStringList lines;

    CardText(const QString &value, int width, const QFont &face, int lineHeight, int limit = 0) :
        font(face),
        step(qMax(lineHeight, QFontMetrics(font).height()))
    {
        if (value.isEmpty())
            return;
        QTextLayout layout(value, font);
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout.setTextOption(option);
        layout.beginLayout();
        for (auto line = layout.createLine(); line.isValid(); line = layout.createLine())
        {
            line.setLineWidth(width);
            if (lines.size() + 1 == limit)
            {
                lines.append(QFontMetrics(font).elidedText(value.mid(line.textStart()), Qt::ElideRight, width));
                break;
            }
            lines.append(value.mid(line.textStart(), line.textLength()).trimmed());
        }
        layout.endLayout();
    }

    int height() const
    {
        return int(lines.size()) * step;
    }

    void draw(QPainter &p, QRect area, QColor color) const
    {
        p.setFont(font);
        p.setPen(color);
        area.setHeight(step);
        for (const auto &line: lines)
        {
            p.drawText(area, Qt::AlignVCenter, line);
            area.translate(0, step);
        }
    }
};
