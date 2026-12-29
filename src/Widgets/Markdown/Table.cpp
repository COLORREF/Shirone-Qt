#include "Table.h"
#include "NotePopup.h"
#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>

namespace Markdown
{
    using namespace Metrics;

    Table::Table(const QJsonObject &block, QWidget *parent) :
        QWidget(parent),
        _rows(block["rows"].toArray()),
        _align(block["align"].toArray()),
        _scroll(new QScrollBar(Qt::Horizontal, this))
    {
        setMouseTracking(true);
        connect(_scroll, &QScrollBar::valueChanged, this, [this] { update(); });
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
        int extra = width;
        for (int w: widths)
            extra -= w;
        for (int i = 0; i < columns && extra > 0; ++i)
        {
            const int share = extra / (columns - i);
            widths[i] += share;
            extra -= share;
        }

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
                cell.text.layout(widths[col] - Gap * 2, align == "center"  ? Qt::AlignHCenter
                                                        : align == "right" ? Qt::AlignRight
                                                                           : Qt::AlignLeft);
                x += widths[col];
                rowHeight = qMax(rowHeight, cell.text.height());
            }
            _tableWidth = x;
            y += rowHeight + 2 * padding + 1;
            _edges.append(y);
        }
        _scroll->setRange(0, qMax(0, _tableWidth - width));
        _scroll->setPageStep(width);
        _scroll->setGeometry(0, y, width, Small);
        _scroll->setStyleSheet(
            QString(
                "QScrollBar{background:transparent} QScrollBar::handle{background:%1;border-radius:4px;min-width:24px} "
                "QScrollBar::add-line,QScrollBar::sub-line{width:0}")
                .arg(style.outline.name()));
        _scroll->setVisible(_tableWidth > width);
        update();
        return y + (_tableWidth > width ? Small : 0);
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
        p.setClipping(false);
        p.drawPath(path);
        for (const auto &cell: _cells)
        {
            p.setPen(cell.position.y() < _edges.first() ? _style.text : _style.muted);
            cell.text.paint(p, _style, cell.position - QPoint(_scroll->value(), 0));
        }
    }

    const InlineText::Span *Table::hit(QPoint point) const
    {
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
        if (dx && _scroll->maximum())
            _scroll->setValue(_scroll->value() - dx);
        else
            event->ignore();
    }
} // namespace Markdown
