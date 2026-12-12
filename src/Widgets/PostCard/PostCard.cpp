#include "PostCard.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QTextLayout>
#include <QtMath>

namespace
{
    struct TextBlock
    {
        QStringList lines;
        QRectF rect;
        QFont font;
        qreal lineHeight = 0;
    };

    // 测量和绘制使用同一设备的字体度量。摘要末行省略，不裁切字形。
    TextBlock wrapText(const QString &text, const QFont &font, QRectF area, qreal lineHeight, const QPaintDevice *device, int maxLines = 0)
    {
        TextBlock block;
        block.rect = area;
        block.font = font;
        block.lineHeight = qMax(lineHeight, QFontMetricsF(font, device).height());
        QTextLayout layout(text, font, device);
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout.setTextOption(option);
        layout.beginLayout();
        while (true)
        {
            QTextLine line = layout.createLine();
            if (!line.isValid())
                break;
            line.setLineWidth(qMax(1.0, area.width()));
            QString value = text.mid(line.textStart(), line.textLength()).trimmed();
            if (maxLines && block.lines.size() == maxLines - 1)
            {
                value = QFontMetricsF(font, device)
                        .elidedText(text.mid(line.textStart()), Qt::ElideRight, area.width());
                block.lines.append(value);
                break;
            }
            block.lines.append(value);
        }
        layout.endLayout();
        block.rect.setHeight(block.lines.size() * block.lineHeight);
        return block;
    }

    void drawTextBlock(QPainter &painter, const TextBlock &block, QColor color)
    {
        painter.setFont(block.font);
        painter.setPen(color);
        const QFontMetricsF metrics(block.font, painter.device());
        qreal top = block.rect.top();
        for (const auto &line: block.lines)
        {
            painter.drawText(
                QPointF(block.rect.left(), top + (block.lineHeight - metrics.height()) / 2 + metrics.ascent()),
                line);
            top += block.lineHeight;
        }
    }

    struct MetaItem
    {
        SvgIcon::Kind icon;
        QString text;
        QRectF rect;
    };

    struct TagItem
    {
        QString text;
        QRectF rect;
    };
} // namespace

struct PostCard::Layout
{
    int height;
    QRectF cover;
    QRectF rail;
    QRectF badge;
    QRectF accent;
    QRectF arrow;
    TextBlock title;
    TextBlock description;
    QList<MetaItem> meta;
    QList<TagItem> tags;
};

