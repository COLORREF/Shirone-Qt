#pragma once

#include "InlineText.h"
#include <QPointer>
#include <QWidget>

class QAbstractButton;
class QScrollBar;
namespace Markdown
{
    class TableDialog;

    class Table final : public QWidget
    {
        Q_OBJECT
    public:
        explicit Table(const QJsonObject &block, QWidget *parent);
        int arrange(int width, const Style &style);
        void setPreviewImage(const QString &url, const QImage &image, const QByteArray &animation);
        void collectAnchors(QHash<QString, int> &anchors, int top) const;

    signals:
        void imageRequested(const QString &url, QObject *request);
        void heightChanged();
        void linkActivated(const QString &href);

    protected:
        void paintEvent(QPaintEvent *) override;
        void mouseMoveEvent(QMouseEvent *event) override;
        void mouseReleaseEvent(QMouseEvent *event) override;
        void wheelEvent(QWheelEvent *event) override;
        void hideEvent(QHideEvent *) override;
        void keyPressEvent(QKeyEvent *event) override;

    private:
        friend class TableDialog;
        Table(const QJsonArray &rows, const QJsonArray &align, QWidget *parent);
        struct Part
        {
            InlineText text;
            int indent;
            bool bullet, pre;
            QString number;
            QPoint position;
            QRect background;
        };
        struct Cell
        {
            QList<Part> parts;
            int row, column, rows, columns;
            bool header;
            Qt::Alignment alignment;
            QRect bounds;
            int idealWidth = 0, minimumWidth = 0, height = 0, firstLine = 0;
            bool hasBlocks() const;
            void layout(int width, bool wrap, const Style &style);
            void paint(QPainter &p, const Style &style, QPoint offset) const;
        };
        void prepareCell(Cell &cell, const QJsonArray &spans, int width, int &itemIndex);
        const InlineText::Span *hit(QPoint position) const;
        QJsonArray _rows, _align;
        QList<Cell> _cells;
        QList<InlineItems> _items;
        void createItems(const QJsonArray &spans);
        void placeItems();
        int _tableHeight = 0;
        Style _style;
        QScrollBar *_scroll = nullptr;
        QAbstractButton *_expand = nullptr;
        QPointer<TableDialog> _dialog;
        int _tableWidth = 0;
    };
} // namespace Markdown
