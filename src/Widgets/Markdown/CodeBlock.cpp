#include "CodeBlock.h"
#include "CodeStyle.h"
#include "Document.h"
#include <QAbstractButton>
#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QTextLayout>
#include <QTimer>
#include <deque>

namespace Markdown
{
    using namespace CodeStyle;

    namespace
    {
        class CodeButton final : public QAbstractButton
        {
        public:
            CodeButton(Icon icon, const Style &style, QWidget *parent) :
                QAbstractButton(parent),
                _icon(icon),
                _style(style)
            {
                setCursor(Qt::PointingHandCursor);
                setFocusPolicy(Qt::StrongFocus);
                setAttribute(Qt::WA_Hover);
                setCheckable(true);
            }

        private:
            void paintEvent(QPaintEvent *) override
            {
                const bool section = !text().isEmpty();
                if (!section && !parentWidget()->underMouse() && !hasFocus())
                    return;

                const bool copied = _icon == Icon::Copy && isChecked();
                QPainter painter(this);
                painter.setRenderHint(QPainter::Antialiasing);
                painter.setBrush(copied                     ? _style.secondaryContainer
                                 : underMouse() || isDown() ? _style.highest
                                                            : _style.high);
                painter.setPen(hasFocus() ? _style.primary : _style.outline);
                const QRectF box = QRectF(rect()).adjusted(.5, .5, -.5, -.5);
                painter.drawRoundedRect(box, ActionRadius, ActionRadius);

                const QColor color = copied ? _style.onSecondaryContainer : _style.text;
                const int size = _style.rem;
                if (section)
                {
                    painter.setPen(color);
                    painter.drawText(rect().adjusted(size * 2, 0, 0, 0), Qt::AlignVCenter, text());
                }
                painter.translate(section ? size : width() / 2., height() / 2.);
                if (isChecked() && !copied)
                    painter.rotate(180);
                if (_style.icon)
                    _style.icon(painter, copied ? Icon::Check : _icon, QRectF(-size / 2., -size / 2., size, size),
                                color);
            }

            Icon _icon;
            const Style &_style;
        };

        struct Line
        {
            struct Highlight
            {
                int start, end;
                QString kind;
            };
            QList<Highlight> highlights;
            QTextLayout text;
            QJsonArray spans;
            QString label, mark;
            int offset = 0, top = 0, bottom = 0, indent = 0;

            void format(const QFont &font, const QTextOption &option, bool dark)
            {
                QList<QTextLayout::FormatRange> formats;
                highlights.clear();
                int start = 0;
                for (const QJsonValue span: std::as_const(spans))
                {
                    const int length = span["text"].toString().size();
                    QTextCharFormat style;
                    const auto fg = span["fg"][dark ? 1 : 0].toString();
                    const auto bg = span["bg"][dark ? 1 : 0].toString();
                    style.setForeground(fg.isEmpty() ? foreground(dark) : QColor(fg));
                    if (!bg.isEmpty())
                        style.setBackground(QColor(bg));
                    if (span["bold"].toBool())
                        style.setFontWeight(QFont::Bold);
                    if (span["italic"].toBool())
                        style.setFontItalic(true);
                    if (span["underline"].toBool())
                        style.setFontUnderline(true);
                    if (span["strikethrough"].toBool())
                        style.setFontStrikeOut(true);
                    const QString kind = span["mark"].toString();
                    if (!kind.isEmpty())
                    {
                        if (!highlights.isEmpty() && highlights.last().end == start && highlights.last().kind == kind)
                            highlights.last().end += length;
                        else
                            highlights.append({start, start + length, kind});
                    }
                    formats.append({start, length, style});
                    start += length;
                }
                text.setFormats(formats);
                text.setFont(font);
                text.setTextOption(option);
                text.setCacheEnabled(true);
            }

            // 同一标记可能横跨多个语法片段和软换行，按实际排版位置绘制，保留选择和复制偏移。
            void drawHighlights(QPainter &p, const Style &style, int x, int step) const
            {
                for (const auto &highlight: highlights)
                {
                    const auto colors = marker(highlight.kind, style.dark);
                    p.setBrush(colors.fill);
                    p.setPen(QPen(colors.border, BorderWidth));
                    const auto radius = MarkerRadiusRem * style.rem;
                    for (int i = text.lineForTextPosition(highlight.start).lineNumber(); i < text.lineCount(); ++i)
                    {
                        const auto row = text.lineAt(i);
                        if (row.textStart() >= highlight.end)
                            break;
                        const int start = qMax(row.textStart(), highlight.start);
                        const int end = qMin(row.textStart() + row.textLength(), highlight.end);
                        const qreal left = row.cursorToX(start), right = row.cursorToX(end);
                        const qreal pad = MarkerRem * style.rem;
                        const QRectF rect(x + left - pad, top + i * step + BorderWidth / 2, right - left + 2 * pad,
                                          step - BorderWidth);
                        p.drawRoundedRect(rect, radius, radius);
                    }
                }
            }
        };
    } // namespace