PostCard::PostCard(const PostCardData &data, QWidget *parent) : MizukiCard(parent), _data(data)
{
    setBorderVisible(false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumWidth(0);
    setMouseTracking(true);
    connect(&AppResources::instance(), &AppResources::pixmapReady, this, &PostCard::onPixmapReady);
    requestCover();
    updateLayout();
}

PostCard::Layout PostCard::calculateLayout(int width) const
{
    Layout result;
    const qreal padding = _compact ? 16 : 24;
    const qreal rightPadding = _compact ? 16 : _data.hasCover ? width * 0.28 + 24 : 76;
    const qreal available = qMax(1.0, width - padding - rightPadding);
    qreal y = padding;
    if (_data.hasCover && _compact)
    {
        const qreal coverWidth = qMax(1, width - 32);
        result.cover = QRectF(16, 16, coverWidth, coverWidth / 2);
        y = result.cover.bottom() + padding;
    }
    const bool badge = _data.pinned || _data.encrypted;
    qreal titleX = padding;
    if (!_compact)
    {
        result.accent = QRectF(padding, y + 6, 4, 20);
        titleX += 12;
    }
    if (badge)
    {
        result.badge = QRectF(titleX, y + 2, 28, 28);
        titleX += 36;
    }
    const int arrowSize = _compact ? 32 : 24;
    const qreal titleWidth = qMax(1.0, padding + available - titleX - arrowSize - 8);
    // Shirone 的 600 字重由浏览器基于 Outfit Regular 合成；Qt 从 Bold 起合成。
    auto titleFont = UiFont::make(22, QFont::Bold);
    titleFont.setStyleName(QStringLiteral("Regular"));
    result.title = wrapText(_data.title, titleFont, QRectF(titleX, y, titleWidth, 0), 22 * 1.35, this);
    qreal titleTextWidth = 0;
    const QFontMetricsF titleMetrics(result.title.font, this);
    for (const auto &line: result.title.lines)
        titleTextWidth = qMax(titleTextWidth, titleMetrics.horizontalAdvance(line));
    result.arrow = QRectF(titleX + qMin(titleWidth, titleTextWidth) + 8,
                          y + (qMax(32.0, result.title.rect.height()) - arrowSize) / 2, arrowSize, arrowSize);
    y += qMax(32.0, result.title.rect.height()) + 16;

    const QFont metaFont = UiFont::make(14, QFont::Medium);
    const QFontMetricsF metaMetrics(metaFont, this);
    const qreal metaRowHeight = qMax(32.0, metaMetrics.height());
    QList<MetaItem> items = {
        {.icon = SvgIcon::Kind::Calendar, .text = _data.date, .rect = {}},
        {.icon = SvgIcon::Kind::Book, .text = _data.category, .rect = {}}
    };
    if (!_data.wordCount.isEmpty())
        items.append({.icon = SvgIcon::Kind::Article, .text = _data.wordCount, .rect = {}});
    qreal x = padding;
    for (auto item: items)
    {
        const qreal itemWidth = qMin(available, 40.0 + qCeil(metaMetrics.horizontalAdvance(item.text)));
        if (x > padding && x + itemWidth > padding + available)
        {
            x = padding;
            y += metaRowHeight + 8;
        }
        item.rect = QRectF(x, y, itemWidth, metaRowHeight);
        result.meta.append(item);
        x += itemWidth + 12;
    }
    y += metaRowHeight;
    if (!_data.description.isEmpty())
    {
        y += 12;
        result.description = wrapText(_data.description, UiFont::make(14), QRectF(padding, y, available, 0),
                                      14 * 1.6, this, 2);
        y += result.description.rect.height();
    }
    if (!_data.tags.isEmpty())
        y += 16;
    x = padding;
    const QFontMetricsF tagMetrics(UiFont::make(12, QFont::Medium), this);
    const qreal tagHeight = qMax(24.0, tagMetrics.height() + 8);
    for (const auto &tag: _data.tags)
    {
        const QString text = "# " + tag;
        const qreal tagWidth = qMin(available, qCeil(tagMetrics.horizontalAdvance(text)) + 20.0);
        if (x > padding && x + tagWidth > padding + available)
        {
            x = padding;
            y += tagHeight + 8;
        }
        result.tags.append({text, QRectF(x, y, tagWidth, tagHeight)});
        x += tagWidth + 8;
    }
    if (!result.tags.isEmpty())
        y += tagHeight;
    result.height = qCeil(y + (_compact ? 16 : 20));
    if (!_compact)
    {
        if (_data.hasCover)
            result.cover = QRectF(width * 0.72 - 12, 12, width * 0.28, result.height - 24);
        else
            result.rail = QRectF(width - 64, 12, 52, result.height - 24);
    }
    return result;
}

int PostCard::heightForWidth(int width) const
{
    return calculateLayout(width).height;
}

QSize PostCard::sizeHint() const
{
    return {760, heightForWidth(760)};
}

void PostCard::setCompact(bool compact)
{
    if (_compact == compact)
        return;
    _compact = compact;
    updateLayout();
}

void PostCard::setData(const PostCardData &data)
{
    const bool changed =
            data.id != _data.id || data.hasCover != _data.hasCover || data.coverUrl != _data.coverUrl;
    _data = data;
    if (changed)
    {
        clearCover();
        requestCover();
    }
    updateLayout();
}

void PostCard::requestCover()
{
    _coverUrl = _data.hasCover && !_data.coverUrl.isEmpty()
                    ? AppResources::instance().resourceUrl(_data.coverUrl)
                    : QUrl();
    if (!_coverUrl.isEmpty())
        AppResources::instance().requestImage(_coverUrl, this);
}

void PostCard::onPixmapReady(QObject *requester, const QUrl &url, const QPixmap &image)
{
    if (requester == this && url == _coverUrl)
    {
        // TODO: 空图时在图片区域中央显示重新加载图标，仅左键单击后重新请求，不自动重试。
        setCover(image);
    }
}

void PostCard::setCover(const QPixmap &cover)
{
    _cover.setSource(cover.toImage());
    updateLayout();
}

void PostCard::clearCover()
{
    _cover.setSource(QImage());
    updateLayout();
}

void PostCard::updateLayout()
{
    const auto layout = calculateLayout(width());
    // 滚动页面必须为完整内容分配高度，禁止列布局把卡片压缩到 sizeHint 以下。
    setFixedHeight(layout.height);
    _cover.rebuild(layout.cover.size().toSize(), devicePixelRatioF());
    updateGeometry();
    update();
}

void PostCard::resizeEvent(QResizeEvent *event)
{
    MizukiCard::resizeEvent(event);
    updateLayout();
}

bool PostCard::event(QEvent *event)
{
    const bool handled = MizukiCard::event(event);
    if (event->type() == QEvent::DevicePixelRatioChange || event->type() == QEvent::FontChange ||
        event->type() == QEvent::ApplicationFontChange)
        updateLayout();
    if (event->type() == QEvent::Enter || event->type() == QEvent::Leave)
        update();
    return handled;
}

void PostCard::paintEvent(QPaintEvent *event)
{
    MizukiCard::paintEvent(event);
    const auto layout = calculateLayout(width());
    auto &colors = Palette::instance();
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing |
                           QPainter::SmoothPixmapTransform);
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors[ColorRole::Primary]);
    if (!layout.accent.isEmpty())
        painter.drawRoundedRect(layout.accent, 2, 2);
    if (!layout.badge.isEmpty())
    {
        painter.setBrush(colors[_data.pinned ? ColorRole::PrimaryContainer : ColorRole::TertiaryContainer]);
        painter.drawRoundedRect(layout.badge, 12, 12);
        SvgIcon::paint(painter, _data.pinned ? SvgIcon::Kind::Pin : SvgIcon::Kind::Lock,
                       layout.badge.adjusted(5, 5, -5, -5),
                       colors[_data.pinned ? ColorRole::OnPrimaryContainer : ColorRole::OnTertiaryContainer]);
        if (_data.pinned && _data.encrypted)
        {
            const QRectF lock(layout.badge.right() - 11, layout.badge.top() - 6, 16, 16);
            painter.setBrush(colors[ColorRole::TertiaryContainer]);
            painter.drawEllipse(lock);
            SvgIcon::paint(painter, SvgIcon::Kind::Lock, lock.adjusted(3, 3, -3, -3),
                           colors[ColorRole::OnTertiaryContainer]);
        }
    }
    drawTextBlock(painter, layout.title, colors[underMouse() ? ColorRole::Primary : ColorRole::OnSurface]);
    SvgIcon::paint(painter, SvgIcon::Kind::Chevron, layout.arrow, colors[ColorRole::Primary]);
    painter.setFont(UiFont::make(14, QFont::Medium));
    for (const auto &item: layout.meta)
    {
        const QRectF badge(item.rect.left(), item.rect.top(), 32, 32);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors[ColorRole::BtnRegularBg]);
        painter.drawRoundedRect(badge, 8, 8);
        SvgIcon::paint(painter, item.icon, badge.adjusted(6, 6, -6, -6), colors[ColorRole::BtnContent]);
        painter.setPen(colors[ColorRole::OnSurfaceVariant]);
        const QRectF textRect = item.rect.adjusted(40, 0, 0, 0);
        painter.drawText(
            textRect, Qt::AlignVCenter,
            QFontMetricsF(painter.font(), this).elidedText(item.text, Qt::ElideRight, textRect.width()));
    }
    drawTextBlock(painter, layout.description, colors[ColorRole::OnSurfaceVariant]);
    painter.setFont(UiFont::make(12, QFont::Medium));
    for (const auto &tag: layout.tags)
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors[ColorRole::BtnRegularBg]);
        painter.drawRoundedRect(tag.rect, 8, 8);
        painter.setPen(colors[ColorRole::ContentMeta]);
        const QRectF textRect = tag.rect.adjusted(8, 0, -8, 0);
        painter.drawText(
            textRect, Qt::AlignVCenter,
            QFontMetricsF(painter.font(), this).elidedText(tag.text, Qt::ElideRight, textRect.width()));
    }
    if (!layout.cover.isEmpty())
    {
        QPainterPath clip;
        clip.addRoundedRect(layout.cover, _compact ? 12 : 8, _compact ? 12 : 8);
        painter.setClipPath(clip);
        painter.fillRect(layout.cover, colors[ColorRole::BtnRegularBg]);
        if (!_cover.pixmap().isNull())
            painter.drawPixmap(layout.cover, _cover.pixmap(), QRectF(_cover.pixmap().rect()));
    }
    else if (!layout.rail.isEmpty())
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors[ColorRole::BtnRegularBg]);
        painter.drawRoundedRect(layout.rail, 12, 12);
        SvgIcon::paint(painter, SvgIcon::Kind::Chevron,
                       QRectF(layout.rail.center() - QPointF(18, 18), QSizeF(36, 36)),
                       colors[ColorRole::Primary]);
    }
}
