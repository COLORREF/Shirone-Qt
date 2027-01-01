#include "CardFlow.h"
#include "Core/SizeManager/Interaction.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QKeyEvent>
#include <QPainter>
#include <QVBoxLayout>

namespace T = UiMetrics::TagChip;
namespace M = UiMetrics::Sidebar;

CardFlow::CardFlow(QWidget *parent, int columnGap, int rowGap, Qt::Alignment alignment) :
    QWidget(parent),
    _columnGap(columnGap),
    _rowGap(rowGap),
    _alignment(alignment)
{
    QSizePolicy policy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
}

void CardFlow::add(QAbstractButton *button)
{
    _buttons.append(button);
    updateGeometry();
}

QSize CardFlow::sizeHint() const
{
    return {M::WrapWidth, heightForWidth(M::WrapWidth)};
}

int CardFlow::heightForWidth(int width) const
{
    return arrange(width, false);
}

void CardFlow::resizeEvent(QResizeEvent *)
{
    // 外层卡片按内容固定高度，换行后需按实际宽度重新约束父布局。
    setFixedHeight(arrange(width(), true));
}

int CardFlow::arrange(int width, bool place) const
{
    int y = 0, used = 0, lineHeight = 0;
    QList<QPair<QAbstractButton *, QSize>> line;
    const auto flush = [&] {
        int x = _alignment == Qt::AlignRight ? width - used : _alignment == Qt::AlignHCenter ? (width - used) / 2 : 0;
        for (const auto &[item, size]: line)
        {
            item->setGeometry(QRect(QPoint(x, y), size));
            x += size.width() + _columnGap;
        }
        line.clear();
    };
    for (auto *button: _buttons)
    {
        const auto hint = button->sizeHint();
        const int w = qMin(width, hint.width());
        const int h = button->hasHeightForWidth() ? button->heightForWidth(w) : hint.height();
        if (used && used + _columnGap + w > width)
        {
            if (place)
                flush();
            y += lineHeight + _rowGap;
            used = lineHeight = 0;
        }
        if (place)
            line.append({button, QSize(w, h)});
        used += w + (used ? _columnGap : 0);
        lineHeight = qMax(lineHeight, h);
    }
    if (place)
        flush();
    return y + lineHeight;
}

namespace
{
    class Chip final : public QAbstractButton
    {
    public:
        Chip(QWidget *parent, const Home::TaxonomyItem &item, bool counted, int rem,
             SvgIcon::Kind icon = SvgIcon::Kind::Count) :
            QAbstractButton(parent),
            _icon(icon),
            _scale(qreal(rem) / UiMetrics::Viewport::NormalRem),
            _count(counted ? QString::number(item.count) : QString())
        {
            setText(item.name);
            setAccessibleName(counted ? item.name + " " + _count : item.name);
            setFont(UiFont::make(px(T::Font), QFont::Medium));
            setFocusPolicy(Qt::TabFocus);
            setCursor(Qt::PointingHandCursor);
            setAttribute(Qt::WA_Hover);
            if (counted)
                _badge = qMax(px(T::BadgeMinWidth),
                              QFontMetrics(badgeFont(), this).horizontalAdvance(_count) + px(T::BadgePadding));
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }

        QSize sizeHint() const override
        {
            return {Interaction::target(qCeil(QFontMetricsF(font(), this).horizontalAdvance(text())) + reserved()),
                    Interaction::target(px(T::Height))};
        }
        bool hasHeightForWidth() const override
        {
            return true;
        }
        int heightForWidth(int width) const override
        {
            if (width >= sizeHint().width())
                return Interaction::target(px(T::Height));
            const int room = qMax(1, width - reserved());
            return qMax(Interaction::target(px(T::Height)),
                        fontMetrics().boundingRect(QRect(0, 0, room, 0), Qt::TextWrapAnywhere, text()).height() +
                            2 * px(T::Padding));
        }

