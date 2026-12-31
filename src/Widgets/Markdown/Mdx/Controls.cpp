#include "Controls.h"
#include "ControlStyle.h"
#include "../Document.h"
#include "../Typography.h"
#include "../../RoundedRect.h"
#include <QAbstractButton>
#include <QButtonGroup>
#include <QJsonArray>
#include <QKeyEvent>
#include <QPainter>

namespace Markdown::Mdx::Controls
{
    namespace
    {
        enum class Kind
        {
            Button,
            Chip,
            Segment
        };

        class Action final : public QAbstractButton
        {
        public:
            Action(QWidget *parent, const Style &style, Kind kind, const QString &variant, const QString &label) :
                QAbstractButton(parent),
                _style(style),
                _kind(kind),
                _variant(variant)
            {
                setText(label);
                setAccessibleName(label);
                setCursor(Qt::PointingHandCursor);
                setFocusPolicy(Qt::StrongFocus);
                setAttribute(Qt::WA_Hover);
                setCheckable(kind != Kind::Button);
                connect(this, &QAbstractButton::toggled, this,
                        [this](bool checked) { _selection.moveTo(checked, !isVisible() || _style.reduceMotion); });
            }

            bool first = false, last = false;

            int checkWidth() const
            {
                return _kind == Kind::Chip ? ChipCheck + qRound(_style.rem / 2.) : _style.rem + Bar;
            }

        private:
            void keyPressEvent(QKeyEvent *event) override
            {
                if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
                    click();
                else
                    QAbstractButton::keyPressEvent(event);
            }

            void paintEvent(QPaintEvent *) override
            {
                const auto &s = _style;
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                const bool segment = _kind == Kind::Segment;
                const bool chip = _kind == Kind::Chip;
                const bool outlined = chip ? !isChecked() : _variant == "outlined";
                QColor fill(Qt::transparent), ink = s.primary;
                if (isChecked() || _variant == "tonal")
                {
                    fill = s.secondaryContainer;
                    ink = s.onSecondaryContainer;
                }
                else if (chip)
                    ink = s.text;
                else if (segment)
                {
                    fill = s.highest;
                    ink = s.muted;
                }
                else if (_variant == "elevated")
                    fill = s.low;
                else if (!outlined && _variant != "text")
                {
                    fill = s.primary;
                    ink = s.onPrimary;
                }

                const qreal pill = height() / 2.;
                qreal left = chip ? pill : Radius, right = left;
                if (segment)
                {
                    const qreal inner = isDown() ? Bar : Small;
                    const qreal radius = inner + (pill - inner) * _selection.value();
                    left = first ? pill : radius;
                    right = last ? pill : radius;
                }
                const bool focus = keyboardFocus(*this);
                const int stroke = focus ? FocusWidth : outlined ? 1 : 0;
                const auto box = QRectF(rect()).adjusted(stroke / 2., stroke / 2., -stroke / 2., -stroke / 2.);
                const auto path = UiShape::corners(box, left, right, right, left);
                if (!isEnabled())
                    p.setOpacity(Disabled);
                p.fillPath(path, fill);
                if (underMouse() || isDown())
                    p.fillPath(path, opacity(ink, isDown() ? Press : Hover));
                if (stroke)
                    p.strokePath(path, QPen(focus ? s.primary : s.strongOutline, stroke));

                const int check = isChecked() ? checkWidth() : 0;
                const auto label = fontMetrics().elidedText(text(), Qt::ElideRight, width() - check - Small);
                if (isChecked() && s.icon)
                {
                    const int size = segment ? s.rem : ChipCheck;
                    const qreal x = (width() - check - fontMetrics().horizontalAdvance(label)) / 2.;
                    QRectF mark(0, 0, size, size);
                    mark.moveCenter({x + size / 2., height() / 2.});
                    p.save();
                    p.setOpacity(p.opacity() * _selection.value());
                    s.icon(p, Icon::Check, mark, ink);
                    p.restore();
                }
                p.setPen(ink);
                p.drawText(rect().adjusted(check, 0, 0, 0), Qt::AlignCenter, label);
            }

            const Style &_style;
            Kind _kind;
            QString _variant;
            Transition _selection{this};
        };

