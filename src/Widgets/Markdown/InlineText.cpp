#include "InlineText.h"
#include <QJsonObject>
#include <QPainter>

namespace Markdown
{
    using namespace Metrics;

    QColor accent(const Style &s, const QString &kind)
    {
        if (kind == "secondary")
            return s.secondary;
        if (kind == "tertiary")
            return s.tertiary;
        if (kind == "error")
            return s.error;
        // Shirone 的提示块使用独立于种子色的固定 OKLCH 色相。
        if (kind == "note" || kind == "info")
            return s.dark ? QColor(111, 183, 255) : QColor(0, 86, 157);
        if (kind == "tip")
            return s.dark ? QColor(53, 202, 177) : QColor(0, 108, 87);
        if (kind == "warning")
            return s.dark ? QColor(240, 156, 76) : QColor(151, 75, 0);
        if (kind == "caution")
            return s.dark ? QColor(245, 76, 77) : QColor(167, 0, 24);
        if (kind == "important")
            return s.dark ? QColor(202, 147, 243) : QColor(105, 54, 143);
        return s.primary;
    }

    InlineText::InlineText(const QJsonArray &spans, const Style &s, int level, bool cell, bool header) :
        _lineHeight((cell ? 1.5 : HeadingLine[level]) * s.rem),
        _cell(cell)
    {
        auto font = s.font;
        font.setPixelSize(qRound(s.rem * (cell ? CodeSize : HeadingSize[level])));
        if (level || header)
            font.setWeight(level <= 2 && !header ? QFont::Bold : QFont::DemiBold);
        QString text;
        QList<QTextLayout::FormatRange> formats;
        for (const auto &value: spans)
        {
            const auto span = value.toObject();
            const int start = text.size();
            const bool code = span["code"].toBool();
            if (code)
                text += QChar(0x202f);
            text += span["text"].toString();
            if (code)
                text += QChar(0x202f);
            const int end = text.size();
            const auto href = span["href"].toString();
            const auto tooltip = span["tooltip"].toString();
            const auto mark = span["mark"].toString();
            auto f = code ? s.mono : font;
            if (code)
            {
                f.setPixelSize(qRound(s.rem * CodeSize));
                f.setWeight(font.weight());
            }
            if (span["bold"].toBool())
                f.setWeight(QFont::Bold);
            if (span["italic"].toBool())
                f.setItalic(true);
            f.setStrikeOut(span["strike"].toBool());
            QTextCharFormat format;
            format.setFont(f);
            if (!href.isEmpty())
                format.setForeground(s.primary);
            else if (code)
                format.setForeground(cell ? s.text : s.muted);
            else if (span["bold"].toBool())
                format.setForeground(s.text);
            if (!href.isEmpty() || !tooltip.isEmpty())
            {
                format.setUnderlineStyle(href.isEmpty() ? QTextCharFormat::DotLine : QTextCharFormat::DashUnderline);
                format.setUnderlineColor(href.isEmpty() ? s.primary : s.selection);
            }
            formats.append({start, end - start, format});
            _spans.append({start, end, href, tooltip, mark.isEmpty() ? QColor() : accent(s, mark), code,
                           span["spoiler"].toBool()});
        }
        _text = std::make_shared<QTextLayout>(text.replace('\n', QChar::LineSeparator), font);
        _text->setFormats(formats);
        _text->setCacheEnabled(true);
    }

    void InlineText::layout(int width, Qt::Alignment alignment)
    {
        QTextOption options(alignment);
        options.setWrapMode(_cell ? QTextOption::NoWrap : QTextOption::WrapAtWordBoundaryOrAnywhere);
        _text->setTextOption(options);
        _text->beginLayout();
        qreal y = 0;
        for (auto line = _text->createLine(); line.isValid(); line = _text->createLine())
        {
            line.setLineWidth(qMax(1, width));
            line.setPosition({0, y + (_lineHeight - line.height()) / 2});
            y += _lineHeight;
        }
        _text->endLayout();
        _height = qCeil(y);
    }

    int InlineText::cursor(QPoint point, bool exact) const
    {
        if (!_text->lineCount())
            return -1;
        const int i = qBound(0, qFloor(point.y() / _lineHeight), _text->lineCount() - 1);
        const auto line = _text->lineAt(i);
        if (exact && (point.y() < 0 || point.y() >= _height || point.x() < line.naturalTextRect().left() ||
                      point.x() >= line.naturalTextRect().right()))
            return -1;
        return line.xToCursor(point.x(), exact ? QTextLine::CursorOnCharacter : QTextLine::CursorBetweenCharacters);
    }

    const InlineText::Span *InlineText::spanAt(int position) const
    {
        for (const auto &span: _spans)
            if (position >= span.start && position < span.end)
                return &span;
        return nullptr;
    }

    void InlineText::reveal(int position)
    {
        for (auto &span: _spans)
            if (position >= span.start && position < span.end)
                span.spoiler = false;
    }

    void InlineText::paint(QPainter &p, const Style &s, QPoint origin, int from, int to, int hovered) const
    {
        p.save();
        p.translate(origin);
        QList<QTextLayout::FormatRange> selections;
        for (const auto &span: _spans)
        {
            const bool hover = hovered >= span.start && hovered < span.end;
            if (!span.code && !span.marker.isValid() && !span.spoiler && !(hover && !span.href.isEmpty()))
                continue;
            if (span.spoiler && !hover)
            {
                QTextCharFormat hidden;
                hidden.setForeground(Qt::transparent);
                hidden.setUnderlineStyle(QTextCharFormat::NoUnderline);
                selections.append({span.start, span.end - span.start, hidden});
            }
            p.setPen(Qt::NoPen);
            for (int i = 0; i < _text->lineCount(); ++i)
            {
                const auto line = _text->lineAt(i);
                const int a = qMax(span.start, line.textStart());
                const int b = qMin(span.end, line.textStart() + line.textLength());
                if (a >= b)
                    continue;
                const qreal x = line.cursorToX(a), right = line.cursorToX(b);
                const qreal h = s.rem * (_cell ? 1.125 : 1.375);
                QRectF rect(qMin(x, right) - 1, i * _lineHeight + (_lineHeight - h) / 2, qAbs(right - x) + 2, h);
                if (span.code || span.spoiler || (hover && !span.href.isEmpty()))
                {
                    QColor background = span.spoiler ? s.high : s.inlineCode;
                    if (_cell || (hover && !span.href.isEmpty()))
                    {
                        background = hover ? s.primary : s.text;
                        background.setAlphaF(0.08);
                    }
                    p.setBrush(background);
                    p.drawRoundedRect(rect, InlineRadius, InlineRadius);
                }
                if (span.marker.isValid())
                {
                    auto color = span.marker;
                    color.setAlphaF(0.34);
                    rect.setTop(rect.bottom() - s.rem * 0.62);
                    p.fillRect(rect, color);
                }
            }
        }
        if (to > from)
        {
            QTextCharFormat selected;
            selected.setBackground(s.selection);
            selections.append({from, to - from, selected});
        }
        p.restore();
        _text->draw(&p, origin, selections);
    }
} // namespace Markdown
