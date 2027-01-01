#pragma once

#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/Markdown/Style.h"
#include <QPointer>
#include <QWidget>

class PhotoButton;

namespace Markdown
{
    class Lightbox;
}

class AlbumGallery final : public QWidget
{
    Q_OBJECT
public:
    AlbumGallery(const QVector<Home::MomentImage> &photos, bool masonry, int columns,
                 const ResponsiveLayout::Metrics &metrics, QWidget *parent);

private:
    class Tile;
    void arrange();
    void resizeEvent(QResizeEvent *event) override;
    void hideEvent(QHideEvent *) override;

    QList<PhotoButton *> _tiles;
    const bool _masonry;
    const int _columns;
    Markdown::Style _style;
    QPointer<Markdown::Lightbox> _box;
};
