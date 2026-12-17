#include "Core/Defs.h"
#include "Core/UiFont.h"
#include "SidebarCards.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Core/Paltette/Palette.h"
#include <QAbstractButton>
#include <QPainter>
#include <QVBoxLayout>
#include <QResizeEvent>
#include <functional>

namespace Metrics = UiMetrics::Sidebar;

namespace
{
    // 内容整体重建：先摘除布局项，再销毁旧控件，避免重复行残留。
    void clearLayout(QVBoxLayout *layout)
    {
        while (const QLayoutItem *item = layout->takeAt(0))
        {
            if (QWidget *widget = item->widget())
            {
                widget->hide();
                widget->deleteLater();
            }
            delete item;
        }
    }

    // 对齐 CategoryList 的文本按钮与 TagList 的 tonal chip。
    class SidebarButton : public QAbstractButton
    {
    public:
        SidebarButton(const QString &label, int count, QWidget *parent) :
            QAbstractButton(parent),
            _count(count)
        {
            setText(label);
            setAccessibleName(label);
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
            const QFont textFont = UiFont::make(Metrics::ItemFont, Metrics::ItemWeight);
            setFont(textFont);
            setFixedHeight(count < 0 ? Metrics::ChipHeight : Metrics::RowHeight);
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }

        [[nodiscard]] QSize sizeHint() const override
        {
            return {fontMetrics().horizontalAdvance(text()) + Metrics::ChipPadding, height()};
        }

