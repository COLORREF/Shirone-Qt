#include "SidebarCards.h"
#include "Core/SizeManager/Interaction.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QTextLayout>
#include <QVBoxLayout>

namespace M = UiMetrics::Sidebar;
using Icon = SvgIcon::Kind;

namespace
{
    class Accent final : public QWidget
    {
    public:
        explicit Accent(QWidget *parent) :
            QWidget(parent)
        {
            setFixedSize(M::AccentWidth, M::AccentHeight);
        }
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(Palette::instance()[ColorRole::Primary]);
            p.drawRoundedRect(rect(), M::AccentRadius, M::AccentRadius);
        }
    };

    class Link : public QAbstractButton
    {
    public:
        Link(QWidget *parent, const QString &name) :
            QAbstractButton(parent)
        {
            setText(name);
            setAccessibleName(name);
            setCursor(Qt::PointingHandCursor);
            setFocusPolicy(Qt::TabFocus);
            setAttribute(Qt::WA_Hover);
            setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            connect(&colors, &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
        }
        bool hasHeightForWidth() const override
        {
            return true;
        }
        QSize sizeHint() const override
        {
            return {M::WrapWidth, heightForWidth(M::WrapWidth)};
        }

    protected:
        Palette &colors = Palette::instance();
        void keyPressEvent(QKeyEvent *event) override
        {
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
                return click();
            QAbstractButton::keyPressEvent(event);
        }
        void paintState(QPainter &p, int radius, ColorRole ink) const
        {
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            if (underMouse() || isDown() || hasFocus())
            {
                auto overlay = colors[ink];
                overlay.setAlphaF(isDown() ? M::ItemPressed : M::ItemHover);
                p.setBrush(overlay);
                p.drawRoundedRect(rect(), radius, radius);
            }
            if (hasFocus())
            {
                constexpr int inset = M::ItemFocusWidth / 2;
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(colors[ColorRole::Primary], M::ItemFocusWidth));
                p.drawRoundedRect(rect().adjusted(inset, inset, -inset, -inset), radius, radius);
            }
        }
    };

    class FooterLink final : public Link
    {
    public:
        FooterLink(QWidget *parent, const QString &name, bool external) :
            Link(parent, name),
            _icon(external ? Icon::Outward : Icon::Chevron)
        {
            setFont(UiFont::make(M::FooterFont, QFont::Medium));
        }

        int heightForWidth(int width) const override
        {
            const auto bounds =
                fontMetrics().boundingRect(QRect(0, 0, textWidth(width), 0), Qt::TextWrapAnywhere, text());
            return qMax(Interaction::target(M::FooterHeight), bounds.height() + 2 * M::RowPadding);
        }
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            paintState(p, height() / 2, ColorRole::Primary);
            const int w = qMin(textWidth(width()), qCeil(QFontMetricsF(font(), this).horizontalAdvance(text())));
            const int left = (width() - w - M::FooterGap - M::FooterIcon) / 2;
            const auto ink = colors[ColorRole::Primary];
            p.setPen(ink);
            p.drawText(QRect(left, 0, w, height()), Qt::AlignCenter | Qt::TextWrapAnywhere, text());
            SvgIcon::paint(p, _icon,
                           QRect(left + w + M::FooterGap, (height() - M::FooterIcon) / 2, M::FooterIcon, M::FooterIcon),
                           ink);
        }

    private:
        static int textWidth(int width)
        {
            return qMax(1, width - 2 * M::RowInset - M::FooterGap - M::FooterIcon);
        }
        Icon _icon;
    };

    class DirectoryRow final : public Link
    {
    public:
        DirectoryRow(QWidget *parent, const Home::TaxonomyItem &item, Icon icon) :
            Link(parent, item.name),
            _icon(icon),
            _number(QString::number(item.count))
        {
            setFont(UiFont::make(M::ItemFont));
            setAccessibleName(text() + " " + _number);
            _badgeWidth =
                qMax(M::BadgeMinWidth, QFontMetrics(badgeFont(), this).horizontalAdvance(_number) + M::BadgePadding);
        }

        int heightForWidth(int width) const override
        {
            return lines(width).size() > 1 ? M::LineHeight * M::RowLines + 2 * M::RowPadding
                                           : Interaction::target(M::RowHeight);
        }

        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            paintState(p, M::RowRadius, ColorRole::OnSurface);
            const int mid = height() / 2;
            SvgIcon::paint(p, _icon, QRect(M::RowInset, mid - M::RowIcon / 2, M::RowIcon, M::RowIcon),
                           colors[ColorRole::OnSurfaceVariant]);
            const auto label = lines(width());
            p.setPen(colors[ColorRole::OnSurface]);
            int y = mid - int(label.size()) * M::LineHeight / 2;
            for (const auto &line: label)
            {
                p.drawText(QRect(textLeft, y, textWidth(width()), M::LineHeight), Qt::AlignVCenter, line);
                y += M::LineHeight;
            }
            const QRect badge(width() - M::RowInset - _badgeWidth, mid - M::BadgeHeight / 2, _badgeWidth,
                              M::BadgeHeight);
            p.setPen(Qt::NoPen);
            p.setBrush(colors[ColorRole::SecondaryContainer]);
            p.drawRoundedRect(badge, M::BadgeHeight / 2, M::BadgeHeight / 2);
            p.setPen(colors[ColorRole::OnSecondaryContainer]);
            p.setFont(badgeFont());
            p.drawText(badge, Qt::AlignCenter, _number);
        }

    private:
        static constexpr int textLeft = 2 * M::RowInset + M::RowIcon;
        static QFont badgeFont()
        {
            return UiFont::make(M::BadgeFont, QFont::Bold);
        }
        int textWidth(int w) const
        {
            return qMax(1, w - textLeft - 2 * M::RowInset - _badgeWidth);
        }
        QStringList lines(int width) const
        {
            const auto room = textWidth(width);
            QTextLayout layout(text(), font(), this);
            QTextOption option;
            option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            layout.setTextOption(option);
            layout.beginLayout();
            QStringList result;
            for (int i = 0; i < M::RowLines; ++i)
            {
                auto line = layout.createLine();
                if (!line.isValid())
                    break;
                line.setLineWidth(room);
                result.append(i == M::RowLines - 1
                                  ? fontMetrics().elidedText(text().mid(line.textStart()), Qt::ElideRight, room)
                                  : text().mid(line.textStart(), line.textLength()).trimmed());
            }
            layout.endLayout();
            return result;
        }
        Icon _icon;
        QString _number;
        int _badgeWidth;
    };

    QString titleFor(DirectoryCard::Kind kind)
    {
        return kind == DirectoryCard::Kind::Categories ? "分类" : kind == DirectoryCard::Kind::Series ? "系列" : "标签";
    }
} // namespace

