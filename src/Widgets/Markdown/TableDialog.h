#pragma once

#include "MediaControls.h"

class QScrollArea;

namespace Markdown
{
    class Table;

    class TableDialog final : public MediaOverlay
    {
    public:
        explicit TableDialog(Table *owner);
        void setStyle(const Style &style);

    private:
        void resizeEvent(QResizeEvent *) override;
        void mousePressEvent(QMouseEvent *event) override;
        void paintEvent(QPaintEvent *) override;
        void arrange();

        Style _style;
        QRect _panel;
        QScrollArea *_area;
        Table *_table;
        MediaButton *_close;
    };
} // namespace Markdown
