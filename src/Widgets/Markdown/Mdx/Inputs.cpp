#include "ControlStyle.h"
#include "../../RoundedRect.h"
#include <QCheckBox>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QSlider>

namespace Markdown::Mdx::Controls
{
    namespace
    {
        constexpr int SwitchBorder = 2, BoxRadius = 2, ThumbGap = 6, RailCorner = 2;

        // 使用 Qt 输入控件保留焦点导航、系统输入法和无障碍状态。重排不重建控件。
        template <class T> class Input final : public Atom
        {
        public:
            Input(const QJsonObject &props, QWidget *parent) :
                Atom(parent),
                _widget(props, this)
            {
                _widget.setAccessibleName(props["label"].toString());
                _widget.setDisabled(props["disabled"].toBool());
                _widget.setAttribute(Qt::WA_Hover);
                setFocusProxy(&_widget);
            }

            QSizeF measure(int available, const Style &style) override
            {
                const auto size = _widget.measure(available, style);
                _widget.setGeometry(QRect(QPoint(), size));
                _widget.update();
                return size;
            }

        private:
            T _widget;
        };

        class Toggle final : public QCheckBox
        {
        public:
            Toggle(const QJsonObject &props, QWidget *parent) :
                QCheckBox(parent),
                _switch(props["kind"] == "Switch"),
                _icons(props["icons"].toBool())
            {
                setCursor(Qt::PointingHandCursor);
                setTristate(props["triState"].toBool());
                connect(this, &QCheckBox::checkStateChanged, this, [this](Qt::CheckState state) {
                    _selection.moveTo(state != Qt::Unchecked, !isVisible() || _style.reduceMotion);
                });
                const auto initial = props["checked"];
                setCheckState(isTristate() && initial.isNull() ? Qt::PartiallyChecked
                              : initial.toBool()               ? Qt::Checked
                                                               : Qt::Unchecked);
            }

            QSize measure(int available, const Style &style)
            {
                _style = style;
                const int side = qRound(1.125 * style.rem);
                return _switch ? QSize(qMin(available, qRound(3.25 * style.rem)), 2 * style.rem)
                               : QSize(qMin(available, side), side);
            }

        private:
            bool hitButton(const QPoint &pos) const override
            {
                return rect().contains(pos);
            }

            void nextCheckState() override
            {
                // 参考示例为未选、选中、半选，顺序与 Qt 默认三态循环不同。
                if (isTristate())
                    setCheckState(checkState() == Qt::Unchecked ? Qt::Checked
                                  : checkState() == Qt::Checked ? Qt::PartiallyChecked
                                                                : Qt::Unchecked);
                else
                    QCheckBox::nextCheckState();
            }

            void paintEvent(QPaintEvent *) override
            {
                const auto &s = _style;
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                if (!isEnabled())
                    p.setOpacity(Disabled);
                const qreal t = _selection.value();
                const qreal radius = _switch ? height() / 2. : BoxRadius;
                const auto box = QRectF(rect()).adjusted(1, 1, -1, -1);
                p.setPen(QPen(_switch ? s.strongOutline : s.muted, SwitchBorder));
                p.setBrush(_switch ? s.highest : QColor(Qt::transparent));
                p.drawRoundedRect(box, radius, radius);
                p.setPen(QPen(opacity(s.primary, t), SwitchBorder));
                p.setBrush(opacity(s.primary, t));
                p.drawRoundedRect(box, radius, radius);

                if (_switch)
                {
                    const qreal size = (_icons ? 1.5 : 1 + .5 * t) * s.rem;
                    const qreal x = s.rem + (width() - 2 * s.rem) * t;
                    const QPointF center(x, height() / 2.);
                    p.setPen(Qt::NoPen);
                    p.setBrush(s.strongOutline);
                    p.drawEllipse(center, size / 2, size / 2);
                    p.setBrush(opacity(s.onPrimary, t));
                    p.drawEllipse(center, size / 2, size / 2);
                    if (_icons && s.icon)
                    {
                        QRectF mark(0, 0, s.rem, s.rem);
                        mark.moveCenter(center);
                        s.icon(p, isChecked() ? Icon::Check : Icon::Close, mark,
                               isChecked() ? s.primary : s.baseSurface);
                    }
                }
                else if (t > 0)
                {
                    p.save();
                    p.translate(QRectF(rect()).center());
                    p.scale(t, t);
                    const qreal half = height() / 2.;
                    if (checkState() == Qt::PartiallyChecked)
                    {
                        p.setPen(QPen(s.onPrimary, 2, Qt::SolidLine, Qt::RoundCap));
                        p.drawLine(QPointF(-half / 2, 0), QPointF(half / 2, 0));
                    }
                    else if (s.icon)
                        s.icon(p, Icon::Check, QRectF(-half, -half, height(), height()), s.onPrimary);
                    p.restore();
                }
                if (isDown() || underMouse())
                {
                    p.setPen(Qt::NoPen);
                    p.setBrush(opacity(s.text, isDown() ? Press : Hover));
                    p.drawRoundedRect(box, radius, radius);
                }
                if (keyboardFocus(*this))
                {
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(isChecked() ? s.onPrimary : s.primary, FocusWidth));
                    p.drawRoundedRect(box.adjusted(1, 1, -1, -1), radius, radius);
                }
            }

