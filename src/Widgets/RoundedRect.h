#pragma once
#include <QPainterPath>

namespace UiShape
{
    inline QPainterPath corners(QRectF r, qreal tl, qreal tr, qreal br, qreal bl)
    {
        QPainterPath path;
        path.moveTo(r.left() + tl, r.top());
        path.lineTo(r.right() - tr, r.top());
        path.arcTo(r.right() - 2 * tr, r.top(), 2 * tr, 2 * tr, 90, -90);
        path.lineTo(r.right(), r.bottom() - br);
        path.arcTo(r.right() - 2 * br, r.bottom() - 2 * br, 2 * br, 2 * br, 0, -90);
        path.lineTo(r.left() + bl, r.bottom());
        path.arcTo(r.left(), r.bottom() - 2 * bl, 2 * bl, 2 * bl, -90, -90);
        path.lineTo(r.left(), r.top() + tl);
        path.arcTo(r.left(), r.top(), 2 * tl, 2 * tl, 180, -90);
        path.closeSubpath();
        return path;
    }
} // namespace UiShape