    protected:
        void keyPressEvent(QKeyEvent *event) override
        {
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
                return click();
            QAbstractButton::keyPressEvent(event);
        }
        void paintEvent(QPaintEvent *) override
        {
            const auto &colors = Palette::instance();
            const int inset = px(T::Inset);
            const auto radius = isCheckable() ? px(T::Height / 4) : height() / 2.;
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            if (isCheckable())
            {
                p.setPen(isChecked() ? Qt::transparent : colors[ColorRole::Outline]);
                p.setBrush(isChecked() ? colors[ColorRole::SecondaryContainer] : Qt::transparent);
                p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), radius, radius);
            }
            else
            {
                p.setPen(Qt::NoPen);
                p.setBrush(colors[isDown()       ? ColorRole::BtnRegularBgActive
                                  : underMouse() ? ColorRole::BtnRegularBgHover
                                                 : ColorRole::BtnRegularBg]);
                p.drawRoundedRect(rect(), radius, radius);
            }
            if (underMouse() || hasFocus() || isDown())
            {
                p.setPen(Qt::NoPen);
                auto layer = colors[ColorRole::Primary];
                layer.setAlphaF(isDown() ? M::ItemPressed : M::ItemHover);
                p.setBrush(layer);
                p.drawRoundedRect(rect(), radius, radius);
            }
            if (hasFocus())
            {
                const int d = M::ItemFocusWidth / 2;
                p.setPen(QPen(colors[ColorRole::Primary], M::ItemFocusWidth));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(rect().adjusted(d, d, -d, -d), radius, radius);
            }
            p.setPen(colors[isChecked()     ? ColorRole::OnSecondaryContainer
                            : isCheckable() ? ColorRole::OnSurfaceVariant
                                            : ColorRole::BtnContent]);
            const auto wrap = width() < sizeHint().width() ? Qt::TextWrapAnywhere : Qt::TextSingleLine;
            if (checkWidth())
            {
                const int side = px(18);
                SvgIcon::paint(p, isChecked() ? SvgIcon::Kind::Check : _icon,
                               QRect(px(8), (height() - side) / 2, side, side), p.pen().color());
            }
            p.drawText(QRect(inset + checkWidth(), 0, width() - reserved(), height()), Qt::AlignCenter | wrap, text());
            if (!_badge)
                return;
            const int h = px(T::BadgeHeight);
            const QRect badge(width() - inset - _badge, (height() - h) / 2, _badge, h);
            p.setPen(Qt::NoPen);
            p.setBrush(colors[ColorRole::SecondaryContainer]);
            p.drawRoundedRect(badge, h / 2., h / 2.);
            p.setFont(badgeFont());
            p.setPen(colors[ColorRole::OnSecondaryContainer]);
            p.drawText(badge, Qt::AlignCenter, _count);
        }

    private:
        int px(int value) const
        {
            return qRound(value * _scale);
        }
        QFont badgeFont() const
        {
            return UiFont::make(px(T::BadgeFont), QFont::DemiBold);
        }
        int checkWidth() const
        {
            return isChecked() || _icon != SvgIcon::Kind::Count ? px(22) : 0;
        }
        int reserved() const
        {
            return 2 * px(T::Inset) + checkWidth() + (_badge ? _badge + px(T::IndexGap) : 0);
        }
        SvgIcon::Kind _icon;
        qreal _scale;
        QString _count;
        int _badge = 0;
    };
} // namespace

QAbstractButton *CardFlow::addAction(const QString &text, int rem, UiMetrics::IconKind icon)
{
    auto *chip = new Chip(this, {{}, text}, false, rem, icon);
    add(chip);
    return chip;
}

QAbstractButton *CardFlow::addFilter(const QString &text, int rem, UiMetrics::IconKind icon)
{
    auto *chip = addAction(text, rem, icon);
    chip->setCheckable(true);
    connect(chip, &QAbstractButton::toggled, this, [this] { setFixedHeight(arrange(width(), true)); });
    return chip;
}

TagCloud::TagCloud(const QList<Home::TaxonomyItem> &tags, Style style, int rem, QWidget *parent) :
    QWidget(parent)
{
    const bool counted = style == Style::Index;
    const auto px = [rem](int value) { return qRound(qreal(rem) * value / UiMetrics::Viewport::NormalRem); };
    const bool touch = Interaction::coarsePointer();
    auto *flow = new CardFlow(this, px(counted ? T::IndexGap : T::Gap),
                              px(touch     ? T::TouchGap
                                 : counted ? T::IndexRowGap
                                           : T::Gap));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(flow);
    for (const auto &tag: tags)
    {
        auto *button = new Chip(flow, tag, counted, rem);
        flow->add(button);
        connect(button, &QAbstractButton::clicked, this, [this, id = tag.id] { emit tagRequested(id); });
    }
}
