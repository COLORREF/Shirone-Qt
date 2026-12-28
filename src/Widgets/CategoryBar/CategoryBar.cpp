#include "CategoryBar.h"
#include "Core/SizeManager/Interaction.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/RoundedRect.h"
#include "Widgets/UiMotion.h"
#include <QAbstractButton>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QScroller>
#include <QWheelEvent>

namespace M = UiMetrics::Category;

namespace
{
    class CategoryScroller final : public QScrollArea
    {
    public:
        explicit CategoryScroller(QWidget *parent) :
            QScrollArea(parent)
        {
            setFrameShape(QFrame::NoFrame);
            setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            setWidgetResizable(true);
            setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            setFocusPolicy(Qt::NoFocus);
            setAutoFillBackground(false);
            viewport()->setAutoFillBackground(false);
            QScroller::grabGesture(viewport(), QScroller::TouchGesture);
        }

    protected:
        void wheelEvent(QWheelEvent *event) override
        {
            if (event->modifiers().testFlag(Qt::ControlModifier))
                return event->ignore();
            auto *bar = horizontalScrollBar();
            const bool pixels = !event->pixelDelta().isNull();
            const auto delta = pixels ? event->pixelDelta() : event->angleDelta();
            const int previous = bar->value();
            bar->setValue(previous - (delta.x() ? delta.x() : delta.y()) / (pixels ? 1 : M::WheelDivisor));
            // 到达边界后让页面继续滚动。
            event->setAccepted(bar->value() != previous);
        }
    };
} // namespace

class CategoryBar::Segment final : public QAbstractButton
{
public:
    Segment(const Home::TaxonomyItem &category, bool first, bool last, QWidget *parent) :
        QAbstractButton(parent),
        id(category.id),
        _number(QString::number(category.count)),
        _first(first),
        _last(last)
    {
        setText(category.name);
        setAccessibleName(category.name);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setCheckable(true);
        setAttribute(Qt::WA_Hover);
        connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        connect(&_shape, &UiMotion::valueChanged, this, [this](const QVariant &value) {
            _roundness = value.toReal();
            update();
        });
    }

    const QString id;

    void fit(int rem, int available)
    {
        _scale = qreal(rem) / UiMetrics::Viewport::NormalRem;
        _badgeWidth =
            qMax(M::BadgeHeight, QFontMetrics(badgeFont(), this).horizontalAdvance(_number) + M::BadgePadding);
        const auto label = QFontMetrics(labelFont(true), this).horizontalAdvance(text());
        const int natural = qCeil((M::Leading + label + M::BadgeGap + _badgeWidth + M::Trailing) * _scale);
        setFixedSize(qMin(natural, available), Interaction::target(qRound(M::ButtonHeight * _scale)));
        setToolTip(natural > available ? text() : QString());
    }

    void highlight(bool active, Highlight mode)
    {
        const bool selected = active && mode == Highlight::Filter;
        _soft = active && mode == Highlight::Article;
        if (isChecked() != selected)
        {
            setChecked(selected);
            if (isVisible())
                _shape.play(_roundness, selected ? 1. : 0.);
            else
                _roundness = selected ? 1 : 0;
        }
        update();
    }

protected:
    void nextCheckState() override {} // 分类点击只请求导航，选中态由页面同步。

    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            return click();
        QAbstractButton::keyPressEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        const auto &colors = Palette::instance();
        const auto ink = colors[isChecked() ? ColorRole::OnPrimary
                                : _soft     ? ColorRole::OnPrimaryContainer
                                            : ColorRole::BtnContent];
        const auto fill = colors[isChecked() ? ColorRole::Primary
                                 : _soft     ? ColorRole::PrimaryContainer
                                             : ColorRole::SurfaceContainerHighest];
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        p.scale(_scale, _scale);
        const QRectF box(0, 0, width() / _scale, height() / _scale);
        const qreal outer = box.height() / 2;
        const qreal inner = M::InnerRadius + (outer - M::InnerRadius) * _roundness;
        const auto left = _first ? outer : inner, right = _last ? outer : inner;
        const auto shape = UiShape::corners(box, left, right, right, left);
        p.fillPath(shape, fill);
        if (underMouse() || isDown() || hasFocus())
        {
            auto overlay = ink;
            overlay.setAlphaF(isDown() || hasFocus() ? M::PressedOpacity : M::HoverOpacity);
            p.fillPath(shape, overlay);
        }
        const QRectF badge(box.right() - M::Trailing - _badgeWidth, outer - M::BadgeHeight / 2, _badgeWidth,
                           M::BadgeHeight);
        const QRectF label(M::Leading, 0, badge.left() - M::BadgeGap - M::Leading, box.height());
        p.setFont(labelFont(_soft));
        p.setPen(ink);
        p.drawText(label, Qt::AlignVCenter, p.fontMetrics().elidedText(text(), Qt::ElideRight, qFloor(label.width())));
        p.setPen(Qt::NoPen);
        p.setBrush(colors[isChecked() ? ColorRole::OnPrimary : ColorRole::CardBg]);
        p.drawRoundedRect(badge, M::BadgeRadius, M::BadgeRadius);
        p.setFont(badgeFont());
        p.setPen(colors[isChecked() ? ColorRole::Primary : ColorRole::OnSurfaceVariant]);
        p.drawText(badge, Qt::AlignCenter, _number);
        if (hasFocus())
        {
            constexpr int d = M::FocusInset;
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(colors[isChecked() ? ColorRole::OnPrimary : ColorRole::Primary], M::FocusWidth));
            p.drawPath(UiShape::corners(box.adjusted(d, d, -d, -d), left - d, right - d, right - d, left - d));
        }
    }

