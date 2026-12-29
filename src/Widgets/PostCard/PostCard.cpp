#include "Core/Defs.h"
#include "PostCard.h"
#include "Core/SizeManager/Interaction.h"
#include "PostCover.h"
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

    // 模拟 text-wrap: balance。仅多行标题需要寻找保持行数的最小排版宽度。
    TextBlock wrapTitle(const QString &text, const QFont &font, QRectF rect, const QPaintDevice *device)
    {
        const auto measure = [&] {
            return wrapText(text, font, rect, Metrics::TitleFont * Metrics::TitleLineHeight, device);
        };
        auto result = measure();
        if (result.lines.size() <= 1)
            return result;
        int low = 1, high = qCeil(rect.width());
        while (low < high)
        {
            const int mid = (low + high) / 2;
            rect.setWidth(mid);
            auto candidate = measure();
            if (candidate.lines.size() > result.lines.size())
                low = mid + 1;
            else
            {
                high = mid;
                result = std::move(candidate);
            }
        }
        return result;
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

} // namespace

class PostCard::PostLink final : public QAbstractButton
{
public:
    PostLink(const QString &name, bool tag, QWidget *parent) :
        QAbstractButton(parent),
        _tag(tag)
    {
        setText(tag ? "# " + name : name);
        setAccessibleName((tag ? "标签 " : "分类 ") + name);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setAttribute(Qt::WA_Hover);
        setFont(tag ? UiFont::make(Metrics::TagFont, Metrics::TagWeight)
                    : UiFont::make(Metrics::MetaFont, Metrics::MetaWeight));
    }

    QSizeF tagSize(qreal available) const
    {
        const QFontMetricsF metrics(font(), this);
        const int natural = qCeil(metrics.horizontalAdvance(text()));
        const int limit = qMax(1, qFloor(available - Metrics::TagHorizontalSpace));
        const int width = qMin(natural, limit);
        const auto height = natural <= limit
                                ? metrics.height()
                                : metrics.boundingRect(QRectF(0, 0, width, 0), Qt::TextWrapAnywhere, text()).height();
        return {qMin(available, Interaction::target(width + Metrics::TagHorizontalSpace)),
                qMax(Interaction::target(Metrics::MinTagHeight), qreal(qCeil(height) + Metrics::TagVerticalSpace))};
    }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            return click();
        QAbstractButton::keyPressEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        const auto &colors = Palette::instance();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto ink = colors[ColorRole::Primary];
        if (_tag)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(colors[isDown()       ? ColorRole::BtnRegularBgActive
                              : underMouse() ? ColorRole::BtnRegularBgHover
                                             : ColorRole::BtnRegularBg]);
            p.drawRoundedRect(rect(), Metrics::TagRadius, Metrics::TagRadius);
            p.setPen(colors[ColorRole::BtnContent]);
            const auto area = rect().adjusted(Metrics::TagInset, 0, -Metrics::TagInset, 0);
            const bool wrap = QFontMetricsF(font(), this).horizontalAdvance(text()) > area.width();
            p.drawText(area.translated(underMouse() ? Metrics::TagShift : 0, 0),
                       Qt::AlignVCenter | (wrap ? Qt::TextWrapAnywhere : Qt::TextSingleLine), text());
        }
        else
        {
            p.setPen(underMouse() ? ink : colors[ColorRole::OnSurfaceVariant]);
            p.drawText(rect(), Qt::AlignVCenter, fontMetrics().elidedText(text(), Qt::ElideRight, width()));
        }
        if (hasFocus())
        {
            p.setPen(QPen(ink, Metrics::FocusWidth));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(rect(), Metrics::FocusRadius, Metrics::FocusRadius);
        }
    }

private:
    bool _tag;
};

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
    QRectF titleLink;
    QRectF category;
    QList<QRectF> tags;
};

PostCard::~PostCard() = default;

