#include "Block.h"
#include "BoxStyle.h"
#include "Controls.h"
#include "Feedback.h"
#include "../Document.h"
#include "../Typography.h"
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QJsonArray>
#include <QPainter>
#include <QTextLayout>

namespace Markdown::Mdx
{
    namespace
    {
        struct Item
        {
            Atom *widget;
            bool stretch;
            QSizeF size;
        };

        Item makeChild(const QJsonObject &node, const TypeStyle &type, QWidget *parent);

        // 每个盒子只负责直接子项。网格按行等高，纵向按内容收缩，横向保留控件的自然宽度。
        class Box final : public Atom
        {
        public:
            Box(const QJsonObject &node, const TypeStyle &type, QWidget *parent) :
                Atom(parent),
                _box(node, type),
                _kind(node["kind"].toString())
            {
                const auto props = node["props"].toObject();
                marginTop = _box.top;
                marginBottom = _box.bottom;
                _text.setText(node["text"].toString(props["content"].toString()));
                if (!_text.text().isEmpty())
                    setAccessibleName(_text.text());
                if (_box.outlined || _box.elevated)
                    setAttribute(Qt::WA_Hover);
                if (_box.elevated)
                {
                    _shadow = new QGraphicsDropShadowEffect(this);
                    setGraphicsEffect(_shadow);
                }
                for (const auto &value: node["children"].toArray())
                {
                    auto child = makeChild(value.toObject(), _box.type, this);
                    connect(child.widget, &Atom::heightChanged, this, &Atom::heightChanged);
                    connect(child.widget, &Atom::linkActivated, this, &Atom::linkActivated);
                    child.stretch |= _box.between && _children.isEmpty();
                    _children.append(child);
                }
            }

            QSizeF measure(int available, const Style &s) override
            {
                _style = s;
                _gap = px(_box.gap);
                _inset = px(_box.inset) + int(_box.border);
                if (_shadow)
                {
                    auto color = s.shadow;
                    color.setAlphaF(.12);
                    _shadow->setColor(color);
                    updateElevation();
                }
                const int width = qMax(1, available - qRound(2 * _inset));
                update();
                if (_kind == "Divider")
                    return QSizeF(available, 1);
                if (_children.isEmpty())
                    return measureLabel(width);
                if (_box.row)
                    return measureRow(width);
                const int columns = s.compact ? 1 : _box.columns;
                const auto height = columns > 1 ? measureGrid(width, columns) : measureStack(width);
                return QSizeF(available, height + 2 * _inset);
            }

        private:
            qreal px(qreal rem) const
            {
                return rem * _style.rem;
            }

            void updateElevation()
            {
                _shadow->setBlurRadius(underMouse() ? Metrics::Small : Metrics::Bar);
                _shadow->setOffset(0, underMouse() ? 2 : 1);
            }

            bool event(QEvent *event) override
            {
                if (_shadow && (event->type() == QEvent::Enter || event->type() == QEvent::Leave))
                    updateElevation();
                return Atom::event(event);
            }

            QSizeF measureLabel(int width)
            {
                if (_text.text().isEmpty())
                    return {qMin<qreal>(width, px(_box.width)), px(_box.height)};
                const auto &type = _box.type;
                _text.setFont(Typography::sized(_style.font, px(type.size)));
                if (type.bold || _style.dark)
                {
                    QTextCharFormat format;
                    format.setTextOutline(Typography::stroke(_style.*type.ink, px(type.size), type.bold, _style.dark));
                    _text.setFormats({{0, int(_text.text().size()), format}});
                }
                else
                    _text.clearFormats();
                const qreal limit = _box.width ? qMin<qreal>(width, px(_box.width)) : width;
                QTextOption option;
                option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
                _text.setTextOption(option);
                _text.beginLayout();
                qreal natural = 0;
                for (auto line = _text.createLine(); line.isValid(); line = _text.createLine())
                {
                    line.setLineWidth(limit);
                    natural = qMax(natural, line.naturalTextWidth());
                }
                _text.endLayout();
                _textHeight = px(type.line) * _text.lineCount();
                if (_kind == "Badge" && natural)
                    natural = qMax<qreal>(_style.rem, natural + px(.5));
                return {(_box.width ? limit : qMin(limit, natural)) + 2 * _inset,
                        qMax(_textHeight, px(_box.height)) + 2 * _inset};
            }

            qreal measureStack(int width)
            {
                qreal y = _inset, previous = 0;
                for (const auto &item: _children)
                {
                    const auto before = px(item.widget->marginTop);
                    y += _box.collapseMargins ? qMax(previous, before) : previous + before;
                    const auto size = item.widget->measure(width, _style);
                    const auto x = _box.type.center ? (width - size.width()) / 2 : 0;
                    // 子项按自身的局部尺寸排版。父项的半像素偏移不能再改变子项的宽高。
                    item.widget->setGeometry(QRect(QPointF(_inset + x, y).toPoint(), size.toSize()));
                    y += size.height() + _gap;
                    previous = px(item.widget->marginBottom);
                }
                return y - _gap - _inset + previous;
            }

