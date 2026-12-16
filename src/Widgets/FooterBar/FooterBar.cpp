#include "FooterBar.h"

#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Core/SizeManager/SizeManager.h"
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>

namespace M = UiMetrics::Footer;

FooterBar::FooterBar(const Home::Footer &data, QWidget *parent) :
    QWidget(parent),
    _data(data)
{
    setObjectName(QStringLiteral("footerBar"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMouseTracking(true);
    QTextOption option(Qt::AlignHCenter);
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    _text.setTextOption(option);
    _text.setCacheEnabled(true);
    connect(&Palette::instance(), &Palette::appColorChange, this, [this] { rebuildText(); });
    applyLayout(SizeManager::manager()->metrics());
}

void FooterBar::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    const int rem = metrics.rootFontSize();
    // 桌面分页与页脚之间已有布局间距。单列的网格行间距在分隔线上边距之外。
    const int divider = qRound(M::DividerTopRem * rem) - (metrics.stacked ? 0 : UiMetrics::Gap);
    if (_rem == rem && _dividerY == divider)
        return;
    _rem = rem;
    _dividerY = divider;
    rebuildText();
}

void FooterBar::rebuildText()
{
    const auto &colors = Palette::instance();
    const auto body = UiFont::make(_rem * M::FontRem, M::TextWeight, this);
    const auto link = UiFont::make(_rem * M::FontRem, M::LinkWeight, this);
    _text.setFont(body);
    _links.clear();
    setHoveredLink(-1);

    QString text = _data.copyright;
    QList<QTextLayout::FormatRange> formats;
    const auto appendLink = [&](const QString &label) {
        QTextCharFormat format;
        format.setFont(link);
        format.setForeground(colors[ColorRole::Primary]);
        const QTextLayout::FormatRange range{int(text.size()), int(label.size()), format};
        formats.append(range);
        _links.append(range);
        text += label;
    };
    // 分隔符两侧用精确的 rem 间距，右侧不换行，避免窄屏时分隔符留在上一行。
    const auto space = [&](qreal gap, QChar character) {
        QTextCharFormat format;
        format.setFontLetterSpacingType(QFont::AbsoluteSpacing);
        format.setFontLetterSpacing(_rem * gap - QFontMetricsF(body).horizontalAdvance(character));
        formats.append({int(text.size()), 1, format});
        text += character;
    };
    const auto separator = [&](QChar symbol) {
        space(M::SeparatorGapRem, ' ');
        QTextCharFormat format;
        format.setForeground(colors[ColorRole::OutlineVariant]);
        formats.append({int(text.size()), 1, format});
        text += symbol;
        space(M::SeparatorGapRem, QChar::Nbsp);
    };

    for (const auto &label: _data.links)
    {
        separator('/');
        appendLink(label);
    }
    text += QChar::LineSeparator;
    _secondRow = int(text.size());
    text += _data.prefix + ' ';
    for (int i = 0; i < _data.poweredBy.size(); ++i)
    {
        if (i)
            separator('&');
        appendLink(_data.poweredBy[i]);
    }
    text += ' ' + _data.suffix;
    if (!_data.version.isEmpty())
    {
        separator('/');
        text += _data.versionLabel;
        space(M::RowGapRem, QChar::Nbsp);
        appendLink(_data.version);
    }
    _text.setText(text);
    _text.setFormats(formats);
    setAccessibleName(text.replace(QChar::LineSeparator, '\n'));
    layoutText();
}

void FooterBar::layoutText()
{
    const qreal inset = _rem * M::PaddingRem;
    const qreal lineHeight = _rem * M::FontRem * M::LineHeight;
    qreal y = _dividerY + M::DividerWidth + inset;
    _text.beginLayout();
    while (true)
    {
        auto line = _text.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(qMax(1., width() - 2 * inset));
        if (line.textStart() == _secondRow)
            y += _rem * M::RowGapRem;
        line.setPosition({inset, y + (lineHeight - line.height()) / 2});
        y += lineHeight;
    }
    _text.endLayout();
    setFixedHeight(qCeil(y + _rem * M::BottomRem));
    update();
}

void FooterBar::resizeEvent(QResizeEvent *event)
{
    if (event->size().width() != event->oldSize().width())
        layoutText();
}

void FooterBar::paintEvent(QPaintEvent *)
{
    const auto &colors = Palette::instance();
    QPainter painter(this);
    const int inset = qRound(_rem * M::DividerInsetRem);
    painter.setPen(QPen(colors[ColorRole::OutlineVariant], M::DividerWidth, Qt::DashLine, Qt::FlatCap));
    painter.drawLine(inset, _dividerY, width() - inset, _dividerY);
    painter.setPen(colors[ColorRole::OnSurfaceVariant]);
    QList<QTextLayout::FormatRange> selection;
    if (_hovered >= 0)
    {
        auto range = _links[_hovered];
        auto color = colors[ColorRole::Primary];
        color.setAlphaF(M::HoverOpacity);
        range.format.setForeground(color);
        selection.append(range);
    }
    _text.draw(&painter, {}, selection);
}

void FooterBar::mouseMoveEvent(QMouseEvent *event)
{
    const auto pos = event->position();
    for (int i = 0; i < _text.lineCount(); ++i)
    {
        const auto line = _text.lineAt(i);
        if (!line.naturalTextRect().contains(pos))
            continue;
        const int cursor = line.xToCursor(pos.x(), QTextLine::CursorOnCharacter);
        for (int j = 0; j < _links.size(); ++j)
        {
            const auto &link = _links[j];
            if (cursor >= link.start && cursor < link.start + link.length)
            {
                setHoveredLink(j);
                return;
            }
        }
    }
    setHoveredLink(-1);
}

void FooterBar::leaveEvent(QEvent *)
{
    setHoveredLink(-1);
}

void FooterBar::setHoveredLink(int index)
{
    if (_hovered == index)
        return;
    _hovered = index;
    setCursor(index >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}
