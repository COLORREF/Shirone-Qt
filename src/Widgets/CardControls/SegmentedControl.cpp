#include "SegmentedControl.h"
#include "PanelButton.h"
#include "Widgets/RoundedRect.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Widgets/UiMotion.h"
#include <QButtonGroup>
#include <QHBoxLayout>

namespace
{
    namespace M = UiMetrics::PanelButton;
    using Icon = UiMetrics::IconKind;

    class Segment final : public PanelButton
    {
    public:
        Segment(QWidget *parent, int rem, const QString &title, Icon icon) :
            PanelButton(parent, {rem}, title, M::SwitchHeight),
            _icon(icon)
        {
            setCheckable(true);
            if (icon != Icon::Count)
            {
                setToolTip(title);
                setFixedSize(Interaction::target(s.px(M::IconWidth)), Interaction::target(s.px(M::IconHeight)));
            }
            connect(&_motion, &UiMotion::valueChanged, this, [this](const QVariant &v) {
                _roundness = v.toReal();
                update();
            });
            connect(this, &QAbstractButton::toggled, this, [this](bool checked) {
                if (isVisible())
                    _motion.play(_roundness, checked ? 1. : 0.);
                else
                    _roundness = checked ? 1 : 0;
            });
        }

        QPainterPath shape() const override
        {
            const auto outer = height() / 2.;
            const auto base = s.px(isDown() ? M::PressRadius : M::ItemRadius);
            const auto inner = base + (outer - base) * _roundness;
            const auto items = group()->buttons();
            const auto l = items.first() == this ? outer : inner, r = items.last() == this ? outer : inner;
            return UiShape::corners(rect(), l, r, r, l);
        }

        void draw(QPainter &p) override
        {
            p.fillPath(shape(),
                       colors[isChecked() ? ColorRole::SecondaryContainer : ColorRole::SurfaceContainerHighest]);
            const auto role = isChecked() ? ColorRole::OnSecondaryContainer : ColorRole::OnSurfaceVariant;
            if (_icon != Icon::Count)
            {
                const int side = s.px(M::IconSize);
                SvgIcon::paint(p, _icon, QRect((width() - side) / 2, (height() - side) / 2, side, side), colors[role]);
                return;
            }
            const int prefix = isChecked() ? s.rem + s.px(M::TextGap) : 0;
            if (isChecked())
            {
                const int w = QFontMetrics(UiFont::make(s.px(M::Body), QFont::Medium), this).horizontalAdvance(text());
                const int x = qMax(0, (width() - w - prefix) / 2);
                SvgIcon::paint(p, Icon::Check, QRect(x, (height() - s.rem) / 2, s.rem, s.rem), colors[role]);
            }
            label(p, rect().adjusted(prefix, 0, 0, 0), text(), role, M::Body, QFont::Medium, Qt::AlignHCenter);
        }

    private:
        Icon _icon;
        UiMotion _motion{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Emphasized};
        qreal _roundness = 0;
    };
} // namespace

SegmentedControl::SegmentedControl(const QString &name, int rem, const QList<Option> &options, int current,
                                   QWidget *parent) :
    QWidget(parent)
{
    setAccessibleName(name);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    auto *group = new QButtonGroup(this);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(UiMetrics::PanelButton::SwitchGap);
    for (int i = 0; i < options.size(); ++i)
    {
        const auto &option = options[i];
        auto *button = new Segment(this, rem, option.label, option.icon);
        button->setObjectName(option.objectName);
        group->addButton(button, i);
        button->setChecked(i == current);
        row->addWidget(button, option.icon == UiMetrics::IconKind::Count ? 1 : 0);
    }
    connect(group, &QButtonGroup::idToggled, this, [this](int id, bool checked) {
        if (checked)
            emit currentChanged(id);
    });
}