            Style _style;
            bool _switch, _icons;
            Transition _selection{this};
        };

        class Slider final : public QSlider
        {
        public:
            Slider(const QJsonObject &props, QWidget *parent) :
                QSlider(Qt::Horizontal, parent)
            {
                setCursor(Qt::PointingHandCursor);
                // 留出区间相减、翻页和拖动时按步长取整的整数空间。
                constexpr int limit = 1'000'000;
                setRange(qBound(-limit, props["min"].toInt(), limit), qBound(-limit, props["max"].toInt(100), limit));
                setSingleStep(qBound(1, props["step"].toInt(1), limit));
                setPageStep(10 * singleStep());
                setValue(props["value"].toInt(50));
            }

            QSize measure(int available, const Style &style)
            {
                _style = style;
                return {available, qRound((style.touchTarget ? 2.75 : 1.75) * style.rem)};
            }

        private:
            void paintEvent(QPaintEvent *) override
            {
                const auto &s = _style;
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                p.setPen(Qt::NoPen);
                if (!isEnabled())
                    p.setOpacity(Disabled);

                const qreal rem = s.rem, h = height();
                const qreal x = width() * qreal(value() - minimum()) / qMax(1, maximum() - minimum());
                const bool focus = keyboardFocus(*this);
                const qreal half = rem / (isSliderDown() || focus ? 16 : 8);
                const qreal gap = half + ThumbGap;
                auto rail = [&](qreal start, qreal end, bool active) {
                    const qreal r = qMin(rem, end - start) / 2;
                    if (r <= 0)
                        return;
                    const qreal inner = qMin<qreal>(r, RailCorner);
                    const qreal left = active ? r : inner, right = active ? inner : r;
                    p.fillPath(UiShape::corners({start, (h - rem) / 2, end - start, rem}, left, right, right, left),
                               active ? s.primary : s.secondaryContainer);
                };
                rail(0, x - gap, true);
                rail(x + gap, width(), false);
                p.setBrush(s.primary);
                const auto tick = width() - rem / 2;
                if (qAbs(tick - x) > gap + rem / 8)
                    p.drawEllipse(QPointF(tick, h / 2), rem / 8, rem / 8);
                const QRectF thumb(qBound(0., x - half, qMax(0., width() - 2 * half)), 0, half * 2, h);
                if (focus)
                {
                    p.setBrush(Qt::NoBrush);
                    p.setPen(QPen(s.secondary, FocusWidth));
                    p.drawRoundedRect(thumb.adjusted(-Bar, 1, Bar, -1), Bar, Bar);
                    p.setBrush(s.primary);
                    p.setPen(Qt::NoPen);
                }
                p.drawRoundedRect(thumb, half, half);
            }

            void seek(qreal x)
            {
                const auto steps = qBound(0., x / qMax(1, width()), 1.) * (maximum() - minimum()) / singleStep();
                setValue(minimum() + qRound(steps) * singleStep());
            }

            void mousePressEvent(QMouseEvent *event) override
            {
                if (event->button() != Qt::LeftButton)
                    return event->ignore();
                setSliderDown(true);
                seek(event->position().x());
                update();
            }

            void mouseMoveEvent(QMouseEvent *event) override
            {
                if (isSliderDown())
                    seek(event->position().x());
            }

            void mouseReleaseEvent(QMouseEvent *) override
            {
                setSliderDown(false);
                update();
            }

            void wheelEvent(QWheelEvent *event) override
            {
                event->ignore();
            }