PostCard::PostCard(const PostCardData &data, QWidget *parent) :
    ShironeCard(parent),
    _data(data),
    _cover(new PostCover(this))
{
    setBorderVisible(false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setMinimumWidth(0);
    setMouseTracking(true);
    setFocusPolicy(Qt::TabFocus);
    connect(_cover, &QAbstractButton::clicked, this, [this] { emit activated(_data.id); });
    connect(&_arrow, &UiMotion::valueChanged, this, [this](const QVariant &frame) {
        _shift = frame.toReal();
        if (_layout && !_layout->arrow.isEmpty())
            update(_layout->arrow.adjusted(0, 0, Metrics::ArrowShift, 0).toAlignedRect());
    });
    setAccessibleName(_data.title);
    createLinks();
    updateLayout();
}

void PostCard::setData(const PostCardData &data)
{
    const bool changed = data.id != _data.id || data.hasCover != _data.hasCover || data.coverUrl != _data.coverUrl;
    _data = data;
    setAccessibleName(_data.title);
    createLinks();
    if (changed)
    {
        releaseCover();
        if (isVisible())
            requestCover();
    }
    updateLayout();
}

void PostCard::createLinks()
{
    delete _category;
    _category = nullptr;
    if (!_data.category.name.isEmpty())
    {
        _category = new PostLink(_data.category.name, false, this);
        connect(_category, &QAbstractButton::clicked, this, [this] { emit categoryRequested(_data.category.id); });
        _category->show();
    }
    qDeleteAll(_tags);
    _tags.clear();
    for (const auto &tag: _data.tags)
    {
        auto *link = new PostLink(tag.name, true, this);
        connect(link, &QAbstractButton::clicked, this, [this, id = tag.id] { emit tagRequested(id); });
        _tags.append(link);
        link->show();
    }
}

void PostCard::setCover(const QPixmap &cover)
{
    _cover->setSource(cover.toImage(), cover.isNull());
    emit appearanceChanged();
}

void PostCard::clearCover()
{
    _cover->setSource({});
    emit appearanceChanged();
}

void PostCard::setMode(Mode mode)
{
    if (_mode == mode)
        return;
    _mode = mode;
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

bool PostCard::articleTarget(QPoint point) const
{
    return _layout && (_layout->titleLink.contains(point) || _layout->rail.contains(point));
}

void PostCard::mouseMoveEvent(QMouseEvent *event)
{
    setCursor(articleTarget(event->pos()) ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

void PostCard::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && articleTarget(event->pos()))
        _pressed = true;
    else
        ShironeCard::mousePressEvent(event);
}

void PostCard::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !_pressed)
        return ShironeCard::mouseReleaseEvent(event);
    _pressed = false;
    if (articleTarget(event->pos()))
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
            painter.setPen(QPen(colors[ColorRole::CardBg], Metrics::LockBorder));
            painter.setBrush(colors[ColorRole::TertiaryContainer]);
            painter.drawEllipse(lock);
            SvgIcon::paint(
                painter, SvgIcon::Kind::Lock,
                lock.adjusted(Metrics::LockInset, Metrics::LockInset, -Metrics::LockInset, -Metrics::LockInset),
                colors[ColorRole::OnTertiaryContainer]);
        }
    }
    drawTextBlock(painter, layout.title,
                  colors[underMouse() || hasFocus() ? ColorRole::Primary : ColorRole::OnSurface]);
    if (!layout.arrow.isEmpty())
        SvgIcon::paint(painter, SvgIcon::Kind::Chevron, layout.arrow.translated(_shift, 0), colors[ColorRole::Primary]);
    if (hasFocus())
    {
        constexpr int d = Metrics::FocusInset;
        painter.setPen(QPen(colors[ColorRole::Primary], Metrics::FocusWidth));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(layout.titleLink.adjusted(-d, -d, d, d), Metrics::FocusRadius, Metrics::FocusRadius);
    }
    const int side = _mode == Mode::Grid ? Metrics::GridMetaBadge : Metrics::MetaBadge;
    const int inset = _mode == Mode::Grid ? Metrics::GridMetaInset : Metrics::MetaInset;
    painter.setFont(UiFont::make(Metrics::MetaFont, Metrics::MetaWeight));
    for (const auto &item: layout.meta)
    {
        const QRectF badge(item.rect.left(), item.rect.center().y() - side / 2., side, side);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors[ColorRole::BtnRegularBg]);
        painter.drawRoundedRect(badge, Metrics::MetaRadius, Metrics::MetaRadius);
        SvgIcon::paint(painter, item.icon, badge.adjusted(inset, inset, -inset, -inset), colors[ColorRole::BtnContent]);
        if (item.icon == SvgIcon::Kind::Book)
            continue;
        painter.setPen(colors[ColorRole::OnSurfaceVariant]);
        const QRectF textRect = item.rect.adjusted(side + Metrics::MetaGap, 0, 0, 0);
        painter.drawText(textRect, Qt::AlignVCenter,
                         QFontMetricsF(painter.font(), this).elidedText(item.text, Qt::ElideRight, textRect.width()));
    }
    drawTextBlock(painter, layout.description, colors[ColorRole::OnSurfaceVariant]);
    if (!layout.rail.isEmpty())
    {
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors[underMouse() ? ColorRole::BtnRegularBgHover : ColorRole::BtnRegularBg]);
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
    updateLayout();
    requestCover();
}

