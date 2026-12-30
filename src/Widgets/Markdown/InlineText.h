#pragma once
#include "Style.h"
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QTextLayout>
#include <memory>

namespace Markdown
{
    class InlineButton;
    class Gallery;

    // 控件按输入片段索引跨重排保存，段落和表格共用。
    struct InlineItems
    {
        void create(const QJsonArray &spans, const Style &style, QWidget *parent);
        QList<InlineButton *> buttons;
        QHash<int, InlineButton *> controls;
        QHash<int, Gallery *> images;
    };

    // 段落和单元格共享排版、命中和装饰。所有坐标相对当前文本左上角。
    class InlineText
    {
    public:
        struct Span
        {
            int start, end;
            QString href, tooltip, id;
            QColor marker;
            bool code;
            InlineButton *control;
            QJsonObject note;
        };

        InlineText(const QJsonArray &spans, const Style &style, int level = 0, bool cell = false, bool header = false,
                   bool anchor = false, const InlineItems *items = nullptr);
        void layout(int width, Qt::Alignment alignment = Qt::AlignLeft, bool wrapCell = false);
        void paint(QPainter &p, const Style &style, QPoint origin, int from = 0, int to = 0, int hovered = -1) const;
        int cursor(QPoint point, bool exact = false) const;
        const Span *spanAt(int position) const;
        QString string() const
        {
            return _plain;
        }
        QList<QRect> buttonFrames() const;
        int height() const
        {
            return qCeil(preciseHeight());
        }
        qreal preciseHeight() const
        {
            return _text->lineCount() * _lineHeight;
        }
        int idealWidth() const
        {
            return qCeil(_text->maximumWidth());
        }
        void collectAnchors(QHash<QString, int> &anchors, int top) const;
        void place(QPoint origin) const;
        void restoreFormulas(QString &text, int offset) const;

    private:
        std::shared_ptr<QTextLayout> _text;
        QString _plain;
        struct Formula
        {
            int formatIndex, spanIndex;
            QImage image;
            QSizeF size;
            QString source;
        };
        QList<Formula> _formulas;
        QList<int> _buttons;
        QList<Span> _spans;
        qreal _lineHeight;
        qreal _baseLineHeight, _codeHeight;
        bool _cell;
    };

    QImage formulaImage(const QJsonObject &span, QColor color);
    QColor accent(const Style &style, const QString &kind);
    void paintNoteMarker(QPainter &p, const Style &style, QPointF center);
} // namespace Markdown