    struct CodeBlock::Layout
    {
        explicit Layout(const QJsonObject &block) :
            title(block["frame"] == "none" ? QString() : block["title"].toString()),
            language(block["language"].toString().toUpper()),
            terminal(block["frame"] == "terminal"),
            numbers(block["numbers"].toBool(true)),
            wrap(block["wrap"].toBool(true)),
            preserveIndent(block["preserveIndent"].toBool(true)),
            start(block["start"].toInt(1))
        {
            for (const QJsonValue value: block["lines"].toArray())
            {
                if (!lines.empty())
                    source += '\n';
                auto &line = lines.emplace_back();
                line.offset = source.size();
                line.label = value["label"].toString();
                line.mark = value["mark"].toString();
                line.spans = value["spans"].toArray();
                for (const QJsonValue span: std::as_const(line.spans))
                    source += span["text"].toString();
                line.text.setText(source.mid(line.offset));
            }
        }

        QString title, language, source;
        bool terminal, numbers, wrap, preserveIndent;
        qint64 start;
        std::deque<Line> lines;
        QHash<int, int> sectionTops;
        QFont font;
        int width = -1, height = 0, overflow = 0;
        int header = 0, step = 0, padding = 0, textLeft = 0, numberPadding = 0;
    };

    CodeBlock::CodeBlock(QJsonObject block, QWidget *parent, bool embedded) :
        QWidget(parent),
        _embedded(embedded),
        _copy(new CodeButton(Icon::Copy, _style, this)),
        _scroll(new QScrollBar(Qt::Horizontal, this))
    {
        // 图表和代码树也可提供独立的代码节点。未知格式只展示公开替代文字。
        if (block.value("type") != "code")
            block = {{"lines", QJsonArray{textBlock(fallbackText(block))}}, {"numbers", false}};
        _layout = std::make_unique<Layout>(block);
        if (_embedded)
            setAccessibleName(block.value("title").toString());
        setCursor(Qt::IBeamCursor);
        setFocusPolicy(Qt::ClickFocus);
        _copy->setAccessibleName(tr("复制代码"));
        _copy->setToolTip(_copy->accessibleName());
        auto *feedback = new QTimer(this);
        feedback->setSingleShot(true);
        connect(_copy, &QAbstractButton::clicked, this, [this, feedback] {
            QGuiApplication::clipboard()->setText(_layout->source);
            _copy->setChecked(true);
            feedback->start(CopyFeedbackMs);
        });
        connect(feedback, &QTimer::timeout, this, [this] { _copy->setChecked(false); });
        // 代码树自己负责边框与滚动，内嵌长文件无需二次折叠。
        if (!_embedded && _layout->lines.size() >= CollapseThreshold)
        {
            _toggle = new CodeButton(Icon::Expand, _style, this);
            connect(_toggle, &QAbstractButton::clicked, this, &CodeBlock::toggleFold);
        }
        for (const QJsonValue range: block["collapse"].toArray())
        {
            const int begin = range[0].toInt();
            const int end = range[1].toInt();
            if (begin < 1 || end < begin || end > int(_layout->lines.size()))
                continue;
            const int first = begin - 1;
            if (_sections.contains(first))
                continue;
            auto *section = new CodeButton(Icon::Expand, _style, this);
            section->setText(tr("%1 行代码").arg(end - first));
            _sections.insert(first, {end, section});
            connect(section, &QAbstractButton::clicked, this, &CodeBlock::toggleFold);
        }
        _scroll->setCursor(Qt::ArrowCursor);
        _scroll->hide();
        connect(_scroll, &QScrollBar::valueChanged, this, qOverload<>(&QWidget::update));
    }

    CodeBlock::~CodeBlock() = default;