            qreal measureGrid(int width, int columns)
            {
                const qreal track = (width - (columns - 1) * _gap) / columns;
                qreal y = _inset;
                for (int i = 0; i < _children.size(); i += columns)
                {
                    const int end = qMin(i + columns, int(_children.size()));
                    qreal height = 0;
                    for (int j = i; j < end; ++j)
                    {
                        auto &item = _children[j];
                        // 同一网格的列使用相同的可排字宽度，像素余量只在放置时分配。
                        item.size = item.widget->measure(qMax(1, qFloor(track)), _style);
                        height = qMax(height, item.size.height());
                    }
                    qreal x = _inset;
                    for (int j = i; j < end; ++j)
                    {
                        const auto &item = _children[j];
                        item.widget->setGeometry(QRectF(x, y, track, height).toRect());
                        x += track + _gap;
                    }
                    y += height + _gap;
                }
                return y - _gap - _inset;
            }

            QSizeF measureRow(int width)
            {
                // 先测按钮等固定宽度的内容，再把余量留给可折行的文字。
                qreal remaining = width - _gap * (_children.size() - 1);
                int shared = 0;
                for (auto &item: _children)
                {
                    if (item.stretch)
                    {
                        ++shared;
                        continue;
                    }
                    const int limit = _box.wrap ? width : qBound(1, qFloor(remaining), width);
                    item.size = item.widget->measure(limit, _style);
                    remaining -= item.size.width();
                }
                for (auto &item: _children)
                {
                    if (item.stretch)
                    {
                        const int limit = qMax(1, qFloor(remaining / shared--));
                        item.size = item.widget->measure(limit, _style);
                        remaining -= limit;
                    }
                }
                qreal y = _inset, natural = 0;
                for (int first = 0; first < _children.size();)
                {
                    int end = first;
                    qreal line = 0, height = px(_box.height);
                    while (end < _children.size())
                    {
                        const auto &size = _children[end].size;
                        if (_box.wrap && end > first && line + _gap + size.width() > width)
                            break;
                        line += (end == first ? 0 : _gap) + size.width();
                        height = qMax(height, size.height());
                        ++end;
                    }
                    qreal x = _inset + (_box.centered ? (width - line) / 2 : 0);
                    const auto extra = _box.between && end - first > 1 ? (width - line) / (end - first - 1) : 0;
                    for (int i = first; i < end; ++i)
                    {
                        auto &item = _children[i];
                        item.widget->setGeometry(QRectF(QPointF(x, y + (height - item.size.height()) / 2), item.size).toRect());
                        x += item.size.width() + _gap + extra;
                    }
                    y += height + _gap;
                    natural = qMax(natural, line);
                    first = end;
                }
                const bool fill = _box.between || _box.centered || _box.wrap;
                return {(fill ? width : natural) + 2 * _inset, y - _gap + _inset};
            }

            void paintEvent(QPaintEvent *) override
            {
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                if (_box.background || _box.border)
                {
                    const QColor outline = _box.outlined && underMouse() ? _style.strongOutline : _style.outline;
                    p.setPen(_box.border ? QPen(outline) : QPen(Qt::NoPen));
                    if (_box.background)
                        p.setBrush(_style.*_box.background);
                    QRectF frame(rect());
                    if (_box.border)
                        frame.adjust(.5, .5, -.5, -.5);
                    const auto radius = qMin(px(_box.radius), qMin(width(), height()) / 2.);
                    p.drawRoundedRect(frame, radius, radius);
                }
                if (_textHeight)
                {
                    p.setPen(_style.*_box.type.ink);
                    const auto top = (height() - _textHeight) / 2.;
                    const auto step = px(_box.type.line);
                    for (int i = 0; i < _text.lineCount(); ++i)
                    {
                        const auto line = _text.lineAt(i);
                        const auto x = _box.type.center ? (width() - line.naturalTextWidth()) / 2. : _inset;
                        line.draw(&p, {x, top + i * step + (step - line.height()) / 2.});
                    }
                }
            }

            const BoxStyle _box;
            const QString _kind;
            QList<Item> _children;
            QGraphicsDropShadowEffect *_shadow = nullptr;
            QTextLayout _text;
            Style _style;
            qreal _gap = 0, _inset = 0, _textHeight = 0;
        };

        Item makeChild(const QJsonObject &node, const TypeStyle &type, QWidget *parent)
        {
            const auto kind = node["kind"].toString();
            Atom *widget = createControl(kind, node, parent);
            if (!widget)
                widget = createFeedback(kind, node, parent);
            if (!widget && (kind == "div" || kind == "span" || kind == "p" || kind == "Card" ||
                            kind == "AccentBar" || kind == "Badge" || kind == "Divider"))
                widget = new Box(node, type, parent);
            if (!widget)
                return {new Box({{"kind", "span"}, {"text", fallbackText(node)}}, type, parent), false, {}};
            return {widget, node["class"].toString().split(' ').contains("flex-1"), {}};
        }
    } // namespace

    Atom *createBlock(const QJsonObject &root, QWidget *parent)
    {
        return makeChild(root, {}, parent).widget;
    }
} // namespace Markdown::Mdx
