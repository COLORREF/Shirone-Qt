#include "Core/Defs.h"
#include "CategoryBar.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QAbstractButton>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QFocusEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QWheelEvent>

namespace Metrics = UiMetrics::Category;

namespace
{
    class CategoryPill : public QAbstractButton
    {
    public:
        CategoryPill(const QString &label, int count, bool home, QWidget *parent) :
            QAbstractButton(parent),
            _count(count),
            _home(home)
        {
            setText(label);
            setAccessibleName(label);
            setFont(UiFont::make(Metrics::FontSize, Metrics::LabelWeight));
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
            setCheckable(true);
            setFixedHeight(Metrics::ButtonHeight);
            setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }

        [[nodiscard]] QSize sizeHint() const override
        {
            if (_home)
                return {Metrics::HomeWidth, Metrics::ButtonHeight};
            const int badgeWidth = _count < 0
                                       ? 0
                                       : QFontMetrics(UiFont::make(Metrics::BadgeFont, Metrics::BadgeWeight), this)
                                                 .horizontalAdvance(QString::number(_count)) +
                                             Metrics::BadgePadding;
            return {fontMetrics().horizontalAdvance(text()) + Metrics::TextPadding +
                        (_count < 0 ? 0 : badgeWidth + Metrics::BadgeGap),
                    Metrics::ButtonHeight};
        }

    protected:
        void focusInEvent(QFocusEvent *event) override
        {
            _showFocus = event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason ||
                         event->reason() == Qt::ShortcutFocusReason;
            QAbstractButton::focusInEvent(event);
            update();
        }

        void focusOutEvent(QFocusEvent *event) override
        {
            _showFocus = false;
            QAbstractButton::focusOutEvent(event);
            update();
        }

        void changeEvent(QEvent *event) override
        {
            QAbstractButton::changeEvent(event);
            if (event->type() == QEvent::FontChange || event->type() == QEvent::ApplicationFontChange)
                updateGeometry();
        }

        void enterEvent(QEnterEvent *event) override
        {
            QAbstractButton::enterEvent(event);
            update();
        }

        void leaveEvent(QEvent *event) override
        {
            QAbstractButton::leaveEvent(event);
            update();
        }

        void paintEvent(QPaintEvent *) override
        {
            const auto &colors = Palette::instance();
            const QColor foreground = colors[isChecked() ? ColorRole::OnPrimary : ColorRole::BtnContent];
            ColorRole background = isDown()       ? ColorRole::BtnRegularBgActive
                                   : underMouse() ? ColorRole::BtnRegularBgHover
                                                  : ColorRole::BtnRegularBg;
            if (isChecked())
                background = ColorRole::Primary;
            QPainter painter(this);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(colors[background]);
            painter.drawRoundedRect(rect(), Metrics::Radius, Metrics::Radius);
            if (underMouse() || isDown() || _showFocus)
            {
                QColor overlay = foreground;
                overlay.setAlphaF(isDown() || _showFocus ? Metrics::PressedOpacity : Metrics::HoverOpacity);
                painter.setBrush(overlay);
                painter.drawRoundedRect(rect(), Metrics::Radius, Metrics::Radius);
            }
            if (_home)
            {
                SvgIcon::paint(painter, SvgIcon::Kind::Home,
                               QRectF(Metrics::HomeLeft, Metrics::HomeTop, Metrics::HomeIcon, Metrics::HomeIcon),
                               foreground);
            }
            else
            {
                painter.setFont(font());
                painter.setPen(foreground);
                painter.drawText(rect().adjusted(Metrics::Inset, 0, -Metrics::Inset, 0), Qt::AlignVCenter, text());
                if (_count >= 0)
                {
                    const QString number = QString::number(_count);
                    painter.setFont(UiFont::make(Metrics::BadgeFont, Metrics::BadgeWeight));
                    const int badgeWidth = painter.fontMetrics().horizontalAdvance(number) + Metrics::BadgePadding;
                    const QRectF badge(width() - Metrics::Inset - badgeWidth, Metrics::BadgeTop, badgeWidth,
                                       Metrics::BadgeHeight);
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(colors[isChecked() ? ColorRole::OnPrimary : ColorRole::BtnRegularBgActive]);
                    painter.drawRoundedRect(badge, Metrics::BadgeRadius, Metrics::BadgeRadius);
                    painter.setPen(colors[isChecked() ? ColorRole::Primary : ColorRole::BtnContent]);
                    painter.drawText(badge, Qt::AlignCenter, number);
                }
            }
            if (_showFocus)
            {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(colors[ColorRole::Primary], Metrics::FocusWidth));
                const int inset = Metrics::FocusWidth / 2;
                painter.drawRoundedRect(rect().adjusted(inset, inset, -inset, -inset), Metrics::Radius,
                                        Metrics::Radius);
            }
        }

