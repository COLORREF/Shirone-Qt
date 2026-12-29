#include "Table.h"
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
        void fitColumns(QList<int> &widths, int width, int minimum)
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
            int extra = width - std::accumulate(widths.cbegin(), widths.cend(), 0);
            for (int i = 0; i < widths.size() && extra > 0; ++i)
            {
                const int share = extra / (widths.size() - i);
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
        connect(_scroll, &QScrollBar::valueChanged, this, [this] { update(); });
        connect(_expand, &QAbstractButton::clicked, this, [this] {
            if (!_dialog)
                _dialog = new TableDialog(this);
        });
    }

    int Table::arrange(int width, const Style &style)
    {
        _style = style;
        _edges.clear();
        _cells.clear();
        const int columns = _rows.first().toArray().size();
        QList<int> widths(columns, 0);
        for (int row = 0; row < _rows.size(); ++row)
        {
            const auto cells = _rows[row].toArray();
            for (int col = 0; col < columns; ++col)
            {
                InlineText text(cells.at(col).toArray(), style, 0, true, row == 0);
                text.layout(width);
                widths[col] = qMax(widths[col], text.idealWidth() + Gap * 2);
                _cells.append({{}, text});
            }
        }
        const bool preview = !_scroll;
        fitColumns(widths, width, preview ? qRound(MinColumnRem * style.rem) : 0);

        int y = 0;
        for (int row = 0; row < _rows.size(); ++row)
        {
            const int padding = row ? Small : Medium;
            int rowHeight = 0, x = 0;
            for (int col = 0; col < columns; ++col)
            {
                auto &cell = _cells[row * columns + col];
                const auto align = _align.at(col).toString();
                cell.position = {x + Gap, y + padding};
                cell.text.layout(widths[col] - Gap * 2,
                                 align == "center"  ? Qt::AlignHCenter
                                 : align == "right" ? Qt::AlignRight
                                                    : Qt::AlignLeft,
                                 preview);
                x += widths[col];
                rowHeight = qMax(rowHeight, cell.text.height());
            }
            _tableWidth = x;
            y += rowHeight + 2 * padding + 1;
            _edges.append(y);
        }
        update();
        if (preview)
            return y;
        const bool overflow = _tableWidth > width;
        const int side = qMax(ExpandSize, style.touchTarget);
        _expand->setGeometry(width - side - Small, Small, side, side);
        _expand->setVisible(overflow);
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

    void Table::collectAnchors(QHash<QString, int> &anchors, int top) const
    {
        for (const auto &cell: _cells)
            cell.text.collectAnchors(anchors, top + cell.position.y());
    }

    void Table::paintEvent(QPaintEvent *)
    {
        if (_edges.isEmpty())
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath path;
        path.addRoundedRect(QRectF(.5, .5, width() - 1, _edges.last() - 1), Radius, Radius);
        p.setClipPath(path);
        p.fillRect(0, 0, width(), _edges.first(), _style.high);
        p.setPen(_style.outline);
        for (auto edge: _edges)
            p.drawLine(0, edge, width(), edge);
        const QPoint offset(_scroll ? _scroll->value() : 0, 0);
        for (const auto &cell: _cells)
        {
            p.setPen(cell.position.y() < _edges.first() ? _style.text : _style.muted);
            cell.text.paint(p, _style, cell.position - offset);
        }
        p.setClipping(false);
        p.setPen(_style.outline);
        p.drawPath(path);
    }

    const InlineText::Span *Table::hit(QPoint point) const
    {
        if (_scroll)
            point.rx() += _scroll->value();
        for (const auto &cell: _cells)
            if (auto span = cell.text.spanAt(cell.text.cursor(point - cell.position, true)))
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