    void CodeBlock::setStyle(const Style &style)
    {
        _style = style;
        auto &d = *_layout;
        d.width = -1;
        d.header = d.terminal || !d.title.isEmpty() ? qRound(HeaderRem * style.rem) : 0;
        d.step = qRound(LineRem * style.rem);
        d.padding = qRound(PaddingRem * style.rem);
        d.font = style.mono;
        d.font.setPixelSize(qRound(FontRem * style.rem));
        d.font.setWeight(QFont::DemiBold);
        const QFontMetricsF metrics(d.font);
        const auto ch = metrics.horizontalAdvance('0');
        const auto digits = qMax(MinNumberDigits, QString::number(int(d.lines.size()) + d.start - 1).size());
        d.numberPadding = qRound(NumberPaddingChars * ch);
        d.textLeft = d.padding + (d.numbers ? qRound((digits + 2 * NumberPaddingChars) * ch) : 0);

        QTextOption option;
        option.setTextDirection(Qt::LeftToRight);
        option.setWrapMode(d.wrap ? QTextOption::WrapAtWordBoundaryOrAnywhere : QTextOption::NoWrap);
        option.setTabStopDistance(TabSpaces * metrics.horizontalAdvance(' '));
        for (auto &line: d.lines)
        {
            line.format(d.font, option, style.dark);
            if (d.wrap && d.preserveIndent)
            {
                const auto text = line.text.text();
                int length = 0;
                while (length < text.size() && text[length].isSpace())
                    ++length;
                line.indent = qRound(metrics.horizontalAdvance(text.left(length), option));
            }
        }
        _scroll->setStyleSheet(
            QStringLiteral("QScrollBar:horizontal{background:transparent;}"
                           "QScrollBar::handle:horizontal{background:%1;border-radius:4px;min-width:18px;}"
                           "QScrollBar::sub-line:horizontal,QScrollBar::add-line:horizontal{width:0;}"
                           "QScrollBar::sub-page:horizontal,QScrollBar::add-page:horizontal{background:transparent;}")
                .arg(style.outline.name()));
        placeControls();
        update();
    }

    // 每个源行独立排版。软换行只影响绘制坐标，保留源码偏移、行号和标记。
    const CodeBlock::Layout &CodeBlock::layoutFor(int width) const
    {
        auto &d = *_layout;
        if (d.width == width)
            return d;
        d.width = width;
        d.overflow = 0;
        const int available = qMax(1, width - d.textLeft - d.padding);
        const bool preview = _toggle && !_toggle->isChecked();
        const int limit = d.header + _style.rem + d.step * PreviewLines;
        int y = d.header + _style.rem;
        int hiddenUntil = 0;
        d.sectionTops.clear();
        for (int i = 0; i < int(d.lines.size()); ++i)
        {
            auto &line = d.lines[i];
            line.top = line.bottom = 0;
            if (i < hiddenUntil || (preview && y >= limit))
                continue;
            if (auto it = _sections.constFind(i); it != _sections.cend())
            {
                d.sectionTops.insert(i, y);
                y += d.step;
                if (!it->button->isChecked())
                {
                    hiddenUntil = it->end;
                    continue;
                }
            }
            if (line.label.size() > 1)
                y += d.step;
            line.top = y;
            line.text.beginLayout();
            while (true)
            {
                auto row = line.text.createLine();
                if (!row.isValid())
                    break;
                const int indent = row.lineNumber() == 0 ? 0 : qMin(line.indent, available / 2);
                row.setLineWidth(available - indent);
                row.setPosition({qreal(indent), y - line.top + (d.step - row.height()) / 2});
                if (!d.wrap)
                    d.overflow = qMax(d.overflow, qCeil(row.naturalTextWidth()) - available);
                y += d.step;
            }
            line.text.endLayout();
            line.bottom = y;
        }
        if (preview)
            y = qMin(y, limit);
        d.height = y + _style.rem + (d.overflow ? ScrollHeight : 0);
        return d;
    }

    int CodeBlock::heightForWidth(int width) const
    {
        return layoutFor(width).height;
    }

    void CodeBlock::placeControls()
    {
        const auto &d = layoutFor(width());
        const int inset = _style.compact ? CompactInset : ActionInset;
        const int top = d.header ? (d.header - ActionSize) / 2 : inset;
        _copy->setGeometry(width() - inset - ActionSize, top, ActionSize, ActionSize);
        if (_toggle)
        {
            _toggle->setGeometry(_copy->x() - inset - ActionSize, top, ActionSize, ActionSize);
            _toggle->setToolTip(_toggle->isChecked() ? tr("折叠代码块") : tr("展开代码块"));
            _toggle->setAccessibleName(_toggle->toolTip());
        }
        for (auto it = _sections.cbegin(); it != _sections.cend(); ++it)
        {
            auto *button = it->button;
            button->setFont(d.font);
            button->setVisible(d.sectionTops.contains(it.key()));
            button->setGeometry(inset, d.sectionTops.value(it.key()), qMax(1, width() - inset * 2), d.step);
        }
        _copy->raise();
        _scroll->setRange(0, d.overflow);
        _scroll->setPageStep(width());
        _scroll->setGeometry(inset, height() - ScrollHeight, qMax(1, width() - inset * 2), ScrollHeight);
        _scroll->setVisible(d.overflow > 0);
    }