void PostCard::hideEvent(QHideEvent *event)
{
    _pressed = false;
    _arrow.stop();
    _shift = 0;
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
    if (event->type() == QEvent::Enter || event->type() == QEvent::Leave || event->type() == QEvent::FocusIn ||
        event->type() == QEvent::FocusOut)
    {
        if (_mode != Mode::Grid && (event->type() == QEvent::Enter || event->type() == QEvent::Leave))
            _arrow.play(_shift, underMouse() ? Metrics::ArrowShift : 0);
        emit appearanceChanged();
        update();
    }
    return handled;
}

PostCard::Layout PostCard::calculateLayout(int width) const
{
    Layout result;
    result.width = width;
    const bool grid = _mode == Mode::Grid, compact = _mode == Mode::Compact;
    const int padding = grid ? Metrics::GridPadding : compact ? Metrics::CompactPadding : Metrics::Padding;
    const int coverWidth = qRound(width * Metrics::CoverRatio);
    const bool sideCover = _data.hasCover && _mode == Mode::List;
    const int reserved = coverWidth + Metrics::CoverGap;
    const qreal left = sideCover && _data.coverLeft ? reserved : padding;
    const qreal right = sideCover && !_data.coverLeft ? reserved
                        : !_data.hasCover && !compact ? Metrics::RailSpace
                                                      : padding;
    const qreal available = qMax(1., width - left - right);
    qreal y = padding;
    if (_data.hasCover && !sideCover)
    {
        result.cover = QRectF(0, 0, width, qRound(width / (grid ? Metrics::GridAspect : Metrics::CompactAspect)));
        y += result.cover.height();
    }
    const bool badge = _data.pinned || _data.encrypted;
    const qreal titleX = left + (compact ? 0 : Metrics::AccentAdvance) + (badge ? Metrics::BadgeAdvance : 0);
    const int arrowSize = compact ? Metrics::CompactArrow : Metrics::Arrow;
    const qreal titleWidth = qMax(1., left + available - titleX - (grid ? 0 : arrowSize + Metrics::ArrowGap));
    // Shirone 的 600 字重由浏览器基于 Outfit Regular 合成；Qt 从 Bold 起合成。
    auto titleFont = UiFont::make(Metrics::TitleFont, Metrics::TitleWeight);
    titleFont.setStyleName(UiMetrics::Font::RegularStyle);
    result.title = wrapTitle(_data.title, titleFont, QRectF(titleX, y, titleWidth, 0), this);
    qreal titleTextWidth = 0;
    const QFontMetricsF titleMetrics(result.title.font, this);
    for (const auto &line: result.title.lines)
        titleTextWidth = qMax(titleTextWidth, titleMetrics.horizontalAdvance(line));
    const qreal titleHeight = qMax(Interaction::target(Metrics::MinTitleHeight), result.title.rect.height());
    const qreal center = y + titleHeight / 2;
    result.titleLink = QRectF(left, y, available, titleHeight);
    result.title.rect.moveTop(center - result.title.rect.height() / 2);
    if (!compact)
        result.accent = QRectF(left, center - Metrics::AccentHeight / 2, Metrics::AccentWidth, Metrics::AccentHeight);
    if (badge)
        result.badge = QRectF(titleX - Metrics::BadgeAdvance, center - Metrics::BadgeSize / 2, Metrics::BadgeSize,
                              Metrics::BadgeSize);
    if (!grid)
        result.arrow = QRectF(titleX + qMin(titleWidth, titleTextWidth) + Metrics::ArrowGap, center - arrowSize / 2,
                              arrowSize, arrowSize);
    y += titleHeight;

    const QFont metaFont = UiFont::make(Metrics::MetaFont, Metrics::MetaWeight);
    const QFontMetricsF metaMetrics(metaFont, this);
    const qreal side = grid ? Metrics::GridMetaBadge : Metrics::MetaBadge;
    const qreal metaRowHeight = Interaction::target(qMax(side, metaMetrics.height()));
    const qreal metaOffset = side + Metrics::MetaGap;
    QList<MetaItem> items;
    if (!_data.date.isEmpty())
        items.append({.icon = SvgIcon::Kind::Calendar, .text = _data.date, .rect = {}});
    if (!_data.category.name.isEmpty())
        items.append({.icon = SvgIcon::Kind::Book, .text = _data.category.name, .rect = {}});
    if (!_data.wordCount.isEmpty())
        items.append({.icon = SvgIcon::Kind::Article, .text = _data.wordCount, .rect = {}});
    if (!items.isEmpty())
        y += Metrics::TitleGap;
    qreal x = left;
    for (auto item: items)
    {
        const int textWidth = qCeil(metaMetrics.horizontalAdvance(item.text));
        const qreal itemWidth = qMin(
            available, metaOffset + (item.icon == SvgIcon::Kind::Book ? Interaction::target(textWidth) : textWidth));
        if (x > left && x + itemWidth > left + available)
        {
            x = left;
            y += metaRowHeight + Metrics::MetaRowGap;
        }
        item.rect = QRectF(x, y, itemWidth, metaRowHeight);
        if (item.icon == SvgIcon::Kind::Book)
            result.category = item.rect.adjusted(metaOffset, 0, 0, 0);
        result.meta.append(item);
        x += itemWidth + Metrics::MetaColumnGap;
    }
    if (!items.isEmpty())
        y += metaRowHeight;
    if (!_data.description.isEmpty())
    {
        y += Metrics::DescriptionGap;
        result.description =
            wrapText(_data.description, UiFont::make(Metrics::DescriptionFont), QRectF(left, y, available, 0),
                     Metrics::DescriptionFont * Metrics::DescriptionLineHeight, this, Metrics::DescriptionLines);
        y += result.description.rect.height();
    }
    if (!_data.tags.isEmpty())
        y += Metrics::TagsTop;
    x = left;
    qreal rowHeight = 0;
    for (const auto *tag: _tags)
    {
        const auto size = tag->tagSize(available);
        if (x > left && x + size.width() > left + available)
        {
            x = left;
            y += rowHeight + Metrics::TagRowGap;
            rowHeight = 0;
        }
        result.tags.append(QRectF(QPointF(x, y), size));
        rowHeight = qMax(rowHeight, size.height());
        x += size.width() + Metrics::TagColumnGap;
    }
    result.height = qCeil(y + rowHeight + (compact ? Metrics::CompactPadding : Metrics::Bottom));
    if (sideCover)
        result.cover = QRectF(_data.coverLeft ? 0 : width - coverWidth, 0, coverWidth, result.height);
    else if (!_data.hasCover && !compact)
        result.rail = QRectF(width - Metrics::RailOffset, Metrics::RailInset, Metrics::RailWidth,
                             result.height - Metrics::RailInsets);
    return result;
}

void PostCard::updateLayout()
{
    // 列表保留全部文章的控件，排版结果只为当前页保留。
    auto layout = calculateLayout(width());
    const auto height = layout.height;
    _cover->setVisible(_data.hasCover);
    if (_data.hasCover)
    {
        const auto edge = _mode != Mode::List ? PostCover::Edge::Top
                          : _data.coverLeft   ? PostCover::Edge::Left
                                              : PostCover::Edge::Right;
        _cover->place(layout.cover.toRect(), edge, cornerRadius());
    }
    if (_category)
        _category->setGeometry(layout.category.toRect());
    for (int i = 0; i < _tags.size(); ++i)
        _tags[i]->setGeometry(layout.tags[i].toRect());
    _layout = isVisible() ? std::make_unique<Layout>(std::move(layout)) : nullptr;
    emit appearanceChanged();
    // 滚动页面必须为完整内容分配高度，禁止列布局把卡片压缩到 sizeHint 以下。
    setFixedHeight(height);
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
    _cover->setSource({});
}