        class Actions final : public Atom
        {
        public:
            Actions(Kind kind, const QJsonObject &props, const QString &text, QWidget *parent) :
                Atom(parent),
                _kind(kind),
                _full(props["full"].toBool())
            {
                setDisabled(props["disabled"].toBool());
                const auto variant = props["variant"].toString();
                if (kind == Kind::Button)
                {
                    auto *button =
                        new Action(this, _style, kind, variant, text.isEmpty() ? props["label"].toString() : text);
                    _buttons.append(button);
                    if (const auto link = safeUrl(props["href"].toString()); !link.isEmpty())
                        connect(button, &QAbstractButton::clicked, this, [this, link] { emit linkActivated(link); });
                    return;
                }

                const bool chips = kind == Kind::Chip;
                const bool multiple = props["multiple"].toBool();
                const auto items = props[chips ? "items" : "options"].toArray();
                const auto selected = props[chips ? "values" : "checkedValues"].toArray();
                auto *group = new QButtonGroup(this);
                // 单选筛选标签允许再次点击取消选择，分段按钮则始终保留单选。
                group->setExclusive(!chips && !multiple);
                for (const auto item: items)
                {
                    const auto choice = item.toObject();
                    const auto value = choice["value"];
                    auto *button = new Action(this, _style, kind, {}, choice["label"].toString());
                    button->first = _buttons.isEmpty();
                    button->last = _buttons.size() + 1 == items.size();
                    button->setDisabled(choice["disabled"].toBool());
                    button->setChecked(multiple ? selected.contains(value) : value == props["value"]);
                    group->addButton(button);
                    _buttons.append(button);
                }
                if (chips)
                    connect(group, &QButtonGroup::buttonClicked, this, [this, multiple](QAbstractButton *chosen) {
                        if (!multiple)
                            for (auto *button: _buttons)
                                if (button != chosen)
                                    button->setChecked(false);
                        // 勾号占用额外宽度，切换选中项可能改变行数。
                        emit heightChanged();
                    });
            }

            QSizeF measure(int available, const Style &style) override
            {
                _style = style;
                setFont(Typography::sized(style.font, style.rem * CodeSize));
                const int rem = style.rem;
                const bool chip = _kind == Kind::Chip;
                const bool segment = _kind == Kind::Segment;
                const int gap = segment ? SegmentGap : qRound(rem / 2.);
                const int h = segment ? rem * 3 - (style.touchTarget ? 0 : Small) : chip ? rem * 2 : qRound(2.5 * rem);
                int x = 0, y = 0;
                for (int i = 0; i < _buttons.size(); ++i)
                {
                    auto *button = _buttons[i];
                    const int text = fontMetrics().horizontalAdvance(button->text());
                    int w = text + (chip ? rem * 2 + 2 : rem * 3);
                    if (segment)
                        w = (available - x + gap) / (_buttons.size() - i) - gap;
                    else if (_full)
                        w = available;
                    else if (button->isChecked())
                        w += button->checkWidth();
                    w = qBound(1, w, available);
                    if (chip && x && x + w > available)
                    {
                        x = 0;
                        y += h + (style.touchTarget ? rem : gap);
                    }
                    button->setGeometry(x, y, w, h);
                    button->update();
                    x += w + gap;
                }
                return QSizeF(_kind == Kind::Button ? x - gap : available, y + h);
            }

        private:
            Style _style;
            Kind _kind;
            bool _full;
            QList<Action *> _buttons;
        };
    } // namespace
} // namespace Markdown::Mdx::Controls

namespace Markdown::Mdx
{
    Atom *createControl(const QString &kind, const QJsonObject &node, QWidget *parent)
    {
        using namespace Controls;
        if (kind == "Button")
            return new Actions(Kind::Button, node["props"].toObject(), node["text"].toString(), parent);
        if (kind == "Chips" || kind == "SegmentedButton")
        {
            const bool chips = kind == "Chips";
            const auto props = node["props"].toObject();
            // 每一项都会创建独立按钮，多选时还要逐项查找初始值。
            if (props[chips ? "items" : "options"].toArray().size() > 256 ||
                props[chips ? "values" : "checkedValues"].toArray().size() > 256)
                return nullptr;
            return new Actions(chips ? Kind::Chip : Kind::Segment, props, {}, parent);
        }
        return createInput(kind, node, parent);
    }
} // namespace Markdown::Mdx