    void CodeBlock::toggleFold()
    {
        _layout->width = -1;
        placeControls();
        update();
        emit heightChanged();
    }

    void CodeBlock::resizeEvent(QResizeEvent *)
    {
        placeControls();
    }

    void CodeBlock::enterEvent(QEnterEvent *)
    {
        update();
    }

    void CodeBlock::leaveEvent(QEvent *)
    {
        update();
    }

    void CodeBlock::wheelEvent(QWheelEvent *event)
    {
        const auto delta = event->pixelDelta().isNull() ? event->angleDelta() / 2 : event->pixelDelta();
        if (_scroll->maximum() && (delta.x() || event->modifiers().testFlag(Qt::ShiftModifier)))
            _scroll->setValue(_scroll->value() - (delta.x() ? delta.x() : delta.y()));
        else
            event->ignore();
    }

    void CodeBlock::drawHeader(QPainter &painter, const Layout &d) const
    {
        const int rem = _style.rem;
        if (d.header)
        {
            painter.fillRect(0, 0, width(), d.header, _style.codeHeader);
            QColor titleColor = titleForeground(_style.dark);
            painter.setPen(titleColor);
            QFont titleFont = d.font;
            titleFont.setPointSizeF(TitleRem * rem * 72 / logicalDpiY());
            titleFont.setLetterSpacing(QFont::AbsoluteSpacing, (TitleRem * rem - qRound(TitleRem * rem)) * .6);
            painter.setFont(titleFont);
            const qreal border = qFloor(BorderWidth * devicePixelRatioF()) / devicePixelRatioF();
            const int left = d.terminal ? rem * 4 : rem + qRound(border);
            const int right = _toggle ? _toggle->x() : _copy->x();
            const auto title = painter.fontMetrics().elidedText(d.title, Qt::ElideRight, qMax(0, right - left - rem));
            const QRect titleRect(left, 0, right - left, d.header);
            painter.drawText(titleRect, d.terminal ? Qt::AlignCenter : Qt::AlignVCenter, title);
            if (d.terminal)
            {
                painter.setPen(Qt::NoPen);
                titleColor.setAlphaF(.15);
                painter.setBrush(titleColor);
                for (int i = 0; i < 3; ++i)
                    painter.drawEllipse(QPointF(rem * (1.25 + i), d.header / 2.), rem * .3, rem * .3);
            }
            else
            {
                const qreal tabWidth = painter.fontMetrics().horizontalAdvance(title) + 2 * rem;
                painter.fillRect(QRectF(border, d.header - border, tabWidth, border), _style.primary);
            }
        }
        else if (!_style.compact && !d.language.isEmpty() && !underMouse() && !_copy->hasFocus() &&
                 !(_toggle && _toggle->hasFocus()))
        {
            QFont label = _style.font;
            label.setPixelSize(qRound(rem * BadgeRem));
            label.setWeight(QFont::Medium);
            painter.setFont(label);
            const int w = painter.fontMetrics().horizontalAdvance(d.language) + rem;
            const QRectF badge(width() - w - rem / 2., rem / 2., w, rem * BadgeHeightRem);
            painter.setPen(_style.outline);
            painter.setBrush(_style.high);
            painter.drawRoundedRect(badge, ActionRadius, ActionRadius);
            painter.setPen(_style.text);
            painter.drawText(badge, Qt::AlignCenter, d.language);
        }
    }

