#include "Core/UiFont.h"
#include "SiteStatsCard.h"
#include "Core/Paltette/Palette.h"
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

namespace
{
    class StatsRow : public QWidget
    {
    public:
        StatsRow(const SiteStatsItem &item, QWidget *parent) :
            QWidget(parent),
            _item(item)
        {
            setFixedHeight(32);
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
            painter.drawRoundedRect(QRectF(0, 0, 32, 32), 8, 8);
            SvgIcon::paint(painter, _item.icon, QRectF(6, 6, 20, 20), colors[ColorRole::BtnContent]);
            QFont font = UiFont::make(14, QFont::Medium);
            painter.setFont(font);
            painter.setPen(colors[ColorRole::OnSurfaceVariant]);
            const int labelWidth = QFontMetrics(font, this).horizontalAdvance(_item.label);
            painter.drawText(QRect(40, 0, labelWidth, 32), Qt::AlignVCenter, _item.label);
            font.setWeight(QFont::DemiBold);
            painter.setFont(font);
            const int valueWidth = QFontMetrics(font, this).horizontalAdvance(_item.value);
            painter.setPen(colors[ColorRole::OnSurface]);
            painter.drawText(QRect(width() - valueWidth, 0, valueWidth, 32), Qt::AlignVCenter, _item.value);
            painter.setPen(QPen(colors[ColorRole::OutlineVariant], 2, Qt::DotLine));
            const int lineStart = 40 + labelWidth + 8;
            const int lineEnd = width() - valueWidth - 8;
            if (lineEnd > lineStart)
                painter.drawLine(lineStart, 24, lineEnd, 24);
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
    contentLayout->setSpacing(8);
    for (const auto &item: _items)
        contentLayout->addWidget(new StatsRow(item, this));
    updateGeometry();
}
