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
            setFixedHeight(Metrics::RowHeight);
            connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
            setAccessibleName(item.label + " " + item.value);
        }

    protected:
        void paintEvent(QPaintEvent *) override
        {
            const auto &colors = Palette::instance();
            QPainter painter(this);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(colors[ColorRole::BtnRegularBg]);
            painter.drawRoundedRect(QRectF(0, 0, Metrics::RowHeight, Metrics::RowHeight), Metrics::IconRadius,
                                    Metrics::IconRadius);
            SvgIcon::paint(painter, _item.icon,
                           QRectF(Metrics::IconInset, Metrics::IconInset, Metrics::IconSize, Metrics::IconSize),
                           colors[ColorRole::BtnContent]);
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
            painter.setPen(QPen(colors[ColorRole::OutlineVariant], Metrics::RuleWidth, Qt::DotLine));
            const int lineStart = Metrics::LabelLeft + labelWidth + Metrics::RuleGap;
            const int lineEnd = width() - valueWidth - Metrics::RuleGap;
            if (lineEnd > lineStart)
                painter.drawLine(lineStart, Metrics::RuleY, lineEnd, Metrics::RuleY);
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
    for (const auto &item: _items)
        contentLayout->addWidget(new StatsRow(item, this));
    updateGeometry();
}