    void CodeBlock::drawLines(QPainter &painter, const Layout &d, const QRect &clip) const
    {
        painter.setFont(d.font);
        const int x = d.textLeft - _scroll->value();
        for (int i = 0; i < int(d.lines.size()); ++i)
        {
            const auto &line = d.lines[i];
            const bool longLabel = line.label.size() > 1;
            const int top = line.top - (longLabel ? d.step : 0);
            if (!line.bottom || line.bottom <= clip.top() || top > clip.bottom())
                continue;

            const auto scale = devicePixelRatioF();
            const qreal divider = qRound((x - d.padding) * scale) / scale;
            const int height = line.bottom - top;
            const bool marked = !line.mark.isEmpty();
            if (marked)
            {
                const auto colors = marker(line.mark, _style.dark);
                const qreal bar = MarkerRem * _style.rem;
                painter.fillRect(0, top, width(), height, colors.fill);
                painter.fillRect(QRectF(divider, top, bar, height), colors.border);
                if (!line.label.isEmpty())
                {
                    const int available = longLabel ? width() - x - d.padding : d.padding;
                    const auto label = painter.fontMetrics().elidedText(line.label, Qt::ElideRight, available);
                    const QRectF badge(divider, top, painter.fontMetrics().horizontalAdvance(label) + _style.rem / 2,
                                       d.step);
                    painter.fillRect(badge, colors.border);
                    painter.setPen(Qt::white);
                    painter.drawText(badge, Qt::AlignCenter, label);
                }
                else if (colors.sign.isValid())
                {
                    painter.setPen(colors.sign);
                    painter.drawText(QRectF(divider, top, d.padding, d.step), Qt::AlignCenter,
                                     line.mark == "ins" ? "+" : "-");
                }
            }
            else if (d.numbers)
                painter.fillRect(QRectF(divider, top, qFloor(BorderWidth * scale) / scale, height),
                                 separator(_style.dark));

            if (d.numbers)
            {
                painter.setPen(marked ? foreground(_style.dark) : gutter(_style.dark));
                painter.drawText(QRectF(0, line.top, divider - d.numberPadding, d.step),
                                 Qt::AlignRight | Qt::AlignVCenter, QString::number(i + d.start));
            }
            line.drawHighlights(painter, _style, x, d.step);
            QList<QTextLayout::FormatRange> selections;
            const int begin = qMax(0, qMin(_anchor, _cursor) - line.offset);
            const int end = qMin(int(line.text.text().size()), qMax(_anchor, _cursor) - line.offset);
            if (begin < end)
            {
                QTextCharFormat format;
                format.setBackground(_style.selection);
                selections.append({begin, end - begin, format});
            }
            line.text.draw(&painter, QPoint(x, line.top), selections);
        }
    }

    void CodeBlock::paintEvent(QPaintEvent *event)
    {
        const auto &d = layoutFor(width());
        QPainter painter(this);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        QPainterPath frame;
        const qreal radius = _embedded ? 0 : RadiusRem * _style.rem + BorderWidth;
        frame.addRoundedRect(rect(), radius, radius);
        painter.setClipPath(frame);
        painter.fillPath(frame, _style.codeBackground);
        drawLines(painter, d, event->rect());
        if (_toggle && !_toggle->isChecked())
        {
            const qreal top = height() - FadeRem * _style.rem;
            QLinearGradient fade(0, top, 0, height());
            auto color = _style.codeBackground;
            color.setAlpha(0);
            fade.setColorAt(0, color);
            fade.setColorAt(1, _style.codeBackground);
            painter.fillRect(rect(), fade);
        }
        drawHeader(painter, d);
    }

    int CodeBlock::cursorAt(QPoint pos) const
    {
        const auto &d = layoutFor(width());
        int end = 0;
        for (const auto &line: d.lines)
        {
            if (!line.bottom)
                continue;
            if (pos.y() < line.top)
                return line.offset;
            if (pos.y() < line.bottom)
            {
                const auto row = line.text.lineAt((pos.y() - line.top) / d.step);
                return line.offset + row.xToCursor(pos.x() - d.textLeft + _scroll->value());
            }
            end = line.offset + line.text.text().size();
        }
        return end;
    }

    void CodeBlock::mousePressEvent(QMouseEvent *event)
    {
        if (event->button() == Qt::LeftButton)
        {
            _anchor = _cursor = cursorAt(event->pos());
            update();
        }
    }

    void CodeBlock::mouseMoveEvent(QMouseEvent *event)
    {
        if (event->buttons() & Qt::LeftButton)
        {
            _cursor = cursorAt(event->pos());
            update();
        }
    }

    void CodeBlock::keyPressEvent(QKeyEvent *event)
    {
        if (event->matches(QKeySequence::Copy) && _anchor != _cursor)
            QGuiApplication::clipboard()->setText(_layout->source.mid(qMin(_anchor, _cursor), qAbs(_anchor - _cursor)));
        else if (event->matches(QKeySequence::SelectAll))
        {
            _anchor = 0;
            _cursor = _layout->source.size();
            update();
        }
        else
            QWidget::keyPressEvent(event);
    }
} // namespace Markdown
