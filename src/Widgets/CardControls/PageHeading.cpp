#include "PageHeading.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QPainter>
#include <QResizeEvent>

namespace M = UiMetrics::Archive;

PageHeading::PageHeading(QWidget *parent, int rem, UiMetrics::IconKind icon, const QString &title,
                         const QString &summary) :
    QWidget(parent),
    _scale(qreal(rem) / UiMetrics::Viewport::NormalRem),
    _icon(icon),
    _title(title, UiFont::make(px(M::PageTitle), QFont::Bold), this),
    _summary(summary, UiFont::make(px(M::Body)), this)
{
    setAccessibleName(title + " " + summary);
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    _title.setTextOption(option);
    _summary.setTextOption(option);
    setFixedHeight(px(M::PageTitleHeight) + (summary.isEmpty() ? 0 : px(M::SubtitleGap + M::SubtitleHeight)));
    connect(&Palette::instance(), &Palette::appColorChange, this, QOverload<>::of(&QWidget::update));
}

void PageHeading::resizeEvent(QResizeEvent *event)
{
    if (event->size().width() == event->oldSize().width())
        return;
    // 主标题为图标留出缩进，副标题独占整行。排版结果同时用于计算高度和绘制。
    qreal y = 0;
    auto wrap = [&](QTextLayout &text, int x, int step) {
        text.beginLayout();
        for (auto line = text.createLine(); line.isValid(); line = text.createLine())
        {
            line.setLineWidth(qMax(1, width() - x));
            const qreal h = qMax(qreal(step), line.height());
            line.setPosition({qreal(x), y + (h - line.height()) / 2});
            y += h;
        }
        text.endLayout();
    };
    wrap(_title, px(M::PageIcon) + px(M::RowGap), px(M::PageTitleHeight));
    if (!_summary.text().isEmpty())
    {
        y += px(M::SubtitleGap);
        wrap(_summary, 0, px(M::SubtitleHeight));
    }
    setFixedHeight(qCeil(y));
}

void PageHeading::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    QPainter p(this);
    const int icon = px(M::PageIcon);
    SvgIcon::paint(p, _icon, QRect(0, (px(M::PageTitleHeight) - icon) / 2, icon, icon), colors[ColorRole::Primary]);
    p.setPen(colors[ColorRole::OnSurface]);
    _title.draw(&p, {});
    p.setPen(colors[ColorRole::OnSurfaceVariant]);
    _summary.draw(&p, {});
}
