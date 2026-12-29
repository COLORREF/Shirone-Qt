#include "Block.h"
#include "BoxStyle.h"
#include "Controls.h"
#include "Feedback.h"
#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QJsonArray>
#include <QPainter>
#include <QTextLayout>

namespace Markdown::Mdx
{
    namespace
    {
        Atom *makeChild(const QJsonObject &node, const TypeStyle &type, QWidget *parent);

        // 每个盒子只负责直接子项。网格按行等高，纵向按内容收缩，横向保留控件的自然宽度。
        class Box final : public Atom
        {
            struct Item
            {
                Atom *widget;
                bool stretch;
                QSize size;
            };

        public:
            Box(const QJsonObject &node, const TypeStyle &type, QWidget *parent) :
                Atom(parent),
                _box(node, type),
                _kind(node["kind"].toString())
            {
                const auto props = node["props"].toObject();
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
                    const auto child = value.toObject();
                    auto *widget = makeChild(child, _box.type, this);
                    connect(widget, &Atom::heightChanged, this, &Atom::heightChanged);
                    connect(widget, &Atom::linkActivated, this, &Atom::linkActivated);
                    const bool stretch = (_box.between && _children.isEmpty()) ||
                                         child["class"].toString().split(' ').contains("flex-1");
                    _children.append({widget, stretch, {}});
                }
            }

            QSize measure(int available, const Style &s) override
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
                const int width = qMax(1, available - 2 * _inset);
                update();
                if (_kind == "Divider")
                    return {available, 1};
                if (_children.isEmpty())
                    return measureLabel(width);
                if (_box.row)
                    return measureRow(width);
                const int columns = s.compact ? 1 : _box.columns;
                const int height = columns > 1 ? measureGrid(width, columns) : measureStack(width);
                return {available, height + 2 * _inset + px(_box.top) + px(_box.bottom)};
            }

        private:
            int px(qreal rem) const
            {
                return qRound(rem * _style.rem);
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

            QSize measureLabel(int width)
            {
                if (_text.text().isEmpty())
                    return {qMin(width, px(_box.width)), px(_box.height)};
                const auto &type = _box.type;
                auto font = _style.font;
                font.setPixelSize(px(type.size));
                if (type.bold)
                    font.setWeight(QFont::Bold);
                _text.setFont(font);
                const int limit = _box.width ? qMin(width, px(_box.width)) : width;
                QTextOption option;
                option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
                _text.setTextOption(option);
                _text.beginLayout();
                const int step = px(type.line);
                qreal natural = 0;
                for (auto line = _text.createLine(); line.isValid(); line = _text.createLine())
                {
                    line.setLineWidth(limit);
                    natural = qMax(natural, line.naturalTextWidth());
                }
                _text.endLayout();
                _textHeight = step * _text.lineCount();
                int preferred = qCeil(natural);
                if (_kind == "Badge" && preferred)
                    preferred = qMax(_style.rem, preferred + px(.5));
                const int height = qMax(_textHeight, px(_box.height));
                return {(_box.width ? limit : qMin(limit, preferred)) + 2 * _inset,
                        height + 2 * _inset + px(_box.top) + px(_box.bottom)};
            }

            int measureStack(int width)
            {
                int y = _inset + px(_box.top);
                for (const auto &item: _children)
                {
                    const auto size = item.widget->measure(width, _style);
                    const int x = _box.type.center ? (width - size.width()) / 2 : 0;
                    item.widget->setGeometry(_inset + x, y, size.width(), size.height());
                    y += size.height() + _gap;
                }
                return y - _gap - _inset - px(_box.top);
            }

            int measureGrid(int width, int columns)
            {
                const int space = width - (columns - 1) * _gap;
                int y = _inset;
                for (int i = 0; i < _children.size(); i += columns)
                {
                    const int end = qMin(i + columns, int(_children.size()));
                    int height = 0;
                    for (int j = i; j < end; ++j)
                    {
                        const int col = j - i;
                        const int w = qMax(1, (col + 1) * space / columns - col * space / columns);
                        auto &item = _children[j];
                        item.size = item.widget->measure(w, _style);
                        height = qMax(height, item.size.height());
                    }
                    int x = _inset;
                    for (int j = i; j < end; ++j)
                    {
                        const auto &item = _children[j];
                        item.widget->setGeometry(x, y, item.size.width(), height);
                        x += item.size.width() + _gap;
                    }
                    y += height + _gap;
                }
                return y - _gap - _inset;
            }

            QSize measureRow(int width)
            {
                // 先测按钮等固定宽度的内容，再把余量留给可折行的文字。
                int remaining = width - _gap * (_children.size() - 1);
                int shared = 0;
                for (auto &item: _children)
                {
                    if (item.stretch)
                    {
                        ++shared;
                        continue;
                    }
                    const int limit = _box.wrap ? width : qBound(1, remaining, width);
                    item.size = item.widget->measure(limit, _style);
                    remaining -= item.size.width();
                }
                for (auto &item: _children)
                {
                    if (item.stretch)
                    {
                        const int limit = qMax(1, remaining / shared--);
                        item.size = item.widget->measure(limit, _style);
                        remaining -= limit;
                    }
                }
                int y = _inset, natural = 0;
                for (int first = 0; first < _children.size();)
                {
                    int end = first, line = 0, height = px(_box.height);
                    while (end < _children.size())
                    {
                        const auto &size = _children[end].size;
                        if (_box.wrap && end > first && line + _gap + size.width() > width)
                            break;
                        line += (end == first ? 0 : _gap) + size.width();
                        height = qMax(height, size.height());
                        ++end;
                    }
                    int x = _inset + (_box.centered ? (width - line) / 2 : 0);
                    const int extra = _box.between && end - first > 1 ? (width - line) / (end - first - 1) : 0;
                    for (int i = first; i < end; ++i)
                    {
                        auto &item = _children[i];
                        item.widget->setGeometry(QRect(QPoint(x, y + (height - item.size.height()) / 2), item.size));
                        x += item.size.width() + _gap + extra;
                    }
                    y += height + _gap;
                    natural = qMax(natural, line);
                    first = end;
                }
                const bool fill = _box.between || _box.centered || _box.wrap;
                return {(fill ? width : natural) + 2 * _inset, y - _gap + _inset + px(_box.bottom)};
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
                    const auto radius = qMin(px(_box.radius), qMin(width(), height()) / 2);
                    p.drawRoundedRect(frame, radius, radius);
                }
                if (_textHeight)
                {
                    p.setPen(_style.*_box.type.ink);
                    const auto top = (height() + px(_box.top) - px(_box.bottom) - _textHeight) / 2.;
                    const int step = px(_box.type.line);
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
            int _gap = 0, _inset = 0, _textHeight = 0;
        };

        Atom *makeChild(const QJsonObject &node, const TypeStyle &type, QWidget *parent)
        {
            const auto kind = node["kind"].toString();
            const auto props = node["props"].toObject();
            if (auto *widget = createControl(kind, props, node["text"].toString(), parent))
                return widget;
            if (auto *widget = createFeedback(kind, props, parent))
                return widget;
            return new Box(node, type, parent);
        }
    } // namespace

    Atom *createBlock(const QJsonObject &root, QWidget *parent)
    {
        return makeChild(root, {}, parent);
    }
} // namespace Markdown::Mdx