    protected:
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
            QPainter painter(this);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            painter.setPen(Qt::NoPen);
            const bool chip = _count < 0;
            const int radius = chip ? Metrics::ChipRadius : Metrics::RowRadius;
            if (chip)
            {
                const auto role = isDown()       ? ColorRole::BtnRegularBgActive
                                  : underMouse() ? ColorRole::BtnRegularBgHover
                                                 : ColorRole::BtnRegularBg;
                painter.setBrush(colors[role]);
                painter.drawRoundedRect(rect(), radius, radius);
            }
            if (underMouse() || isDown() || hasFocus())
            {
                QColor overlay = colors[chip ? ColorRole::OnSurfaceVariant : ColorRole::Primary];
                overlay.setAlphaF(isDown() || hasFocus() ? Metrics::ItemPressed : Metrics::ItemHover);
                painter.setBrush(overlay);
                painter.drawRoundedRect(rect(), radius, radius);
            }
            QRect textRect = rect().adjusted(chip ? Metrics::ChipInset : Metrics::RowInset, 0, -Metrics::RowInset, 0);
            if (!chip)
            {
                QFont badgeFont = font();
                badgeFont.setPixelSize(Metrics::BadgeFont);
                badgeFont.setWeight(Metrics::BadgeWeight);
                painter.setFont(badgeFont);
                const QString number = QString::number(_count);
                const int badgeWidth = qMax(Metrics::BadgeMinWidth,
                                            QFontMetrics(badgeFont).horizontalAdvance(number) + Metrics::BadgePadding);
                const QRect badge(width() - Metrics::RowInset - badgeWidth, Metrics::BadgeTop, badgeWidth,
                                  Metrics::BadgeHeight);
                painter.setBrush(colors[ColorRole::SecondaryContainer]);
                painter.drawRoundedRect(badge, Metrics::BadgeRadius, Metrics::BadgeRadius);
                painter.setPen(colors[ColorRole::OnSecondaryContainer]);
                painter.drawText(badge, Qt::AlignCenter, number);
                textRect.setRight(badge.left() - Metrics::BadgeGap);
            }
            painter.setFont(font());
            painter.setPen(colors[chip ? ColorRole::BtnContent : ColorRole::OnSurface]);
            painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                             fontMetrics().elidedText(text(), Qt::ElideRight, textRect.width()));
            if (hasFocus())
            {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(colors[ColorRole::Primary], Metrics::ItemFocusWidth));
                const int inset = Metrics::ItemFocusWidth / 2;
                painter.drawRoundedRect(rect().adjusted(inset, inset, -inset, -inset), radius, radius);
            }
        }

    private:
        int _count; // -1 表示无计数徽标的标签。
    };

    // 侧栏索引入口只有按钮状态，不连接导航。
    class SidebarIndexButton : public QAbstractButton
    {
    public:
        SidebarIndexButton(const QString &label, QWidget *parent) :
            QAbstractButton(parent)
        {
            setText(label);
            setAccessibleName(label);
            setObjectName("sidebarIndexButton");
            setFont(UiFont::make(Metrics::FooterFont, Metrics::FooterWeight));
            setFixedHeight(Metrics::FooterHeight);
            setFocusPolicy(Qt::StrongFocus);
            setCursor(Qt::PointingHandCursor);
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }

    protected:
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
            QPainter painter(this);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            const QColor primary = Palette::instance()[ColorRole::Primary];
            painter.setPen(Qt::NoPen);
            if (underMouse() || isDown() || hasFocus())
            {
                QColor overlay = primary;
                overlay.setAlphaF(isDown() || hasFocus() ? Metrics::FooterPressed : Metrics::FooterHover);
                painter.setBrush(overlay);
                painter.drawRoundedRect(rect(), Metrics::FooterRadius, Metrics::FooterRadius);
            }
            painter.setFont(font());
            painter.setPen(primary);
            const int textWidth = fontMetrics().horizontalAdvance(text());
            const int left = (width() - textWidth - Metrics::FooterIconSpace) / 2;
            painter.drawText(QRect(left, 0, textWidth, Metrics::FooterHeight), Qt::AlignVCenter, text());
            SvgIcon::paint(painter, SvgIcon::Kind::Chevron,
                           QRectF(left + textWidth + Metrics::FooterGap, Metrics::FooterIconTop, Metrics::FooterIcon,
                                  Metrics::FooterIcon),
                           primary);
            if (hasFocus())
            {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(primary, Metrics::FooterFocusWidth));
                const int inset = Metrics::FooterFocusWidth / 2;
                painter.drawRoundedRect(rect().adjusted(inset, inset, -inset, -inset), Metrics::FooterRadius,
                                        Metrics::FooterRadius);
            }
        }
    };

    // 标签 chip 直接持有后端稳定 ID，点击上报时不再按展示名反查。
    class TagChip : public QAbstractButton
    {
    public:
        TagChip(const TagItem &item, QWidget *parent) :
            QAbstractButton(parent),
            _id(item.id)
        {
            setText(item.name);
            setAccessibleName(item.name);
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::StrongFocus);
            setFont(UiFont::make(Metrics::TagFont, Metrics::TagWeight));
            setFixedHeight(Metrics::TagHeight);
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }

        [[nodiscard]] const QString &id() const
        {
            return _id;
        }
        [[nodiscard]] QSize sizeHint() const override
        {
            return {fontMetrics().horizontalAdvance(text()) + Metrics::TagPadding, height()};
        }

    protected:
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
            QPainter painter(this);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            painter.setPen(Qt::NoPen);
            const auto role = isDown()       ? ColorRole::BtnRegularBgActive
                              : underMouse() ? ColorRole::BtnRegularBgHover
                                             : ColorRole::BtnRegularBg;
            painter.setBrush(colors[role]);
            painter.drawRoundedRect(rect(), Metrics::TagRadius, Metrics::TagRadius);
            if (underMouse() || isDown() || hasFocus())
            {
                QColor overlay = colors[ColorRole::OnSurfaceVariant];
                overlay.setAlphaF(isDown() || hasFocus() ? Metrics::TagPressed : Metrics::TagHover);
                painter.setBrush(overlay);
                painter.drawRoundedRect(rect(), Metrics::TagRadius, Metrics::TagRadius);
            }
            const QRect textRect = rect().adjusted(Metrics::TagLeft, 0, -Metrics::TagRight, 0);
            painter.setFont(font());
            painter.setPen(colors[ColorRole::BtnContent]);
            painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                             fontMetrics().elidedText(text(), Qt::ElideRight, textRect.width()));
            if (hasFocus())
            {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(colors[ColorRole::Primary], Metrics::TagFocusWidth));
                const int inset = Metrics::TagFocusWidth / 2;
                painter.drawRoundedRect(rect().adjusted(inset, inset, -inset, -inset), Metrics::TagRadius,
                                        Metrics::TagRadius);
            }
        }

    private:
        QString _id;
    };

    class TagWrap : public QWidget
    {
    public:
        TagWrap(const QList<TagItem> &tags, QWidget *parent) :
            QWidget(parent)
        {
            for (const auto &tag: tags)
            {
                auto *chip = new TagChip(tag, this);
                connect(chip, &QAbstractButton::clicked, this, [this, chip] {
                    if (tagActivated)
                        tagActivated(chip->id());
                });
                _chips.append(chip);
            }
            QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            policy.setHeightForWidth(true);
            setSizePolicy(policy);
        }

        // 点击由 TagsCard 转发为 tagActivated(id)。
        std::function<void(const QString &)> tagActivated;
        [[nodiscard]] int heightForWidth(int width) const override
        {
            return arrange(width, false);
        }
        [[nodiscard]] QSize sizeHint() const override
        {
            return {Metrics::WrapWidth, heightForWidth(Metrics::WrapWidth)};
        }

    protected:
        void resizeEvent(QResizeEvent *event) override
        {
            QWidget::resizeEvent(event);
            const int contentHeight = arrange(event->size().width(), true);
            setFixedHeight(contentHeight);
            updateGeometry();
        }

    private:
        [[nodiscard]] int arrange(int width, bool apply) const
        {
            int x = 0;
            int y = 0;
            for (auto *chip: _chips)
            {
                const int itemWidth = qMin(width, chip->sizeHint().width());
                if (x > 0 && x + itemWidth > width)
                {
                    x = 0;
                    y += Metrics::TagRowAdvance;
                }
                if (apply)
                    chip->setGeometry(x, y, itemWidth, Metrics::TagHeight);
                x += itemWidth + Metrics::TagGap;
            }
            return _chips.isEmpty() ? 0 : y + Metrics::TagHeight;
        }

        QList<TagChip *> _chips;
    };
} // namespace

