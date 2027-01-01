#include "TimelineCard.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/CardControls/CardText.h"
#include "Widgets/CardControls/GridAction.h"
#include "Widgets/RoundedRect.h"
#include "Widgets/SvgIcon/SvgIcon.h"

namespace
{
    using Icon = SvgIcon::Kind;
    constexpr int Gap = 12, LinkPadding = 12;
} // namespace

TimelineCard::TimelineCard(const Home::TimelineItem &item, const Home::Category &category, int rem, bool narrow,
                           QWidget *parent) :
    QWidget(parent),
    _item(item),
    _category(category),
    _rem(rem),
    _marker(narrow ? 2 * rem : qRound(2.75 * rem)),
    _left(_marker + (narrow ? 8 : 8 * rem + 32)),
    _inset(narrow ? 16 : 20),
    _narrow(narrow)
{
    setObjectName("timelineCard");
    setAccessibleName(item.title);
    setAccessibleDescription(QStringList{item.date, category.label, item.featured ? tr("重要节点") : QString(),
                                         item.subtitle, item.location, item.description, item.highlights.join(' '),
                                         item.tags.join(' ')}
                                 .join(' ')
                                 .simplified());
    setFont(UiFont::make(qRound(.875 * rem)));
    connect(&Palette::instance(), &Palette::appColorChange, this, qOverload<>(&QWidget::update));
    if (!item.links.isEmpty())
    {
        _actions = new CardFlow(this, 0, 4);
        for (const auto &link: item.links)
        {
            const auto icon = link.icon == Icon::Count ? Icon::OpenInNew : link.icon;
            auto *action = new GridAction(link.label, icon, rem, _reveal, _actions, GridAction::Style::Pill);
            action->setToolTip(link.url.toDisplayString());
            _actions->add(action);
            connect(action, &QAbstractButton::clicked, this, [this, url = link.url] { emit linkRequested(url); });
        }
    }
}

void TimelineCard::setEdges(bool first, bool last)
{
    _first = first;
    _last = last;
    update();
}

int TimelineCard::heightForWidth(int width) const
{
    return layoutContent(width, nullptr);
}

void TimelineCard::drawRail(QPainter &p) const
{
    const auto &colors = Palette::instance();
    const QRectF marker(_narrow ? 0 : 8 * _rem + 16, 12, _marker, _marker);
    p.setPen(Qt::NoPen);
    p.setBrush(colors[ColorRole::OutlineVariant]);
    if (!_first)
        p.drawRect(QRectF(marker.center().x() - 1, 0, 2, 4));
    if (!_last)
        p.drawRect(QRectF(marker.center().x() - 1, _marker + 20, 2, height() - _marker - 20));

    if (_item.featured)
    {
        const auto r = qMin(16., _marker / 2.);
        p.fillPath(UiShape::corners(marker, r, r, r / 2, r), colors[ColorRole::Primary]);
    }
    else
    {
        p.setBrush(colors[ColorRole::SurfaceContainerHighest]);
        p.drawEllipse(marker);
    }
    const auto icon = _item.icon == Icon::Count ? _category.icon : _item.icon;
    const qreal d = _marker / 4.;
    SvgIcon::paint(p, icon == Icon::Count ? Icon::Flag : icon, marker.adjusted(d, d, -d, -d),
                   colors[_item.featured ? ColorRole::OnPrimary : ColorRole::OnSurfaceVariant]);
}

// 宽屏日期单独靠右；窄屏把日期和分类移到正文卡片上方，空间不足时分类换行。
int TimelineCard::metadata(int width, QPainter *p) const
{
    const auto &colors = Palette::instance();
    const int x = _narrow ? _left + _inset : 0;
    const int w = _narrow ? qMax(1, width - x) : 8 * _rem;
    const auto dateFont = UiFont::make(_rem, QFont::DemiBold);
    const auto labelFont = UiFont::make(qRound(.75 * _rem), QFont::Medium);
    const CardText date(_item.date, w, dateFont, 3 * _rem / 2);
    const CardText category(_category.label, w, labelFont, _rem);
    const int categoryX = x + QFontMetrics(dateFont).horizontalAdvance(_item.date) + Gap;
    const bool inlineLabel = _narrow && categoryX + QFontMetrics(labelFont).horizontalAdvance(_category.label) <= width;
    const int categoryY = _inset + (inlineLabel ? _rem / 4 : date.height() + 4);
    if (p)
    {
        const auto draw = [&](const CardText &text, int left, int y, ColorRole role) {
            p->setFont(text.font);
            p->setPen(colors[role]);
            for (const auto &line: text.lines)
            {
                p->drawText(QRect(left, y, w, text.step), Qt::AlignVCenter | (_narrow ? Qt::AlignLeft : Qt::AlignRight),
                            line);
                y += text.step;
            }
        };
        draw(date, x, _inset, ColorRole::Primary);
        draw(category, inlineLabel ? categoryX : x, categoryY, ColorRole::OnSurfaceVariant);
    }
    const int bottom = category.lines.isEmpty() ? _inset + date.height() : categoryY + category.height();
    return qMax(_inset + date.height(), bottom) + (_narrow ? 8 : 0);
}

