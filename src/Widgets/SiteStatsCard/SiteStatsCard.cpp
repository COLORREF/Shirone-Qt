#include "Core/Defs.h"
#include "Core/UiFont.h"
#include "SiteStatsCard.h"
#include "Core/Paltette/Palette.h"
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

namespace Metrics = UiMetrics::Stats;

namespace
{
    class StatsRow : public QWidget
    {
    public:
        StatsRow(const SiteStatsItem &item, QWidget *parent) :
            QWidget(parent),
            _item(item)
        {
            setFixedHeight(Metrics::RowHeight +
                           (item.groupStart ? Metrics::GroupBefore + Metrics::GroupAfter + Metrics::Divider : 0));
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
            setAccessibleName(item.label + " " + item.value);
        }

    protected:
        void paintEvent(QPaintEvent *) override
        {
            const auto &colors = Palette::instance();
            QPainter painter(this);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            if (_item.groupStart)
            {
                painter.fillRect(0, Metrics::GroupBefore, width(), Metrics::Divider, colors[ColorRole::OutlineVariant]);
                painter.translate(0, height() - Metrics::RowHeight);
            }
            painter.setPen(Qt::NoPen);
            painter.setBrush(colors[ColorRole::SurfaceContainerLow]);
            painter.drawRoundedRect(QRectF(0, 0, Metrics::RowHeight, Metrics::RowHeight), Metrics::IconRadius,
                                    Metrics::IconRadius);
            SvgIcon::paint(painter, _item.icon,
                           QRectF(Metrics::IconInset, Metrics::IconInset, Metrics::IconSize, Metrics::IconSize),
                           colors[ColorRole::OnSurfaceVariant]);
            QFont font = UiFont::make(Metrics::FontSize, Metrics::LabelWeight);
            painter.setFont(font);
            painter.setPen(colors[ColorRole::OnSurfaceVariant]);
            const int labelWidth = QFontMetrics(font, this).horizontalAdvance(_item.label);
            painter.drawText(QRect(Metrics::LabelLeft, 0, labelWidth, Metrics::RowHeight), Qt::AlignVCenter,
                             _item.label);
            font.setWeight(Metrics::ValueWeight);
            painter.setFont(font);
            const int valueWidth = QFontMetrics(font, this).horizontalAdvance(_item.value);
            painter.setPen(colors[ColorRole::OnSurface]);
            painter.drawText(QRect(width() - valueWidth, 0, valueWidth, Metrics::RowHeight), Qt::AlignVCenter,
                             _item.value);
        }

    private:
        SiteStatsItem _item;
    };
} // namespace

SiteStatsCard::SiteStatsCard(const QList<SiteStatsItem> &items, QWidget *parent) :
    SidebarCard(QStringLiteral("站点统计"), parent),
    _items(items)
{
    rebuild();
}

void SiteStatsCard::setItems(const QList<SiteStatsItem> &items)
{
    if (_items == items)
        return;
    _items = items;
    rebuild();
}

void SiteStatsCard::rebuild()
{
    clearContent();
    contentLayout->setSpacing(Metrics::Gap);
    for (auto item: _items)
    {
        item.groupStart &= contentLayout->count() > 0;
        contentLayout->addWidget(new StatsRow(item, this));
    }
    updateGeometry();
}
