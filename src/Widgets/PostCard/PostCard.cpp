#include "Core/Defs.h"
#include "PostCard.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/SvgIcon/SvgIcon.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTextLayout>
#include <QtMath>

namespace Metrics = UiMetrics::Post;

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
    TextBlock wrapText(const QString &text, const QFont &font, QRectF area, qreal lineHeight,
                       const QPaintDevice *device, int maxLines = 0)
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
                value =
                    QFontMetricsF(font, device).elidedText(text.mid(line.textStart()), Qt::ElideRight, area.width());
                block.lines.append(value);
                break;
            }
            block.lines.append(value);
        }
        layout.endLayout();
        block.rect.setHeight(static_cast<qreal>(block.lines.size()) * block.lineHeight);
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
                QPointF(block.rect.left(), top + (block.lineHeight - metrics.height()) / 2 + metrics.ascent()), line);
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
    int width{};
    int height{};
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

PostCard::~PostCard() = default;

PostCard::PostCard(const PostCardData &data, QWidget *parent) :
    ShironeCard(parent),
    _data(data)
{
    setBorderVisible(false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumWidth(0);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAccessibleName(_data.title);
    updateLayout();
}

void PostCard::setData(const PostCardData &data)
{
    const bool changed = data.id != _data.id || data.hasCover != _data.hasCover || data.coverUrl != _data.coverUrl;
    _data = data;
    setAccessibleName(_data.title);
    if (changed)
    {
        releaseCover();
        if (isVisible())
            requestCover();
    }
    updateLayout();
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

void PostCard::setCompact(bool compact)
{
    if (_compact == compact)
        return;
    _compact = compact;
    updateLayout();
}

int PostCard::heightForWidth(int width) const
{
    if (_layout && _layout->width == width)
        return _layout->height;
    return calculateLayout(width).height;
}

QSize PostCard::sizeHint() const
{
    return {Metrics::PreferredWidth, heightForWidth(Metrics::PreferredWidth)};
}

void PostCard::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        _pressed = true;
    else
        ShironeCard::mousePressEvent(event);
}

void PostCard::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !_pressed)
        return ShironeCard::mouseReleaseEvent(event);
    _pressed = false;
    if (rect().contains(event->position().toPoint()))
        emit activated(_data.id);
}

void PostCard::keyPressEvent(QKeyEvent *event)
{
    if (event->key() != Qt::Key_Return && event->key() != Qt::Key_Enter && event->key() != Qt::Key_Space)
        return ShironeCard::keyPressEvent(event);
    if (!event->isAutoRepeat())
        emit activated(_data.id);
}