private:
    static QFont labelFont(bool soft)
    {
        return UiFont::make(M::FontSize, soft ? QFont::DemiBold : M::LabelWeight);
    }
    static QFont badgeFont()
    {
        return UiFont::make(M::BadgeFont, M::BadgeWeight);
    }
    QString _number;
    bool _first, _last;
    bool _soft = false;
    int _badgeWidth = 0;
    qreal _scale = 1, _roundness = 0;
    UiMotion _shape{this, UiMetrics::Motion::MediumMs, UiMetrics::Motion::Decelerate};
};

CategoryBar::CategoryBar(QWidget *parent) :
    ShironeCard(parent),
    _scroll(new CategoryScroller(this))
{
    setBorderVisible(false);
    setAccessibleName("分类");
    auto *row = new QHBoxLayout(this);
    row->addWidget(_scroll);
    auto *list = new QWidget;
    _items = new QHBoxLayout(list);
    _items->setContentsMargins(0, 0, 0, 0);
    _items->setSizeConstraint(QLayout::SetMinimumSize);
    _items->addStretch();
    _scroll->setWidget(list);
    list->setAutoFillBackground(false);
    _scroll->viewport()->installEventFilter(this);
    list->installEventFilter(this);
    setRootFontSize(UiMetrics::Viewport::NormalRem);
}

void CategoryBar::setRootFontSize(int rem)
{
    if (_rem == rem)
        return;
    _rem = rem;
    const auto px = [rem](int size) { return qRound(qreal(size) * rem / UiMetrics::Viewport::NormalRem); };
    const int inset = px(M::Padding);
    layout()->setContentsMargins(inset, inset, inset, inset);
    _items->setSpacing(px(M::ItemGap));
    _scroll->setFixedHeight(Interaction::target(px(M::ButtonHeight)));
    setFixedHeight(_scroll->height() + 2 * inset);
    sizeSegments();
}

void CategoryBar::setCategories(const QList<Home::TaxonomyItem> &categories)
{
    const auto selected = _active ? _active->id : QString();
    _active = nullptr;
    qDeleteAll(_segments);
    _segments.clear();
    for (const auto &category: categories)
    {
        auto *item =
            new Segment(category, _segments.isEmpty(), _segments.size() + 1 == categories.size(), _scroll->widget());
        _items->insertWidget(_segments.size(), item);
        _segments.append(item);
        item->show();
        connect(item, &QAbstractButton::clicked, this, [this, item] { emit categorySelected(item->id); });
    }
    sizeSegments();
    setSelectedCategory(selected, _highlight);
}

void CategoryBar::setSelectedCategory(const QString &categoryId, Highlight highlight)
{
    _highlight = highlight;
    _active = nullptr;
    for (auto *item: _segments)
    {
        const bool active = !categoryId.isEmpty() && item->id == categoryId;
        item->highlight(active, highlight);
        if (active)
            _active = item;
    }
    revealSelection();
}

void CategoryBar::sizeSegments()
{
    for (auto *item: _segments)
        item->fit(_rem, _scroll->viewport()->width());
    _items->activate();
    revealSelection();
}

void CategoryBar::revealSelection()
{
    if (_active)
        _scroll->ensureWidgetVisible(_active, 0, 0);
}

bool CategoryBar::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Resize)
    {
        if (watched == _scroll->viewport())
            sizeSegments();
        else
            revealSelection();
    }
    return ShironeCard::eventFilter(watched, event);
}
