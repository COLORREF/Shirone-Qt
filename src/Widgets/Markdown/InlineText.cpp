#include "InlineText.h"
#include "InlineButton.h"
#include "Gallery.h"
#include <algorithm>
#include "Typography.h"
#include <QBuffer>
#include <QImageReader>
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
        // 解码前限制像素数，读取失败时行内和独立公式都保留原文。
        auto read = [&](const QString &key) {
            QBuffer buffer;
            buffer.setData(QByteArray::fromBase64(span[key].toString().toLatin1()));
            buffer.open(QIODevice::ReadOnly);
            QImageReader reader(&buffer, "PNG");
            const auto size = reader.size();
            if (size.isEmpty() || qint64(size.width()) * size.height() > 4 * 1024 * 1024)
                return QImage();
            return reader.read();
        };
        const auto mask = read("mask");
        if (mask.isNull())
            return {};
        if (span.contains("whiteInk"))
        {
            const auto white = read("whiteInk").convertToFormat(QImage::Format_ARGB32);
            // 黑、白前景间按主题色分通道插值，保留 KaTeX 指定的颜色、透明边缘和底色。
            auto result = mask.convertToFormat(QImage::Format_ARGB32);
            if (white.size() != result.size())
                return result;
            for (int y = 0; y < result.height(); ++y)
            {
                auto *dst = reinterpret_cast<QRgb *>(result.scanLine(y));
                const auto *src = reinterpret_cast<const QRgb *>(white.constScanLine(y));
                for (int x = 0; x < result.width(); ++x)
                {
                    const auto a = dst[x], b = src[x];
                    dst[x] = qRgba(qRed(a) + (qRed(b) - qRed(a)) * color.red() / 255,
                                   qGreen(a) + (qGreen(b) - qGreen(a)) * color.green() / 255,
                                   qBlue(a) + (qBlue(b) - qBlue(a)) * color.blue() / 255, qAlpha(a));
                }
            }
            return result;
        }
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

    InlineText::InlineText(const QJsonArray &spans, const Style &s, int level, bool cell, bool header, bool anchor,
                           const InlineItems *items) :
        _baseLineHeight((cell    ? CellLine
                         : level ? HeadingLine[level]
                                 : s.body.line) *
                        s.rem),
        _cell(cell)
    {
        const auto size = s.rem * (cell ? CodeSize : level ? HeadingSize[level] : s.body.size);
        const auto codeSize = level ? size * (level == 3 ? Heading3Code : CodeSize) : s.rem * CodeSize;
        const auto codeInset = s.rem * CodeInset;
        const auto mono = Typography::sized(s.mono, codeSize);
        _codeHeight = cell ? 1.125 * s.rem : QFontMetricsF(mono).height() + 2 * CodeVerticalInset * s.rem;
        auto font = Typography::sized(s.font, size);
        if (header)
            font.setWeight(QFont::DemiBold);
        QString text;
        QList<QTextLayout::FormatRange> formats;
        // 不换行空格参与断行和选区计算，宽度与字体文件中的空格字宽无关。
        auto spacing = [&](int start, qreal width) {
            auto spacer = font;
            spacer.setLetterSpacing(QFont::AbsoluteSpacing, width - QFontMetricsF(font).horizontalAdvance(QChar::Nbsp));
            QTextCharFormat format;
            format.setFont(spacer);
            formats.append({start, 1, format});
        };
        for (int i = 0; i < spans.size(); ++i)
        {
            const auto span = spans.at(i).toObject();
            auto *control = items ? items->controls.value(i) : nullptr;
            const int start = text.size();
            if (const auto note = span["note"].toObject(); !note.isEmpty())
            {
                // 整个标记占一个不可拆分的字符，保留复制时的加号。
                text += '+';
                auto marker = font;
                marker.setLetterSpacing(QFont::AbsoluteSpacing,
                                        NoteSize + Bar - QFontMetricsF(font).horizontalAdvance('+'));
                QTextCharFormat format;
                format.setFont(marker);
                format.setForeground(Qt::transparent);
                formats.append({start, 1, format});
                _spans.append({start, start + 1, {}, {}, {}, {}, false, control, note});
                if (!_cell)
                    _buttons.append(start);
                continue;
            }
            auto *gallery = items ? items->images.value(i) : nullptr;
            const bool code = !gallery && span["code"].toBool();
            if (code)
                text += QChar(0x202f);
            QImage mask;
            if (span.contains("mask"))
                mask = formulaImage(span, s.text);
            // 单个占位字符使公式和图片作为整体换行，复制时还原源码或替代文字。
            text += gallery || !mask.isNull() ? QStringLiteral("M") : span["text"].toString(span["alt"].toString());
            if (code)
                text += QChar(0x202f);
            const int end = text.size();
            const bool audio = !_cell && span["audio"].toBool();
            const auto href = audio ? QString() : span["href"].toString();
            const auto tooltip = span["tooltip"].toString();
            const auto mark = span["mark"].toString();
            auto f = code ? mono : font;
            const bool strong = level || span["bold"].toBool();
            if (cell && strong)
                f.setWeight(QFont::Bold);
            else if (cell && header)
                f.setWeight(QFont::DemiBold);
            if (span["italic"].toBool())
                f.setItalic(true);
            f.setStrikeOut(span["strike"].toBool());
            f.setUnderline(span["underline"].toBool());
            QTextCharFormat format;
            format.setFont(f);
            if (const auto script = span["script"].toString(); !script.isEmpty())
                format.setVerticalAlignment(script == "sup" ? QTextCharFormat::AlignSuperScript
                                                            : QTextCharFormat::AlignSubScript);
            auto ink = s.bodyInk();
            if (code || strong)
                ink = cell ? s.text : s.headingInk();
            if (!href.isEmpty())
                ink = cell ? s.primary : s.headingInk();
            if (code || strong || !href.isEmpty())
                format.setForeground(ink);
            if (!cell && (strong || s.dark))
                format.setTextOutline(Typography::stroke(ink, code ? codeSize : size, strong, s.dark));
            if ((cell && !href.isEmpty()) || !tooltip.isEmpty())
            {
                format.setUnderlineStyle(href.isEmpty() ? QTextCharFormat::DotLine : QTextCharFormat::DashUnderline);
                format.setUnderlineColor(href.isEmpty() ? s.primary : s.selection);
            }
            if (code)
                spacing(start, codeInset);
            if (gallery || !mask.isNull())
            {
                const auto extent = QSizeF(mask.size()) * (size / 32.);
                _objects.append({int(formats.size()), int(_spans.size()), mask, extent,
                                 gallery ? span["alt"].toString() : span["text"].toString(), gallery});
                format.setFontUnderline(false);
                format.setForeground(Qt::transparent);
                format.clearProperty(QTextFormat::TextOutline);
            }
            formats.append({start + int(code), end - start - 2 * int(code), format});
            if (code)
                spacing(end - 1, codeInset);
            _spans.append({start, end, href, tooltip, span["id"].toString(),
                           mark.isEmpty() ? QColor() : accent(s, mark), code, control});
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
                _spans.append({end, end + 1, {}, {}, {}, {}, false, control});
            }
        }
        if (anchor)
        {
            // 仅在标题尾部为章节链接预留空间，首行可使用整行宽度。
            _buttons.append(text.size());
            text += QChar(0x202f);
            spacing(text.size() - 1, size * AnchorSize);
        }
        _plain = text;
        // Outfit 未收录窄不换行空格。排版使用其自带的 NBSP，复制时仅移除生成的占位符。
        text.replace(QChar(0x202f), QChar::Nbsp).replace('\n', QChar::LineSeparator);
        _text = std::make_shared<QTextLayout>(text, font);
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
            const int y = qRound(center(line.lineNumber()) - side / 2.);
            frames.append({qMin(x, end), y, side, side});
        }
        return frames;
    }

    void InlineText::collectAnchors(QHash<QString, int> &anchors, int top) const
    {
        for (const auto &span: _spans)
            if (!span.id.isEmpty())
            {
                const auto line = _text->lineForTextPosition(span.start);
                anchors.insert(span.id, top + (line.isValid() ? qRound(line.y()) : 0));
            }
    }

    void InlineText::layout(int width, Qt::Alignment alignment, bool wrapCell)
    {
        if (!_objects.isEmpty())
        {
            auto formats = _text->formats();
            const int available = qMax(1, width - 1);
            for (auto &object: _objects)
            {
                auto &format = formats[object.formatIndex].format;
                auto font = format.font();
                font.setLetterSpacing(QFont::AbsoluteSpacing, 0);
                if (object.gallery)
                    object.extent = object.gallery->inlineSize(available);
                else
                    object.extent = object.size * qMin(1., available / object.size.width());
                font.setLetterSpacing(QFont::AbsoluteSpacing,
                                      object.extent.width() - QFontMetricsF(font).horizontalAdvance('M'));
                format.setFont(font);
            }
            _text->setFormats(formats);
        }
        QTextOption options(alignment);
        options.setWrapMode(_cell && !wrapCell ? QTextOption::NoWrap : QTextOption::WrapAtWordBoundaryOrAnywhere);
        _text->setTextOption(options);
        _text->beginLayout();
        _tops = {0};
        int next = 0;
        for (auto line = _text->createLine(); line.isValid(); line = _text->createLine())
        {
            line.setLineWidth(qMax(1, width));
            qreal height = _baseLineHeight;
            while (next < _objects.size() &&
                   _spans[_objects[next].spanIndex].start < line.textStart() + line.textLength())
                height = qMax(height, _objects[next++].extent.height());
            line.setPosition({0, _tops.last() + (height - line.height()) / 2});
            _tops.append(_tops.last() + height);
        }
        _text->endLayout();
    }

    int InlineText::cursor(QPoint point, bool exact) const
    {
        if (!_text->lineCount())
            return -1;
        const int i = qBound(0, int(std::upper_bound(_tops.cbegin(), _tops.cend(), point.y()) - _tops.cbegin()) - 1,
                             _text->lineCount() - 1);
        const auto line = _text->lineAt(i);
        if (exact && (point.y() < 0 || point.y() >= height() || point.x() < line.naturalTextRect().left() ||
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

    void InlineText::restoreObjects(QString &text, int offset) const
    {
        for (auto it = _objects.crbegin(); it != _objects.crend(); ++it)
        {
            const int index = offset + _spans[it->spanIndex].start;
            if (index >= 0 && index < text.size())
                text.replace(index, 1, it->source);
        }
    }

    void InlineText::paint(QPainter &p, const Style &s, QPoint origin, int from, int to, int hovered) const
    {
        p.save();
        const auto textPen = p.pen();
        p.translate(origin);
        QSet<InlineButton *> groups;
        QRegion hidden;
        for (const auto &span: _spans)
        {
            auto *button = span.control;
            if (!button || !button->isCheckable() || groups.contains(button))
                continue;
            groups.insert(button);
            const auto region = button->mask().translated(button->pos() - origin);
            auto background = s.text;
            background.setAlphaF(SpoilerOpacity);
            p.setPen(Qt::NoPen);
            p.setBrush(background);
            for (const auto &rect: region)
                p.drawRoundedRect(rect, InlineRadius, InlineRadius);
            if (!button->exposed())
                hidden += region;
        }
        if (!hidden.isEmpty())
            p.setClipRegion(QRegion(_text->boundingRect().toAlignedRect().adjusted(-Bar, -Bar, Bar, Bar)) - hidden,
                            Qt::IntersectClip);
        QList<QTextLayout::FormatRange> selections;
        for (const auto &span: _spans)
        {
            if (_cell && !span.note.isEmpty())
            {
                const auto line = _text->lineForTextPosition(span.start);
                paintNoteMarker(
                    p, s, {(line.cursorToX(span.start) + line.cursorToX(span.end)) / 2, center(line.lineNumber())});
                continue;
            }
            const bool hover = hovered >= span.start && hovered < span.end;
            if (!span.code && !span.marker.isValid() && span.href.isEmpty())
                continue;
            p.setPen(Qt::NoPen);
            for (int i = 0; i < _text->lineCount(); ++i)
            {
                const auto line = _text->lineAt(i);
                const int a = qMax(span.start, line.textStart());
                const int b = qMin(span.end, line.textStart() + line.textLength());
                if (a >= b)
                    continue;
                const qreal x = line.cursorToX(a), right = line.cursorToX(b);
                const qreal h = span.code ? _codeHeight : s.rem * (_cell ? 1.125 : 1.375);
                const int pad = span.code ? 0 : 1;
                QRectF rect(qMin(x, right) - pad, center(i) - h / 2, qAbs(right - x) + 2 * pad, h);
                if (span.code || (hover && !span.href.isEmpty()))
                {
                    QColor background = s.inlineCode;
                    if (_cell || (hover && !span.href.isEmpty()))
                    {
                        background = hover ? s.primary : s.text;
                        background.setAlphaF(0.08);
                    }
                    p.setBrush(background);
                    p.drawRoundedRect(rect, InlineRadius, InlineRadius);
                }
                if (!_cell && !span.href.isEmpty())
                {
                    const qreal baseline = line.y() + line.ascent();
                    p.fillRect(QRectF(qMin(x, right), baseline + s.rem * .22, qAbs(right - x), qMax(1., s.rem * .09)),
                               hover ? s.primary : s.headingInk());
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
        p.setPen(textPen);
        _text->draw(&p, {}, selections);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        for (const auto &formula: _objects)
        {
            if (formula.gallery)
                continue;
            const auto &span = _spans[formula.spanIndex];
            const auto line = _text->lineForTextPosition(span.start);
            const auto x = line.cursorToX(span.start);
            const auto right = line.cursorToX(span.end);
            const auto size = formula.size * (qAbs(right - x) / formula.size.width());
            const auto y = center(line.lineNumber()) - size.height() / 2;
            p.drawImage(QRectF(QPointF(qMin(x, right), y), size), formula.image);
        }
        p.restore();
    }
} // namespace Markdown