void PostCard::paintEvent(QPaintEvent *event)
{
    ShironeCard::paintEvent(event);
    if (!_layout)
        _layout = std::make_unique<Layout>(calculateLayout(width()));
    const auto &layout = *_layout;
    const auto &colors = Palette::instance();
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors[ColorRole::Primary]);
    if (!layout.accent.isEmpty())
        painter.drawRoundedRect(layout.accent, Metrics::AccentRadius, Metrics::AccentRadius);
    if (!layout.badge.isEmpty())
    {
        painter.setBrush(colors[_data.pinned ? ColorRole::PrimaryContainer : ColorRole::TertiaryContainer]);
        painter.drawRoundedRect(layout.badge, Metrics::BadgeRadius, Metrics::BadgeRadius);
        SvgIcon::paint(
            painter, _data.pinned ? SvgIcon::Kind::Pin : SvgIcon::Kind::Lock,
            layout.badge.adjusted(Metrics::BadgeInset, Metrics::BadgeInset, -Metrics::BadgeInset, -Metrics::BadgeInset),
            colors[_data.pinned ? ColorRole::OnPrimaryContainer : ColorRole::OnTertiaryContainer]);
        if (_data.pinned && _data.encrypted)
        {
            const QRectF lock(layout.badge.right() - Metrics::LockOffsetX, layout.badge.top() - Metrics::LockOffsetY,
                              Metrics::LockSize, Metrics::LockSize);
            painter.setBrush(colors[ColorRole::TertiaryContainer]);
            painter.drawEllipse(lock);
            SvgIcon::paint(
                painter, SvgIcon::Kind::Lock,
                lock.adjusted(Metrics::LockInset, Metrics::LockInset, -Metrics::LockInset, -Metrics::LockInset),
                colors[ColorRole::OnTertiaryContainer]);
        }
    }
    drawTextBlock(painter, layout.title, colors[underMouse() || hasFocus() ? ColorRole::Primary : ColorRole::OnSurface]);
    SvgIcon::paint(painter, SvgIcon::Kind::Chevron, layout.arrow, colors[ColorRole::Primary]);
    painter.setFont(UiFont::make(Metrics::MetaFont, Metrics::MetaWeight));
    for (const auto &item: layout.meta)
    {
        const QRectF badge(item.rect.left(), item.rect.top(), Metrics::MetaBadge, Metrics::MetaBadge);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors[ColorRole::BtnRegularBg]);
        painter.drawRoundedRect(badge, Metrics::MetaRadius, Metrics::MetaRadius);
        SvgIcon::paint(painter, item.icon,
                       badge.adjusted(Metrics::MetaInset, Metrics::MetaInset, -Metrics::MetaInset, -Metrics::MetaInset),
                       colors[ColorRole::BtnContent]);
        painter.setPen(colors[ColorRole::OnSurfaceVariant]);
        const QRectF textRect = item.rect.adjusted(Metrics::MetaTextOffset, 0, 0, 0);
        painter.drawText(textRect, Qt::AlignVCenter,
                         QFontMetricsF(painter.font(), this).elidedText(item.text, Qt::ElideRight, textRect.width()));
    }
    drawTextBlock(painter, layout.description, colors[ColorRole::OnSurfaceVariant]);
    painter.setFont(UiFont::make(Metrics::TagFont, Metrics::TagWeight));
    for (const auto &tag: layout.tags)
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors[ColorRole::BtnRegularBg]);
        painter.drawRoundedRect(tag.rect, Metrics::TagRadius, Metrics::TagRadius);
        painter.setPen(colors[ColorRole::ContentMeta]);
        const QRectF textRect = tag.rect.adjusted(Metrics::TagInset, 0, -Metrics::TagInset, 0);
        painter.drawText(textRect, Qt::AlignVCenter,
                         QFontMetricsF(painter.font(), this).elidedText(tag.text, Qt::ElideRight, textRect.width()));
    }
    if (!layout.cover.isEmpty())
    {
        QPainterPath clip;
        clip.addRoundedRect(layout.cover, _compact ? Metrics::CompactCoverRadius : Metrics::CoverRadius,
                            _compact ? Metrics::CompactCoverRadius : Metrics::CoverRadius);
        painter.setClipPath(clip);
        painter.fillRect(layout.cover, colors[ColorRole::BtnRegularBg]);
        if (!_cover.pixmap().isNull())
            painter.drawPixmap(layout.cover, _cover.pixmap(), QRectF(_cover.pixmap().rect()));
    }
    else if (!layout.rail.isEmpty())
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors[ColorRole::BtnRegularBg]);
        painter.drawRoundedRect(layout.rail, Metrics::RailRadius, Metrics::RailRadius);
        SvgIcon::paint(painter, SvgIcon::Kind::Chevron,
                       QRectF(layout.rail.center() - QPointF(Metrics::HalfRailIcon, Metrics::HalfRailIcon),
                              QSizeF(Metrics::RailIcon, Metrics::RailIcon)),
                       colors[ColorRole::Primary]);
    }
}

void PostCard::resizeEvent(QResizeEvent *event)
{
    ShironeCard::resizeEvent(event);
    updateLayout();
}

void PostCard::showEvent(QShowEvent *event)
{
    ShironeCard::showEvent(event);
    requestCover();
}