            void keyPressEvent(QKeyEvent *event) override
            {
                const int key = event->key();
                if (event->modifiers().testFlag(Qt::ShiftModifier) && key >= Qt::Key_Left && key <= Qt::Key_Down)
                    setValue(value() + (key == Qt::Key_Left || key == Qt::Key_Down ? -pageStep() : pageStep()));
                else
                    QSlider::keyPressEvent(event);
            }

            Style _style;
        };

        class Field final : public QLineEdit
        {
        public:
            Field(const QJsonObject &props, QWidget *parent) :
                QLineEdit(props["value"].toString(), parent),
                _outlined(props["variant"] == "outlined"),
                _label(props["hideLabel"].toBool() ? QString() : props["label"].toString()),
                _hint(props["placeholder"].toString())
            {
                setFrame(false);
                connect(this, &QLineEdit::textChanged, this, &Field::floatLabel);
                floatLabel();
            }

            QSize measure(int available, const Style &style)
            {
                _style = style;
                auto pal = palette();
                pal.setColor(QPalette::Base, Qt::transparent);
                pal.setColor(QPalette::Text, style.text);
                pal.setColor(QPalette::PlaceholderText, style.muted);
                pal.setColor(QPalette::Highlight, style.primaryContainer);
                pal.setColor(QPalette::HighlightedText, style.onPrimaryContainer);
                setPalette(pal);
                setFont(style.font);
                setTextMargins(style.rem - 2, 0, style.rem - 2, 0);
                return {available, 3 * style.rem};
            }

        private:
            void floatLabel()
            {
                setPlaceholderText(hasFocus() || _label.isEmpty() ? _hint : QString());
                _float.moveTo(hasFocus() || !text().isEmpty(), !isVisible() || _style.reduceMotion, ShortMs);
            }

            void focusInEvent(QFocusEvent *event) override
            {
                QLineEdit::focusInEvent(event);
                floatLabel();
            }

            void focusOutEvent(QFocusEvent *event) override
            {
                QLineEdit::focusOutEvent(event);
                floatLabel();
            }

            void paintEvent(QPaintEvent *event) override
            {
                const auto &s = _style;
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                if (!isEnabled())
                    p.setOpacity(Disabled);
                const int stroke = _outlined ? hasFocus() ? 2 : 1 : 0;
                p.setPen(stroke ? QPen(hasFocus() ? s.primary : s.strongOutline, stroke) : QPen(Qt::NoPen));
                p.setBrush(_outlined ? s.baseSurface : s.dark ? s.inlineCode : s.high);
                const auto box = QRectF(rect()).adjusted(stroke / 2., stroke / 2., -stroke / 2., -stroke / 2.);
                p.drawRoundedRect(box, Radius, Radius);
                p.setPen(Qt::NoPen);
                if (!_outlined && (underMouse() || hasFocus()))
                {
                    p.setBrush(opacity(s.text, hasFocus() ? .16 : Press));
                    p.drawRoundedRect(box, Radius, Radius);
                    if (hasFocus())
                    {
                        p.setBrush(s.primary);
                        p.drawRoundedRect(QRectF(Small, height() - Bar - 2, width() - 2 * Small, 2), 1, 1);
                    }
                }
                if (!_label.isEmpty())
                {
                    const auto t = _float.value();
                    auto label = s.font;
                    label.setPixelSize(qRound(s.rem * (1 - .25 * t)));
                    p.setFont(label);
                    p.setPen(t > .5 ? s.primary : s.muted);
                    const int line = qRound(s.rem * (1.5 - .5 * t));
                    const QRect area(s.rem, qRound((height() - line) * (1 - t) / 2), width() - 2 * s.rem, line);
                    p.drawText(area, Qt::AlignVCenter,
                               p.fontMetrics().elidedText(_label, Qt::ElideRight, area.width()));
                }
                p.end();
                QLineEdit::paintEvent(event);
            }

            Style _style;
            bool _outlined;
            QString _label, _hint;
            Transition _float{this};
        };
    } // namespace

    Atom *createInput(const QString &kind, const QJsonObject &node, QWidget *parent)
    {
        if (kind == "Checkbox" || kind == "Switch")
        {
            auto options = node["props"].toObject();
            options["kind"] = kind;
            return new Input<Toggle>(options, parent);
        }
        if (kind == "Slider")
            return new Input<Slider>(node["props"].toObject(), parent);
        if (kind == "TextField")
            return new Input<Field>(node["props"].toObject(), parent);
        return nullptr;
    }
} // namespace Markdown::Mdx::Controls
