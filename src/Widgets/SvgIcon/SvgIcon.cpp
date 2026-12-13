#include "Core/Defs.h"
#include "SvgIcon.h"
#include <QFile>
#include <QDebug>
#include <QPainter>
#include <QPixmapCache>
#include <QSvgRenderer>
#include <QtMath>

QString SvgIcon::resourcePath(Kind icon)
{
    return QStringLiteral(":/icons/%1.svg").arg(QLatin1String(UiMetrics::IconPaths[static_cast<int>(icon)]));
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
