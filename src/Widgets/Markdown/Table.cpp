#include "Table.h"
#include "Gallery.h"
#include "Lightbox.h"
#include "NotePopup.h"
#include "TableDialog.h"
#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <algorithm>
#include <numeric>

namespace Markdown
{
    using namespace Metrics;
    namespace
    {
        constexpr int ExpandSize = 32, IconSize = 20;
        constexpr qreal MinColumnRem = 5.5;

        class ExpandButton final : public QAbstractButton
        {
        public:
            ExpandButton(Table *table, const Style &style) :
                QAbstractButton(table),
                _style(style)
            {
                setToolTip(tr("放大表格"));
                setAccessibleName(toolTip());
                setFocusPolicy(Qt::StrongFocus);
                setCursor(Qt::PointingHandCursor);
                setAttribute(Qt::WA_Hover);
            }

        private:
            void paintEvent(QPaintEvent *) override
            {
                if (!_style.touchTarget && !parentWidget()->underMouse() && !hasFocus())
                    return;
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                const auto ink = _style.onSecondaryContainer;
                p.setPen(hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange) ? QPen(_style.primary, 2)
                                                                                 : QPen(Qt::NoPen));
                p.setBrush(_style.secondaryContainer);
                p.drawEllipse(rect().adjusted(1, 1, -1, -1));
                if (underMouse() || isDown())
                {
                    auto layer = ink;
                    layer.setAlphaF(isDown() ? .12 : .08);
                    p.setBrush(layer);
                    p.drawEllipse(rect().adjusted(1, 1, -1, -1));
                }
                QRectF icon(0, 0, IconSize, IconSize);
                icon.moveCenter(QRectF(rect()).center());
                _style.icon(p, Icon::Fullscreen, icon, ink);
            }
            const Style &_style;
        };