int TimelineCard::details(int width, QPainter *p) const
{
    const auto face = UiFont::make(qRound(.75 * _rem));
    const auto ink = Palette::instance()[ColorRole::OnSurfaceVariant];
    int x = 0, y = 0, h = 0;
    auto add = [&](Icon icon, const QString &value) {
        if (value.isEmpty())
            return;
        const int natural = QFontMetrics(face).horizontalAdvance(value) + _rem + 4;
        if (x && x + natural > width)
        {
            y += h + 4;
            x = h = 0;
        }
        const int w = qMax(1, width - x - _rem - 4);
        const CardText text(value, w, face, _rem);
        if (p)
        {
            SvgIcon::paint(*p, icon, QRect(x, y, _rem, _rem), ink);
            text.draw(*p, QRect(x + _rem + 4, y, w, 0), ink);
        }
        x += natural + Gap;
        h = qMax(h, text.height());
    };
    add(Icon::Domain, _item.subtitle);
    add(Icon::Location, _item.location);
    return y + h;
}

int TimelineCard::layoutContent(int width, QPainter *p) const
{
    const auto &colors = Palette::instance();
    const auto ink = colors[ColorRole::OnSurfaceVariant];
    const int meta = metadata(width, p);
    const int top = _narrow ? meta : 0;
    const int pad = _inset + 1, w = qMax(1, width - _left - pad * 2);
    const auto titleFont = UiFont::make(_narrow ? _rem : qRound(1.375 * _rem), QFont::DemiBold);
    const int star = qRound(1.125 * _rem), titleWidth = qMax(1, w - (_item.featured ? star + 8 : 0));
    const CardText title(_item.title, titleWidth, titleFont, _narrow ? 3 * _rem / 2 : qRound(1.75 * _rem));
    if (p)
    {
        const QRectF body(_left, top, width - _left, height() - top - gapAfter());
        p->setPen(colors[ColorRole::OutlineVariant]);
        p->setBrush(colors[ColorRole::CardBg]);
        p->drawRoundedRect(body.adjusted(.5, .5, -.5, -.5), 16, 16);
        p->translate(_left + pad, top + pad);
        title.draw(*p, QRect(0, 0, titleWidth, 0), colors[ColorRole::OnSurface]);
        if (_item.featured)
            SvgIcon::paint(*p, Icon::Star, QRect(w - star, 4, star, star), colors[ColorRole::Tertiary]);
    }
    int y = title.height();
    if (!_item.subtitle.isEmpty() || !_item.location.isEmpty())
    {
        y += 4;
        if (p)
        {
            p->save();
            p->translate(0, y);
        }
        y += details(w, p);
        if (p)
            p->restore();
    }
    const int line = qRound(1.25 * _rem);
    const auto paragraph = [&](const QString &value, int spacing, int indent, const QFont &face, int step) {
        if (value.isEmpty())
            return;
        y += spacing;
        const CardText text(value, qMax(1, w - indent), face, step);
        if (p)
        {
            if (indent)
            {
                p->setPen(Qt::NoPen);
                p->setBrush(colors[ColorRole::Primary]);
                p->drawEllipse(QPoint(8, y + text.step / 2), 2, 2);
            }
            text.draw(*p, QRect(indent, y, w - indent, 0), ink);
        }
        y += text.height();
    };
    paragraph(_item.description, Gap, 0, font(), line);
    for (int i = 0; i < _item.highlights.size(); ++i)
        paragraph(_item.highlights[i], i ? 4 : Gap, 20, font(), line);
    paragraph(_item.tags.join("  ·  "), Gap, 0, UiFont::make(qRound(.75 * _rem)), _rem);
    if (_actions)
        y += Gap + _actions->heightForWidth(w + LinkPadding);
    return qMax(meta, top + 2 * pad + y) + gapAfter();
}

void TimelineCard::resizeEvent(QResizeEvent *)
{
    if (!_actions)
        return;
    const int pad = _inset + 1;
    const int w = qMax(1, width() - _left - 2 * pad + LinkPadding);
    const int h = _actions->heightForWidth(w);
    _actions->setGeometry(_left + pad - LinkPadding, height() - gapAfter() - pad - h, w, h);
}

void TimelineCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    _reveal.apply(p, _rem);
    p.setRenderHint(QPainter::Antialiasing);
    drawRail(p);
    layoutContent(width(), &p);
}
