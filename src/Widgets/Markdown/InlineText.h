#pragma once
#include "Style.h"
#include <QJsonArray>
#include <QTextLayout>
#include <memory>

namespace Markdown
{
    // 段落和单元格共享排版、命中和装饰。所有坐标相对当前文本左上角。
    class InlineText
    {
    public:
        struct Span
        {
            int start, end;
            QString href, tooltip;
            QColor marker;
            bool code, spoiler;
        };

        InlineText(const QJsonArray &spans, const Style &style, int level = 0, bool cell = false, bool header = false);
        void layout(int width, Qt::Alignment alignment = Qt::AlignLeft);
        void paint(QPainter &p, const Style &style, QPoint origin, int from = 0, int to = 0, int hovered = -1) const;
        int cursor(QPoint point, bool exact = false) const;
        const Span *spanAt(int position) const;
        QString string() const
        {
            return _text->text();
        }
        int height() const
        {
            return _height;
        }
        int idealWidth() const
        {
            return qCeil(_text->maximumWidth());
        }
        void reveal(int position);

    private:
        std::shared_ptr<QTextLayout> _text;
        QList<Span> _spans;
        qreal _lineHeight;
        int _height = 0;
        bool _cell;
    };

    QColor accent(const Style &style, const QString &kind);
} // namespace Markdown
