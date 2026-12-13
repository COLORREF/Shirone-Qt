#include "SvgIcon.h"
#include <QFile>
#include <QDebug>
#include <QPainter>
#include <QPixmapCache>
#include <QSvgRenderer>
#include <QtMath>
#include <array>

namespace
{
    constexpr std::array IconPaths = {
        "MaterialSymbols/article-outline-rounded",
        "MaterialSymbols/forum-outline-rounded",
        "MaterialSymbols/folder-outline-rounded",
        "MaterialSymbols/tag-rounded",
        "MaterialSymbols/book-2-outline-rounded",
        "MaterialSymbols/auto-stories-outline-rounded",
        "MaterialSymbols/edit-note-outline-rounded",
        "MaterialSymbols/calendar-today-outline-rounded",
        "MaterialSymbols/calendar-month-outline-rounded",
        "MaterialSymbols/update-rounded",
        "MaterialSymbols/chevron-right-rounded",
        "MaterialSymbols/chevron-left-rounded",
        "MaterialSymbols/keep-rounded",
        "MaterialSymbols/lock-rounded",
        "MaterialSymbols/play-arrow-rounded",
        "MaterialSymbols/pause-rounded",
        "MaterialSymbols/skip-previous-rounded",
        "MaterialSymbols/skip-next-rounded",
        "MaterialSymbols/repeat-rounded",
        "MaterialSymbols/queue-music-rounded",
        "MaterialSymbols/volume-up-rounded",
        "MaterialSymbols/volume-off-rounded",
        "MaterialSymbols/close-rounded",
        "MaterialSymbols/arrow-outward-rounded",
        "MaterialSymbols/home",
        "FontAwesomeBrands/x-twitter",
        "FontAwesomeBrands/steam",
        "FontAwesomeBrands/github",
    };
    static_assert(IconPaths.size() == static_cast<int>(SvgIcon::Kind::Count));
} // namespace

QString SvgIcon::resourcePath(Kind icon)
{
    return QStringLiteral(":/icons/%1.svg").arg(QLatin1String(IconPaths[static_cast<int>(icon)]));
}

void SvgIcon::paint(QPainter &painter, Kind icon, const QRectF &rect, QColor color)
{
    if (rect.isEmpty())
        return;
    const qreal dpr = painter.device()->devicePixelRatioF();
    const QSize pixels(qCeil(rect.width() * dpr), qCeil(rect.height() * dpr));
    const QString path = resourcePath(icon);
    const QString rgb = color.name(QColor::HexRgb);
    const QString key = QStringLiteral("shirone-svg:%1:%2x%3:%4:%5")
                            .arg(path)
                            .arg(pixels.width())
                            .arg(pixels.height())
                            .arg(dpr)
                            .arg(rgb);
    QPixmap pixmap;
    if (!QPixmapCache::find(key, &pixmap))
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
        {
            qWarning() << "无法读取 SVG 图标:" << path;
            return;
        }
        QByteArray svg = file.readAll();
        svg.replace("currentColor", rgb.toUtf8());
        QSvgRenderer renderer(svg);
        if (!renderer.isValid())
        {
            qWarning() << "无效的 SVG 图标:" << path;
            return;
        }
        pixmap = QPixmap(pixels);
        pixmap.setDevicePixelRatio(dpr);
        pixmap.fill(Qt::transparent);
        QPainter iconPainter(&pixmap);
        renderer.render(&iconPainter, QRectF(QPointF(), QSizeF(pixels) / dpr));
        iconPainter.end();
        QPixmapCache::insert(key, pixmap);
    }
    painter.save();
    painter.setOpacity(painter.opacity() * color.alphaF());
    painter.drawPixmap(rect, pixmap, QRectF(pixmap.rect()));
    painter.restore();
}
