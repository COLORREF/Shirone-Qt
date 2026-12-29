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

    QImage formulaImage(const QJsonObject &span, QColor color)
    {
        const auto mask = QImage::fromData(QByteArray::fromBase64(span["mask"].toString().toLatin1()), "PNG");
        if (mask.isNull())
            return {};
        QImage tinted(mask.size(), QImage::Format_ARGB32_Premultiplied);
        tinted.fill(color);
        QPainter painter(&tinted);
        painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        painter.drawImage(0, 0, mask);
        return tinted;
    }

    void paintNoteMarker(QPainter &p, const Style &style, QPointF center)
    {
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        auto edge = style.secondary;
        edge.setAlphaF(.32);
        p.setPen(edge);
        p.setBrush(style.secondaryContainer);
        const qreal radius = (NoteSize - 1) / 2.;
        p.drawEllipse(center, radius, radius);
        auto font = style.font;
        font.setPixelSize(qRound(style.rem * CaptionSize));
        font.setWeight(QFont::Bold);
        p.setFont(font);
        p.setPen(style.onSecondaryContainer);
        p.drawText(QRectF(center - QPointF(radius, radius), QSizeF(2 * radius, 2 * radius)), Qt::AlignCenter, "+");
        p.restore();
    }

    InlineText::InlineText(const QJsonArray &spans, const Style &s, int level, bool cell, bool header) :
        _lineHeight((cell ? 1.5 : level ? HeadingLine[level] : s.body.line) * s.rem),
        _cell(cell)
    {
        auto font = s.font;
        font.setPixelSize(qRound(s.rem * (cell ? CodeSize : level ? HeadingSize[level] : s.body.size)));
        if (level || header)
            font.setWeight(level <= 2 && !header ? QFont::Bold : QFont::DemiBold);
        QString text;
        QList<QTextLayout::FormatRange> formats;
        for (const auto &value: spans)
        {
            const auto span = value.toObject();
            const int start = text.size();
            if (const auto note = span["note"].toObject(); !note.isEmpty())
            {
                // 整个标记占一个不可拆分的字符，保留复制时的加号。
                text += '+';
                auto marker = font;
                marker.setLetterSpacing(QFont::AbsoluteSpacing, NoteSize + Bar - QFontMetricsF(font).horizontalAdvance('+'));
                QTextCharFormat format;
                format.setFont(marker);
                format.setForeground(Qt::transparent);
                formats.append({start, 1, format});
                _spans.append({start, start + 1, {}, {}, {}, {}, false, false, note});
                if (!_cell)
                    _buttons.append(start);
                continue;
            }
            const bool code = span["code"].toBool();
            if (code)
                text += QChar(0x202f);
            QImage mask;
            if (span.contains("mask"))
                mask = formulaImage(span, s.text);
            // 单个占位字符让 QTextLayout 将公式作为不可拆分的整体换行。
            text += mask.isNull() ? span["text"].toString() : QStringLiteral("M");
            if (code)
                text += QChar(0x202f);
            const int end = text.size();
            const bool audio = !_cell && span["audio"].toBool();
            const auto href = audio ? QString() : span["href"].toString();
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
            if (!mask.isNull())
            {
                const auto size = QSizeF(mask.size()) * (font.pixelSize() / 32.);
                _formulas.append({int(formats.size()), mask, size, span["text"].toString()});
                format.setForeground(Qt::transparent);
            }
            formats.append({start, end - start, format});
            _spans.append({start, end, href, tooltip, span["id"].toString(),
                           mark.isEmpty() ? QColor() : accent(s, mark), code, span["spoiler"].toBool()});
            if (audio)
            {
                // 为可聚焦的行内按钮保留一个不可拆分的空位。
                _buttons.append(end);
                const QChar space(0x2007);
                text += space;
                auto buttonFont = font;
                buttonFont.setLetterSpacing(QFont::AbsoluteSpacing, s.rem * Metrics::SpeakerSize -
                                                                        QFontMetricsF(font).horizontalAdvance(space));
                QTextCharFormat button;
                button.setFont(buttonFont);
                formats.append({end, 1, button});
                _spans.append({end, end + 1, {}, {}, {}, {}, false, false});
            }
        }
        _text = std::make_shared<QTextLayout>(text.replace('\n', QChar::LineSeparator), font);
        _text->setFormats(formats);
        _text->setCacheEnabled(true);
    }

    QList<QRect> InlineText::buttonFrames() const
    {
        QList<QRect> frames;
        for (int index: _buttons)
        {
            const auto line = _text->lineForTextPosition(index);
            const int x = qRound(line.cursorToX(index));
            const int end = qRound(line.cursorToX(index + 1));
            const int side = qAbs(end - x);
            const int y = qRound((line.lineNumber() + .5) * _lineHeight - side / 2.);
            frames.append({qMin(x, end), y, side, side});
        }
        return frames;
    }

    void InlineText::collectAnchors(QHash<QString, int> &anchors, int top) const
    {
        for (const auto &span: _spans)
            if (!span.id.isEmpty())
                anchors.insert(span.id, top + qRound(_text->lineForTextPosition(span.start).y()));
    }

    void InlineText::layout(int width, Qt::Alignment alignment, bool wrapCell)
    {
        if (!_formulas.isEmpty())
        {
            auto formats = _text->formats();
            _lineHeight = (_cell ? 1.5 : Metrics::Line) * _text->font().pixelSize();
            for (const auto &formula: _formulas)
            {
                auto &format = formats[formula.formatIndex].format;
                auto font = format.font();
                font.setLetterSpacing(QFont::AbsoluteSpacing, 0);
                const auto w = qMin(formula.size.width(), qreal(qMax(1, width - 1)));
                font.setLetterSpacing(QFont::AbsoluteSpacing, w - QFontMetricsF(font).horizontalAdvance('M'));
                format.setFont(font);
                _lineHeight = qMax(_lineHeight, w * formula.size.height() / formula.size.width());
            }
            _text->setFormats(formats);
        }
        QTextOption options(alignment);
        options.setWrapMode(_cell && !wrapCell ? QTextOption::NoWrap : QTextOption::WrapAtWordBoundaryOrAnywhere);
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

    void InlineText::restoreFormulas(QString &text, int offset) const
    {
        for (auto it = _formulas.crbegin(); it != _formulas.crend(); ++it)
        {
            const int index = offset + _spans[it->formatIndex].start;
            if (index >= 0 && index < text.size())
                text.replace(index, 1, it->source);
        }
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
            if (_cell && !span.note.isEmpty())
            {
                const auto line = _text->lineForTextPosition(span.start);
                paintNoteMarker(p, s, {(line.cursorToX(span.start) + line.cursorToX(span.end)) / 2,
                                       (line.lineNumber() + .5) * _lineHeight});
                continue;
            }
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
                    QColor background = s.inlineCode;
                    if (span.spoiler)
                    {
                        background = s.text;
                        background.setAlphaF(SpoilerOpacity);
                    }
                    else if (_cell || (hover && !span.href.isEmpty()))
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
        if (_formulas.isEmpty())
            return;
        p.save();
        p.translate(origin);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        for (const auto &formula: _formulas)
        {
            const auto &span = _spans[formula.formatIndex];
            if (span.spoiler && (hovered < span.start || hovered >= span.end))
                continue;
            const auto line = _text->lineForTextPosition(span.start);
            const auto x = line.cursorToX(span.start);
            const auto right = line.cursorToX(span.end);
            const auto size = formula.size * (qAbs(right - x) / formula.size.width());
            const auto y = line.lineNumber() * _lineHeight + (_lineHeight - size.height()) / 2;
            p.drawImage(QRectF(QPointF(qMin(x, right), y), size), formula.image);
        }
        p.restore();
    }
} // namespace Markdown
