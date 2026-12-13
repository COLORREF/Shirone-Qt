#include "Core/UiFont.h"
#include "SidebarCards.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Core/Paltette/Palette.h"
#include "Core/SizeManager/UiMetrics.h"
#include <QAbstractButton>
#include <QPainter>
#include <QVBoxLayout>
#include <QResizeEvent>
#include <functional>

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
            const QFont textFont = UiFont::make(14, QFont::Medium);
            setFont(textFont);
            setFixedHeight(count < 0 ? 32 : 40);
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }

        [[nodiscard]] QSize sizeHint() const override
        {
            return {fontMetrics().horizontalAdvance(text()) + 24, height()};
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
            const int radius = chip ? 16 : 12;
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
                overlay.setAlphaF(isDown() || hasFocus() ? 0.12 : 0.08);
                painter.setBrush(overlay);
                painter.drawRoundedRect(rect(), radius, radius);
            }
            QRect textRect = rect().adjusted(chip ? 12 : 8, 0, -8, 0);
            if (!chip)
            {
                QFont badgeFont = font();
                badgeFont.setPixelSize(12);
                badgeFont.setBold(true);
                painter.setFont(badgeFont);
                const QString number = QString::number(_count);
                const int badgeWidth = qMax(32, QFontMetrics(badgeFont).horizontalAdvance(number) + 16);
                const QRect badge(width() - 8 - badgeWidth, 6, badgeWidth, 28);
                painter.setBrush(colors[ColorRole::SecondaryContainer]);
                painter.drawRoundedRect(badge, 8, 8);
                painter.setPen(colors[ColorRole::OnSecondaryContainer]);
                painter.drawText(badge, Qt::AlignCenter, number);
                textRect.setRight(badge.left() - 16);
            }
            painter.setFont(font());
            painter.setPen(colors[chip ? ColorRole::BtnContent : ColorRole::OnSurface]);
            painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                             fontMetrics().elidedText(text(), Qt::ElideRight, textRect.width()));
            if (hasFocus())
            {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(colors[ColorRole::Primary], 2));
                painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), radius, radius);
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
            setFont(UiFont::make(14, QFont::DemiBold));
            setFixedHeight(40);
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
                overlay.setAlphaF(isDown() || hasFocus() ? 0.12 : 0.08);
                painter.setBrush(overlay);
                painter.drawRoundedRect(rect(), 12, 12);
            }
            painter.setFont(font());
            painter.setPen(primary);
            const int textWidth = fontMetrics().horizontalAdvance(text());
            const int left = (width() - textWidth - 22) / 2;
            painter.drawText(QRect(left, 0, textWidth, 40), Qt::AlignVCenter, text());
            SvgIcon::paint(painter, SvgIcon::Kind::Chevron, QRectF(left + textWidth + 4, 11, 18, 18), primary);
            if (hasFocus())
            {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(primary, 2));
                painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 12, 12);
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
            setFont(UiFont::make(12, QFont::Medium));
            setFixedHeight(32);
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }

        [[nodiscard]] const QString &id() const
        {
            return _id;
        }
        [[nodiscard]] QSize sizeHint() const override
        {
            return {fontMetrics().horizontalAdvance(text()) + 24, height()};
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
            painter.drawRoundedRect(rect(), 16, 16);
            if (underMouse() || isDown() || hasFocus())
            {
                QColor overlay = colors[ColorRole::OnSurfaceVariant];
                overlay.setAlphaF(isDown() || hasFocus() ? 0.12 : 0.08);
                painter.setBrush(overlay);
                painter.drawRoundedRect(rect(), 16, 16);
            }
            const QRect textRect = rect().adjusted(12, 0, -8, 0);
            painter.setFont(font());
            painter.setPen(colors[ColorRole::BtnContent]);
            painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                             fontMetrics().elidedText(text(), Qt::ElideRight, textRect.width()));
            if (hasFocus())
            {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(colors[ColorRole::Primary], 2));
                painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 16, 16);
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
            return {248, heightForWidth(248)};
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
                    y += 40;
                }
                if (apply)
                    chip->setGeometry(x, y, itemWidth, 32);
                x += itemWidth + 8;
            }
            return _chips.isEmpty() ? 0 : y + 32;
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
    setCornerRadius(UiMetrics::CardRadius);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    contentLayout->setContentsMargins(16, 48, 16, 16);
    contentLayout->setSpacing(2);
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
    painter.drawRoundedRect(QRectF(16, 20, 4, 16), 2, 2);
    const QFont titleFont = UiFont::make(16, QFont::DemiBold);
    painter.setFont(titleFont);
    painter.setPen(Palette::instance()[ColorRole::OnSurface]);
    painter.drawText(QRect(28, 16, width() - 44, 24), Qt::AlignVCenter, _title);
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
    contentLayout->setSpacing(8);
    rebuild();
}

void CategoriesCard::setItems(const QList<CategoryItem> &items)
{
    if (_items == items)
        return;
    _items = items;
    rebuild();
}

void CategoriesCard::rebuild()
{
    clearLayout(contentLayout);
    contentLayout->setSpacing(8);
    // sidebarConfig 默认分类上限5项、标签上限6项。
    if (!_items.isEmpty())
    {
        auto *list = new QWidget(this);
        auto *rows = new QVBoxLayout(list);
        rows->setContentsMargins(0, 0, 0, 0);
        rows->setSpacing(2);
        const auto visible = qMin(5, _items.size());
        for (int index = 0; index < visible; ++index)
        {
            const CategoryItem item = _items.at(index);
            auto *button = new SidebarButton(item.name, item.count, list);
            connect(button, &QAbstractButton::clicked, this, [this, id = item.id] { emit itemActivated(id); });
            rows->addWidget(button);
        }
        contentLayout->addWidget(list);
    }
    if (_items.size() > 5)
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
    contentLayout->setSpacing(8);
    rebuild();
}

void TagsCard::setTags(const QList<TagItem> &tags)
{
    if (_tags == tags)
        return;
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
    contentLayout->setSpacing(8);
    if (!_tags.isEmpty())
    {
        auto *wrap = new TagWrap(_tags.sliced(0, qMin(6, _tags.size())), this);
        wrap->tagActivated = [this](const QString &tagId) { emit tagActivated(tagId); };
        contentLayout->addWidget(wrap);
    }
    if (_tags.size() > 6)
    {
        auto *footer = new SidebarIndexButton(QStringLiteral("查看全部标签"), this);
        connect(footer, &QAbstractButton::clicked, this, &TagsCard::viewAllRequested);
        contentLayout->addWidget(footer);
    }
    updateGeometry();
}
