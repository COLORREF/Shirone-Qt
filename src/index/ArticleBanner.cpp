#include "ArticleBanner.h"
#include "Core/Home/HomeTypes.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include "Widgets/TypewriterLabel/BannerShadow.h"
#include <QPaintEvent>
#include <QPainter>

namespace Banner = UiMetrics::Banner;
namespace Context = Banner::Context;

namespace
{
    qreal arrangeLines(QTextLayout &text, const QRectF &column, qreal lineHeight)
    {
        QTextOption option;
        option.setAlignment(Qt::AlignHCenter);
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        text.setTextOption(option);
        qreal y = column.top();
        text.beginLayout();
        while (true)
        {
            auto line = text.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(column.width());
            line.setPosition({column.left(), y + (lineHeight - line.height()) / 2});
            y += lineHeight;
        }
        text.endLayout();
        return y;
    }
} // namespace

ArticleBanner::ArticleBanner(QWidget *parent) :
    QWidget(parent),
    _shadow(new BannerShadow(this))
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setGraphicsEffect(_shadow);
}

void ArticleBanner::setPost(const Home::PostSummary &post)
{
    _title.setText(post.title);
    _description.setText(post.description == post.title ? QString() : post.description);
    _date = post.publishedAt.date().toString(Qt::ISODate);
    setAccessibleName(post.title);
    arrange();
}

void ArticleBanner::setScrolling(bool active)
{
    _scrolling = active;
    if (!active)
        _scrollTitle = {};
    _shadow->setScrolling(active);
}

void ArticleBanner::resizeEvent(QResizeEvent *)
{
    arrange();
}

void ArticleBanner::arrange()
{
    _scrollTitle = {};
    const int w = qMin(width() - 2 * Context::OuterInset, Context::MaxWidth) - 2 * Context::InnerInset;
    if (w <= 0 || _title.text().isEmpty())
    {
        _shadow->setTextBounds({});
        return;
    }
    // 优先单行缩放。小于最小字号仍不能容纳的长标题恢复原字号换行。
    constexpr int full = Banner::TitleRem * UiMetrics::Viewport::NormalRem;
    auto font = UiFont::make(full, Banner::TitleWeight);
    font.setStyleName(UiMetrics::Font::RegularStyle);
    int min = Context::MinTitle, max = full, size = full;
    while (min <= max)
    {
        const int candidate = (min + max) / 2;
        font.setPixelSize(candidate);
        if (QFontMetricsF(font, this).horizontalAdvance(_title.text()) <= w)
        {
            size = candidate;
            min = candidate + 1;
        }
        else
            max = candidate - 1;
    }
    font.setPixelSize(size);
    _title.setFont(font);
    _dividerY = arrangeLines(_title, {(width() - w) / 2., 0, qreal(w), 0}, size * Banner::TitleLineHeight) +
                Context::DividerGap;
    _dateY = _dividerY + Context::DividerHeight;
    if (!_description.text().isEmpty())
    {
        constexpr qreal subtitle = Banner::SubtitleRem * UiMetrics::Viewport::NormalRem;
        _description.setFont(UiFont::make(subtitle, Banner::SubtitleWeight, this));
        const int column = qMin(w, Context::DescriptionWidth);
        _dateY =
            arrangeLines(_description, {(width() - column) / 2., _dateY + Context::DescriptionGap, qreal(column), 0},
                         subtitle * Context::DescriptionLineHeight);
    }
    _dateY += Context::DateGap;
    // 字形可能超出行框。给上下行和两侧保留余量，避免对整个横幅做模糊。
    const qreal h = _dateY + Context::DateIcon;
    const int pad = Context::InnerInset;
    _shadow->setTextBounds(
        QRectF((width() - w) / 2., (height() - h) / 2, w, h).adjusted(-pad, -pad, pad, pad).toAlignedRect());
}

void ArticleBanner::drawScrollingTitle(QPainter &painter, const QRect &dirty, qreal top)
{
    // 首次进入文章时阴影要等停稳后才生成。只缓存可见的大标题，避免每帧重绘字形轮廓。
    constexpr int pad = Context::InnerInset;
    const QRect area =
        _title.boundingRect().translated(0, top).adjusted(-pad, -pad, pad, pad).toAlignedRect().intersected(rect());
    if (!dirty.intersects(area))
        return;
    const auto dpr = devicePixelRatioF();
    const auto color = painter.pen().color();
    if (_scrollTitle.isNull() || _scrollTitle.devicePixelRatioF() != dpr || _scrollTitleColor != color)
    {
        _scrollTitleColor = color;
        _scrollTitle = QPixmap(area.size() * dpr);
        _scrollTitle.setDevicePixelRatio(dpr);
        _scrollTitle.fill(Qt::transparent);
        QPainter cache(&_scrollTitle);
        cache.setPen(color);
        cache.translate(-area.left(), top - area.top());
        _title.draw(&cache, {});
    }
    painter.drawPixmap(area.topLeft(), _scrollTitle);
}

void ArticleBanner::paintEvent(QPaintEvent *event)
{
    QPainter p(this);
    const auto color = Palette::instance()[ColorRole::BannerText];
    p.setPen(color);
    const qreal top = (height() - _dateY - Context::DateIcon) / 2;
    if (_scrolling)
        drawScrollingTitle(p, event->rect(), top);
    p.translate(0, top);
    if (!_scrolling)
        _title.draw(&p, {});
    p.setOpacity(Context::DividerOpacity);
    p.fillRect(QRectF((width() - Context::DividerWidth) / 2., _dividerY, Context::DividerWidth, Context::DividerHeight),
               color);
    if (!_description.text().isEmpty())
    {
        p.setOpacity(Context::DescriptionOpacity);
        _description.draw(&p, {});
    }
    p.setOpacity(Context::DateOpacity);
    p.setFont(UiFont::make(Context::DateFont, QFont::Medium));
    const int w = p.fontMetrics().horizontalAdvance(_date);
    const qreal x = (width() - Context::DateIcon - Context::IconGap - w) / 2.;
    SvgIcon::paint(p, SvgIcon::Kind::Calendar, {x, _dateY, Context::DateIcon, Context::DateIcon}, color);
    p.drawText(QRectF(x + Context::DateIcon + Context::IconGap, _dateY, w, Context::DateIcon), Qt::AlignCenter, _date);
}
