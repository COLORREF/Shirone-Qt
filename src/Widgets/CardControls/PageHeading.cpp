#include "PageHeading.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QPainter>
#include <QResizeEvent>

namespace M = UiMetrics::Archive;

PageHeading::PageHeading(QWidget *parent, int rem, UiMetrics::IconKind icon, const QString &title,
                         const QString &summary, Level level) :
    QWidget(parent),
    _scale(qreal(rem) / UiMetrics::Viewport::NormalRem),
    _icon(icon),
    _side(px(level == Level::Page ? M::PageIcon : 20)),
    _indent(icon == UiMetrics::IconKind::Count ? 0 : _side + px(level == Level::Page ? M::RowGap : 8)),
    _titleStep(px(level == Level::Page ? M::PageTitleHeight : 29)),
    _summaryGap(px(level == Level::Page ? M::SubtitleGap : 4)),
    _summaryStep(px(level == Level::Page ? M::SubtitleHeight : 18)),
    _title(title, UiFont::make(px(level == Level::Page ? M::PageTitle : 22), QFont::Bold), this),
    _summary(summary, UiFont::make(px(level == Level::Page ? M::Body : 12)), this)
{
    setAccessibleName(title + " " + summary);
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    _title.setTextOption(option);
    _summary.setTextOption(option);
    setFixedHeight(_titleStep + (summary.isEmpty() ? 0 : _summaryGap + _summaryStep));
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
    wrap(_title, _indent, _titleStep);
    if (!_summary.text().isEmpty())
    {
        y += _summaryGap;
        wrap(_summary, 0, _summaryStep);
    }
    setFixedHeight(qCeil(y));
}

void PageHeading::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    QPainter p(this);
    if (_indent)
        SvgIcon::paint(p, _icon, QRect(0, (_titleStep - _side) / 2, _side, _side), colors[ColorRole::Primary]);
    p.setPen(colors[ColorRole::OnSurface]);
    _title.draw(&p, {});
    p.setPen(colors[ColorRole::OnSurfaceVariant]);
    _summary.draw(&p, {});
}