SidebarCard::SidebarCard(const QString &title, QWidget *parent) :
    ShironeCard(parent),
    contentLayout(new QVBoxLayout(this)),
    _title(title)
{
    setBorderVisible(false);
    setCornerRadius(Metrics::Radius);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    contentLayout->setContentsMargins(Metrics::Padding, Metrics::HeaderHeight, Metrics::Padding, Metrics::Padding);
    contentLayout->setSpacing(Metrics::Gap);
}

void SidebarCard::setTitle(const QString &title)
{
    if (_title == title)
        return;
    _title = title;
    update();
}

void SidebarCard::paintEvent(QPaintEvent *event)
{
    ShironeCard::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Palette::instance()[ColorRole::Primary]);
    painter.drawRoundedRect(QRectF(Metrics::Padding, Metrics::AccentTop, Metrics::AccentWidth, Metrics::AccentHeight),
                            Metrics::AccentRadius, Metrics::AccentRadius);
    const QFont titleFont = UiFont::make(Metrics::TitleFont, Metrics::TitleWeight);
    painter.setFont(titleFont);
    painter.setPen(Palette::instance()[ColorRole::OnSurface]);
    painter.drawText(QRect(Metrics::TitleLeft, Metrics::TitleTop, width() - Metrics::TitleInsets, Metrics::TitleHeight),
                     Qt::AlignVCenter, _title);
}

void SidebarCard::clearContent()
{
    clearLayout(contentLayout);
}

CategoriesCard::CategoriesCard(const QList<CategoryItem> &items, QWidget *parent) :
    CategoriesCard(QStringLiteral("分类"), items, QStringLiteral("查看全部分类"), parent)
{}

CategoriesCard::CategoriesCard(const QString &title, const QList<CategoryItem> &items, const QString &footerText,
                               QWidget *parent) :
    SidebarCard(title, parent),
    _footerText(footerText),
    _items(items)
{
    contentLayout->setSpacing(Metrics::CategoryGap);
    rebuild();
}

void CategoriesCard::setItems(const QList<CategoryItem> &items, int limit)
{
    if (_items == items && _limit == limit)
        return;
    _limit = limit;
    _items = items;
    rebuild();
}

void CategoriesCard::rebuild()
{
    clearLayout(contentLayout);
    contentLayout->setSpacing(Metrics::CategoryGap);
    if (!_items.isEmpty())
    {
        auto *list = new QWidget(this);
        auto *rows = new QVBoxLayout(list);
        rows->setContentsMargins(0, 0, 0, 0);
        rows->setSpacing(Metrics::CategoryRowGap);
        const auto visible = qMin(_limit, _items.size());
        for (int index = 0; index < visible; ++index)
        {
            const CategoryItem item = _items.at(index);
            auto *button = new SidebarButton(item.name, item.count, list);
            connect(button, &QAbstractButton::clicked, this, [this, id = item.id] { emit itemActivated(id); });
            rows->addWidget(button);
        }
        contentLayout->addWidget(list);
    }
    if (_items.size() > _limit)
    {
        auto *footer = new SidebarIndexButton(_footerText, this);
        connect(footer, &QAbstractButton::clicked, this, &CategoriesCard::viewAllRequested);
        contentLayout->addWidget(footer);
    }
    setVisible(!_hideWhenEmpty || !_items.isEmpty());
    updateGeometry();
}

bool TagItem::operator==(const TagItem &other) const
{
    return id == other.id && name == other.name;
}

TagsCard::TagsCard(const QList<TagItem> &tags, QWidget *parent) :
    SidebarCard(QStringLiteral("标签"), parent),
    _tags(tags)
{
    contentLayout->setSpacing(Metrics::TagsGap);
    rebuild();
}

void TagsCard::setTags(const QList<TagItem> &tags, int limit)
{
    if (_tags == tags && _limit == limit)
        return;
    _limit = limit;
    _tags = tags;
    rebuild();
}

QList<TagItem> TagsCard::tags() const
{
    return _tags;
}

void TagsCard::rebuild()
{
    clearLayout(contentLayout);
    contentLayout->setSpacing(Metrics::TagsGap);
    if (!_tags.isEmpty())
    {
        auto *wrap = new TagWrap(_tags.sliced(0, qMin(_limit, _tags.size())), this);
        wrap->tagActivated = [this](const QString &tagId) { emit tagActivated(tagId); };
        contentLayout->addWidget(wrap);
    }
    if (_tags.size() > _limit)
    {
        auto *footer = new SidebarIndexButton(QStringLiteral("查看全部标签"), this);
        connect(footer, &QAbstractButton::clicked, this, &TagsCard::viewAllRequested);
        contentLayout->addWidget(footer);
    }
    updateGeometry();
}