void PostCard::hideEvent(QHideEvent *event)
{
    _pressed = false;
    releaseCover();
    _layout.reset();
    ShironeCard::hideEvent(event);
}

bool PostCard::event(QEvent *event)
{
    const bool handled = ShironeCard::event(event);
    if (event->type() == QEvent::DevicePixelRatioChange || event->type() == QEvent::FontChange ||
        event->type() == QEvent::ApplicationFontChange)
        updateLayout();
    if (event->type() == QEvent::Enter || event->type() == QEvent::Leave ||
        event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut)
    {
        emit appearanceChanged();
        update();
    }
    return handled;
}

PostCard::Layout PostCard::calculateLayout(int width) const
{
    Layout result;
    result.width = width;
    const qreal padding = _compact ? Metrics::CompactPadding : Metrics::Padding;
    const qreal rightPadding = _compact         ? Metrics::CompactPadding
                               : _data.hasCover ? width * Metrics::CoverRatio + Metrics::Padding
                                                : Metrics::RailSpace;
    const qreal available = qMax(1.0, width - padding - rightPadding);
    qreal y = padding;
    if (_data.hasCover && _compact)
    {
        const qreal coverWidth = qMax(1, width - Metrics::CompactInsets);
        result.cover =
            QRectF(Metrics::CompactPadding, Metrics::CompactPadding, coverWidth, coverWidth / Metrics::CompactAspect);
        y = result.cover.bottom() + padding;
    }
    const bool badge = _data.pinned || _data.encrypted;
    qreal titleX = padding;
    if (!_compact)
    {
        result.accent = QRectF(padding, y + Metrics::AccentTop, Metrics::AccentWidth, Metrics::AccentHeight);
        titleX += Metrics::AccentAdvance;
    }
    if (badge)
    {
        result.badge = QRectF(titleX, y + Metrics::BadgeTop, Metrics::BadgeSize, Metrics::BadgeSize);
        titleX += Metrics::BadgeAdvance;
    }
    const int arrowSize = _compact ? Metrics::CompactArrow : Metrics::Arrow;
    const qreal titleWidth = qMax(1.0, padding + available - titleX - arrowSize - Metrics::ArrowGap);
    // Shirone 的 600 字重由浏览器基于 Outfit Regular 合成；Qt 从 Bold 起合成。
    auto titleFont = UiFont::make(Metrics::TitleFont, Metrics::TitleWeight);
    titleFont.setStyleName(UiMetrics::Font::RegularStyle);
    result.title = wrapText(_data.title, titleFont, QRectF(titleX, y, titleWidth, 0),
                            Metrics::TitleFont * Metrics::TitleLineHeight, this);
    qreal titleTextWidth = 0;
    const QFontMetricsF titleMetrics(result.title.font, this);
    for (const auto &line: result.title.lines)
        titleTextWidth = qMax(titleTextWidth, titleMetrics.horizontalAdvance(line));
    result.arrow =
        QRectF(titleX + qMin(titleWidth, titleTextWidth) + Metrics::ArrowGap,
               y + (qMax(Metrics::MinTitleHeight, result.title.rect.height()) - arrowSize) / 2, arrowSize, arrowSize);
    y += qMax(Metrics::MinTitleHeight, result.title.rect.height()) + Metrics::TitleGap;

    const QFont metaFont = UiFont::make(Metrics::MetaFont, Metrics::MetaWeight);
    const QFontMetricsF metaMetrics(metaFont, this);
    const qreal metaRowHeight = qMax(Metrics::MinMetaHeight, metaMetrics.height());
    QList<MetaItem> items;
    if (!_data.date.isEmpty())
        items.append({.icon = SvgIcon::Kind::Calendar, .text = _data.date, .rect = {}});
    if (!_data.category.isEmpty())
        items.append({.icon = SvgIcon::Kind::Book, .text = _data.category, .rect = {}});
    if (!_data.wordCount.isEmpty())
        items.append({.icon = SvgIcon::Kind::Article, .text = _data.wordCount, .rect = {}});
    qreal x = padding;
    for (auto item: items)
    {
        const qreal itemWidth =
            qMin(available, Metrics::MetaReserved + qCeil(metaMetrics.horizontalAdvance(item.text)));
        if (x > padding && x + itemWidth > padding + available)
        {
            x = padding;
            y += metaRowHeight + Metrics::MetaRowGap;
        }
        item.rect = QRectF(x, y, itemWidth, metaRowHeight);
        result.meta.append(item);
        x += itemWidth + Metrics::MetaColumnGap;
    }
    if (!items.isEmpty())
        y += metaRowHeight;
    if (!_data.description.isEmpty())
    {
        y += Metrics::DescriptionGap;
        result.description =
            wrapText(_data.description, UiFont::make(Metrics::DescriptionFont), QRectF(padding, y, available, 0),
                     Metrics::DescriptionFont * Metrics::DescriptionLineHeight, this, Metrics::DescriptionLines);
        y += result.description.rect.height();
    }
    if (!_data.tags.isEmpty())
        y += Metrics::TagsTop;
    x = padding;
    const QFontMetricsF tagMetrics(UiFont::make(Metrics::TagFont, Metrics::TagWeight), this);
    const qreal tagHeight = qMax(Metrics::MinTagHeight, tagMetrics.height() + Metrics::TagVerticalSpace);
    for (const auto &tag: _data.tags)
    {
        const QString text = "# " + tag;
        const qreal tagWidth = qMin(available, qCeil(tagMetrics.horizontalAdvance(text)) + Metrics::TagHorizontalSpace);
        if (x > padding && x + tagWidth > padding + available)
        {
            x = padding;
            y += tagHeight + Metrics::TagRowGap;
        }
        result.tags.append({text, QRectF(x, y, tagWidth, tagHeight)});
        x += tagWidth + Metrics::TagColumnGap;
    }
    if (!result.tags.isEmpty())
        y += tagHeight;
    result.height = qCeil(y + (_compact ? Metrics::CompactBottom : Metrics::Bottom));
    if (!_compact)
    {
        if (_data.hasCover)
            result.cover = QRectF(width * Metrics::CoverStart - Metrics::CoverInset, Metrics::CoverInset,
                                  width * Metrics::CoverRatio, result.height - Metrics::CoverInsets);
        else
            result.rail = QRectF(width - Metrics::RailOffset, Metrics::RailInset, Metrics::RailWidth,
                                 result.height - Metrics::RailInsets);
    }
    return result;
}