SidebarCard::SidebarCard(const QString &title, QWidget *parent) :
    ShironeCard(parent),
    contentLayout(new QVBoxLayout),
    _header(new QWidget(this)),
    _title(new QLabel(_header))
{
    setBorderVisible(false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(M::Padding, M::Padding, M::Padding, M::Padding);
    outer->setSpacing(0);
    auto *row = new QHBoxLayout(_header);
    row->setContentsMargins(0, 0, 0, M::HeaderGap);
    row->setSpacing(M::HeaderGap);
    row->addWidget(new Accent(_header));
    _title->setTextFormat(Qt::PlainText);
    _title->setWordWrap(true);
    _title->setMinimumHeight(M::TitleHeight);
    _title->setFont(UiFont::make(M::TitleFont, M::TitleWeight));
    row->addWidget(_title, 1);
    setTitle(title);
    const auto refresh = [this] {
        auto palette = _title->palette();
        palette.setColor(QPalette::WindowText, Palette::instance()[ColorRole::OnSurface]);
        _title->setPalette(palette);
    };
    connect(&Palette::instance(), &Palette::appColorChange, this, refresh);
    refresh();
    outer->addWidget(_header);
    contentLayout->setSpacing(M::Gap);
    outer->addLayout(contentLayout);
}

void SidebarCard::setTitle(const QString &title)
{
    _title->setText(title);
    setAccessibleName(title);
}

void SidebarCard::setHeaderVisible(bool visible)
{
    _header->setVisible(visible);
}

void SidebarCard::addHeaderAction(QAbstractButton *button)
{
    _header->layout()->addWidget(button);
}

QAbstractButton *SidebarCard::addFooter(const QString &label, bool external)
{
    auto *link = new FooterLink(this, label, external);
    auto *footer = new QVBoxLayout;
    footer->setContentsMargins(0, M::FooterTop, 0, 0);
    footer->addWidget(link);
    static_cast<QVBoxLayout *>(layout())->addLayout(footer);
    return link;
}

void SidebarCard::clearContent()
{
    while (auto *item = contentLayout->takeAt(0))
    {
        delete item->widget();
        delete item;
    }
}

DirectoryCard::DirectoryCard(Kind kind, const QList<Home::TaxonomyItem> &items, int limit, QWidget *parent) :
    SidebarCard(titleFor(kind), parent)
{
    if (items.isEmpty())
    {
        hide();
        return;
    }
    const auto visible = items.mid(0, limit);
    if (kind == Kind::Tags)
    {
        auto *cloud = new TagCloud(visible, TagCloud::Style::Sidebar, UiMetrics::Viewport::NormalRem, this);
        contentLayout->addWidget(cloud);
        connect(cloud, &TagCloud::tagRequested, this, &DirectoryCard::itemActivated);
    }
    else
    {
        const auto icon = kind == Kind::Series ? Icon::Stories : Icon::Folder;
        for (const auto &item: visible)
        {
            auto *row = new DirectoryRow(this, item, icon);
            contentLayout->addWidget(row);
            connect(row, &QAbstractButton::clicked, this, [this, id = item.id] { emit itemActivated(id); });
        }
    }
    if (items.size() > limit)
        connect(addFooter(tr("查看全部%1").arg(titleFor(kind))), &QAbstractButton::clicked, this,
                &DirectoryCard::viewAllRequested);
}