    private:
        bool _showFocus = false;
        int _count;
        bool _home;
    };

    class CategoryScroller : public QScrollArea
    {
    public:
        explicit CategoryScroller(QWidget *parent) :
            QScrollArea(parent)
        {
            setFrameShape(QFrame::NoFrame);
            setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            setWidgetResizable(true);
            setMinimumWidth(0);
            setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            setFixedHeight(Metrics::ButtonHeight);
            setAutoFillBackground(false);
            viewport()->setAutoFillBackground(false);
        }

    protected:
        void wheelEvent(QWheelEvent *event) override
        {
            auto *bar = horizontalScrollBar();
            const int delta = event->pixelDelta().isNull()
                                  ? (event->angleDelta().x() ? event->angleDelta().x() : event->angleDelta().y()) /
                                        Metrics::WheelDivisor
                                  : (event->pixelDelta().x() ? event->pixelDelta().x() : event->pixelDelta().y());
            const int previous = bar->value();
            bar->setValue(previous - delta);
            if (bar->value() != previous)
                event->accept();
            else
                event->ignore();
        }
    };
} // namespace

CategoryBar::CategoryBar(QWidget *parent) :
    ShironeCard(parent)
{
    setBorderVisible(false);
    setFixedHeight(Metrics::Height);
    setMinimumWidth(0);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(Metrics::Padding, Metrics::Padding, Metrics::Padding, Metrics::Padding);
    row->setSpacing(Metrics::Gap);
    _group = new QButtonGroup(this);
    auto *home = new CategoryPill(QStringLiteral("首页"), -1, true, this);
    auto *archive = new CategoryPill(QStringLiteral("归档"), -1, false, this);
    _homeButton = home;
    _archiveButton = archive;
    _group->addButton(home);
    _group->addButton(archive);
    home->setChecked(true);
    connect(home, &QAbstractButton::clicked, this, [this] {
        _selectedId.clear();
        emit homeRequested();
    });
    connect(archive, &QAbstractButton::clicked, this, [this] { emit archiveRequested(); });
    row->addWidget(home);
    row->addWidget(archive);
    auto *scroller = new CategoryScroller(this);
    _list = new QWidget(scroller);
    _itemsLayout = new QHBoxLayout(_list);
    _itemsLayout->setContentsMargins(0, 0, 0, 0);
    _itemsLayout->setSpacing(Metrics::ItemGap);
    _itemsLayout->setSizeConstraint(QLayout::SetMinimumSize);
    _itemsLayout->addStretch();
    scroller->setWidget(_list);
    _list->setAutoFillBackground(false);
    row->addWidget(scroller, 1);
}

void CategoryBar::setCategories(const QList<CategoryItem> &categories)
{
    clearCategoryPills();
    // 末尾保留 stretch，分类项插在它前面
    for (const auto &category: categories)
    {
        auto *pill = new CategoryPill(category.name, category.count, false, _list);
        pill->setProperty("categoryId", category.id);
        _group->addButton(pill);
        _itemsLayout->insertWidget(_itemsLayout->count() - 1, pill);
        _categoryPills.append(pill);
        const QString categoryId = category.id;
        connect(pill, &QAbstractButton::clicked, this, [this, categoryId] {
            _selectedId = categoryId;
            emit categorySelected(categoryId);
        });
    }
    setSelectedCategory(_selectedId);
}

void CategoryBar::setArchiveSelected()
{
    _selectedId.clear();
    _archiveButton->setChecked(true);
}

void CategoryBar::setSelectedCategory(const QString &categoryId)
{
    _selectedId = categoryId;
    if (!categoryId.isEmpty())
    {
        for (auto *pill: _categoryPills)
        {
            if (pill->property("categoryId").toString() == categoryId)
            {
                pill->setChecked(true);
                return;
            }
        }
        // 分类已不存在：回落到首页/全部
        _selectedId.clear();
    }
    _homeButton->setChecked(true);
}

void CategoryBar::clearCategoryPills()
{
    for (auto *pill: _categoryPills)
    {
        _group->removeButton(pill);
        _itemsLayout->removeWidget(pill);
        pill->hide();
        pill->deleteLater();
    }
    _categoryPills.clear();
}