        // 弹窗优先保留短列的自然宽度，让较长的列平分剩余空间。列数过多时仍可横向滚动。
        void fitColumns(QList<int> &widths, int width, int minimum, bool proportional)
        {
            if (minimum)
            {
                QList<int> order(widths.size());
                std::iota(order.begin(), order.end(), 0);
                std::sort(order.begin(), order.end(), [&](int a, int b) { return widths[a] < widths[b]; });
                int count = widths.size();
                int available = width;
                for (int col: order)
                {
                    widths[col] = qMax(minimum, qMin(widths[col], available / count));
                    available -= widths[col];
                    --count;
                }
            }
            int total = std::accumulate(widths.cbegin(), widths.cend(), 0);
            int extra = width - total;
            for (int i = 0; i < widths.size() && extra > 0; ++i)
            {
                const int share =
                    proportional && total ? qRound(qreal(extra) * widths[i] / total) : extra / (widths.size() - i);
                total -= widths[i];
                widths[i] += share;
                extra -= share;
            }
        }
    } // namespace

    Table::Table(const QJsonArray &rows, const QJsonArray &align, QWidget *parent) :
        QWidget(parent),
        _rows(rows),
        _align(align)
    {
        setMouseTracking(true);
    }

    Table::Table(const QJsonObject &block, QWidget *parent) :
        Table(block["rows"].toArray(), block["align"].toArray(), parent)
    {
        setAttribute(Qt::WA_Hover);
        _scroll = new QScrollBar(Qt::Horizontal, this);
        _expand = new ExpandButton(this, _style);
        connect(_scroll, &QScrollBar::valueChanged, this, [this] {
            placeItems();
            update();
        });
        connect(_expand, &QAbstractButton::clicked, this, [this] {
            if (!_dialog)
                _dialog = new TableDialog(this);
        });
    }

    int Table::arrange(int width, const Style &style)
    {
        _style = style;
        _cells.clear();
        const int columns = _rows.first().toArray().size();
        QList<int> widths(columns, 0);
        int itemIndex = 0;
        bool hasBlocks = false;
        for (int row = 0; row < _rows.size(); ++row)
        {
            const auto cells = _rows[row].toArray();
            for (int col = 0; col < columns; ++col)
            {
                const auto data = cells.at(col);
                if (data.isNull())
                    continue;
                const auto meta = data.toObject();
                const auto spans = data.isArray() ? data.toArray() : meta["spans"].toArray();
                const bool header = meta["header"].toBool(row == 0);
                const auto align = meta["align"].toString(_align.at(col).toString());
                const auto alignment = align == "center"  ? Qt::AlignHCenter
                                       : align == "right" ? Qt::AlignRight
                                                          : Qt::AlignLeft;
                const int down = qBound(1, meta["rowspan"].toInt(1), int(_rows.size()) - row);
                const int across = qBound(1, meta["colspan"].toInt(1), columns - col);
                Cell cell{{}, row, col, down, across, header, alignment, {}};
                prepareCell(cell, spans, width, itemIndex);
                hasBlocks |= cell.hasBlocks();
                _cells.append(std::move(cell));
            }
        }
        // 先满足普通单元格的自然尺寸，再把合并格缺少的空间分摊给覆盖的行或列。
        const auto distribute = [](QList<int> &sizes, int first, int count, int wanted) {
            for (int i = 0; i < count; ++i)
                wanted -= sizes[first + i];
            for (int i = 0; wanted > 0 && i < count; ++i)
            {
                int part = wanted / (count - i);
                sizes[first + i] += part;
                wanted -= part;
            }
        };
        for (bool merged: {false, true})
            for (const auto &cell: std::as_const(_cells))
                if ((cell.columns > 1) == merged)
                    distribute(widths, cell.column, cell.columns, cell.idealWidth + Gap * 2);

        const bool preview = !_scroll;
        // 块级内容按自然宽度比例分配剩余空间，避免短列表挤压相邻代码块。
        fitColumns(widths, width, preview ? qRound(MinColumnRem * style.rem) : 0, hasBlocks);
        // 多级缩进和代码块内边距不能参与折行，预览至少为内容留出一个字的位置。
        if (preview && hasBlocks)
            for (const auto &cell: std::as_const(_cells))
                distribute(widths, cell.column, cell.columns, cell.minimumWidth + Gap * 2);
        QList<int> left(columns + 1, 0), heights(_rows.size(), 0);
        std::partial_sum(widths.cbegin(), widths.cend(), left.begin() + 1);
        _tableWidth = left.last();
        // 同一行中的段落、列表和 pre 按首行对齐，合并格仍由覆盖的全部行提供高度。
        QList<int> firstLines(_rows.size(), 0);
        for (auto &cell: _cells)
        {
            cell.layout(left[cell.column + cell.columns] - left[cell.column], preview, style);
            if (cell.rows == 1 && cell.hasBlocks())
                firstLines[cell.row] = qMax(firstLines[cell.row], cell.firstLine);
        }
        for (bool merged: {false, true})
            for (const auto &cell: std::as_const(_cells))
                if ((cell.rows > 1) == merged)
                {
                    const int shift = merged ? 0 : qMax(0, firstLines[cell.row] - cell.firstLine);
                    distribute(heights, cell.row, cell.rows, cell.height + shift);
                }
        QList<int> top(heights.size() + 1, 0);
        std::partial_sum(heights.cbegin(), heights.cend(), top.begin() + 1);
        for (auto &cell: _cells)
        {
            const int x = left[cell.column], y = top[cell.row];
            cell.bounds = {x, y, left[cell.column + cell.columns] - x, top[cell.row + cell.rows] - y};
            const int shift = cell.rows == 1 && firstLines[cell.row] ? qMax(0, firstLines[cell.row] - cell.firstLine)
                                                                     : (cell.bounds.height() - cell.height) / 2;
            for (auto &part: cell.parts)
            {
                part.position += QPoint(x, y + shift);
                part.background.translate(x, y + shift);
            }
        }
        placeItems();
        const int y = _tableHeight = top.last();
        update();
        if (preview)
            return y;
        const bool overflow = _tableWidth > width;
        const int side = qMax(ExpandSize, style.touchTarget);
        _expand->setGeometry(width - side - Small, Small, side, side);
        _expand->setVisible(overflow);
        _expand->raise();
        setFocusPolicy(overflow ? Qt::StrongFocus : Qt::NoFocus);
        _scroll->setRange(0, qMax(0, _tableWidth - width));
        _scroll->setPageStep(width);
        _scroll->setGeometry(0, y, width, Small);
        _scroll->setStyleSheet(
            QString(
                "QScrollBar{background:transparent} QScrollBar::handle{background:%1;border-radius:4px;min-width:24px} "
                "QScrollBar::add-line,QScrollBar::sub-line{width:0}")
                .arg(style.outline.name()));
        _scroll->setVisible(overflow);
        if (_dialog)
            _dialog->setStyle(style);
        return y + (overflow ? Small : 0);
    }

    void Table::createItems(const QJsonArray &spans)
    {
        auto &items = _items.emplaceBack();
        items.create(spans, _style, this);
        for (auto *image: std::as_const(items.images))
        {
            connect(image, &Gallery::imageRequested, this, &Table::imageRequested);
            connect(image, &Gallery::heightChanged, this, &Table::heightChanged);
            connect(image, &Gallery::linkActivated, this, &Table::linkActivated);
            connect(image, &Gallery::activated, this, [this, image](int index) {
                auto *preview = new Lightbox(this, _style, image->photos(), index, 2);
                preview->open(image->previewFrame(index));
            });
        }
    }

    void Table::setPreviewImage(const QString &url, const QImage &image, const QByteArray &animation)
    {
        if (_dialog)
            for (auto *gallery: _dialog->findChildren<Gallery *>())
                gallery->setImage(url, image, animation);
    }

    void Table::placeItems()
    {
        const QPoint offset(_scroll ? _scroll->value() : 0, 0);
        for (const auto &cell: std::as_const(_cells))
            for (const auto &part: cell.parts)
                part.text.place(part.position - offset, _style);
    }

    void Table::collectAnchors(QHash<QString, int> &anchors, int top) const
    {
        for (const auto &cell: _cells)
            for (const auto &part: cell.parts)
                part.text.collectAnchors(anchors, top + part.position.y());
    }

    void Table::paintEvent(QPaintEvent *)
    {
        if (!_tableHeight)
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath path;
        path.addRoundedRect(QRectF(.5, .5, width() - 1, _tableHeight - 1), Radius, Radius);
        p.setClipPath(path);
        const QPoint offset(_scroll ? _scroll->value() : 0, 0);
        for (const auto &cell: std::as_const(_cells))
        {
            const auto rect = cell.bounds.translated(-offset);
            if (cell.header)
                p.fillRect(rect, _style.high);
            p.setPen(_style.outline);
            p.drawLine(rect.bottomLeft(), rect.bottomRight());
            cell.paint(p, _style, offset);
        }
        p.setClipping(false);
        p.setBrush(Qt::NoBrush);
        p.setPen(_style.outline);
        p.drawPath(path);
    }

    const InlineText::Span *Table::hit(QPoint point) const
    {
        if (_scroll)
            point.rx() += _scroll->value();
        for (const auto &cell: _cells)
            for (const auto &part: cell.parts)
                if (auto span = part.text.spanAt(part.text.cursor(point - part.position, true)))
                    return span;
        return nullptr;
    }

    void Table::mouseMoveEvent(QMouseEvent *event)
    {
        auto span = hit(event->pos());
        setCursor(span && (!span->href.isEmpty() || !span->note.isEmpty()) ? Qt::PointingHandCursor : Qt::ArrowCursor);
        setToolTip(span ? (span->tooltip.isEmpty() ? span->href : span->tooltip) : QString());
    }

    void Table::mouseReleaseEvent(QMouseEvent *event)
    {
        auto span = hit(event->pos());
        if (!span || event->button() != Qt::LeftButton)
            return;
        if (!span->note.isEmpty())
        {
            auto *popup = NotePopup::open(this, QRect(event->pos(), QSize(1, 1)), span->note, _style);
            connect(popup, &NotePopup::linkActivated, this, &Table::linkActivated);
        }
        else if (!span->href.isEmpty())
            emit linkActivated(span->href);
    }

    void Table::wheelEvent(QWheelEvent *event)
    {
        const auto delta = event->angleDelta();
        const int dx = event->modifiers().testFlag(Qt::ShiftModifier) ? delta.y() : delta.x();
        if (dx && _scroll && _scroll->maximum())
            _scroll->setValue(_scroll->value() - dx);
        else
            event->ignore();
    }

    void Table::hideEvent(QHideEvent *)
    {
        if (_dialog)
            _dialog->close();
    }

    void Table::keyPressEvent(QKeyEvent *event)
    {
        if (_scroll && (event->key() == Qt::Key_Left || event->key() == Qt::Key_Right))
            _scroll->setValue(_scroll->value() + (event->key() == Qt::Key_Left ? -Gap : Gap));
        else if (_expand && _expand->isVisible() && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter))
            _expand->click();
        else
            event->ignore();
    }
} // namespace Markdown