void PostCard::updateLayout()
{
    // 列表保留全部文章的控件，排版结果只为当前页保留。
    auto layout = calculateLayout(width());
    const auto height = layout.height;
    const auto coverSize = layout.cover.size().toSize();
    _layout = isVisible() ? std::make_unique<Layout>(std::move(layout)) : nullptr;
    emit appearanceChanged();
    // 滚动页面必须为完整内容分配高度，禁止列布局把卡片压缩到 sizeHint 以下。
    setFixedHeight(height);
    _cover.rebuild(coverSize, devicePixelRatioF());
    updateGeometry();
    update();
}

void PostCard::requestCover()
{
    if (!_data.hasCover || _data.coverUrl.isEmpty() || _coverRequest)
        return;

    // 每次显示使用独立上下文。同一地址再次请求时，上一轮的解码结果也不会串入。
    auto &resources = AppResources::instance();
    _coverRequest = new QObject(this);
    connect(&resources, &AppResources::pixmapReady, _coverRequest,
            [this](QObject *requester, const QUrl &, const QPixmap &image) {
                if (requester == _coverRequest)
                    setCover(image);
            });
    resources.requestImage(_data.coverUrl, _coverRequest);
}

void PostCard::releaseCover()
{
    delete _coverRequest;
    _coverRequest = nullptr;
    _cover.setSource({});
}
