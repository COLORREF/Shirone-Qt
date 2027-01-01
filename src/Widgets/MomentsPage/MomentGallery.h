#pragma once

#include "Core/Home/HomeTypes.h"
#include "Widgets/Markdown/Style.h"
#include <QPointer>
#include <QWidget>

class PhotoButton;

namespace Markdown
{
    class Lightbox;
    class MediaButton;
} // namespace Markdown

class MomentGallery final : public QWidget
{
    Q_OBJECT
public:
    MomentGallery(const QVector<Home::Photo> &images, const Markdown::Style &style, QWidget *parent);
    void applyStyle(const Markdown::Style &style);

private:
    class Picture;
    void arrange();
    void select(int index);
    void collapse();
    void openOriginal();
    void resizeEvent(QResizeEvent *) override;
    void hideEvent(QHideEvent *) override;
    void paintEvent(QPaintEvent *) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

    QVector<Home::Photo> _images;
    Markdown::Style _style;
    int _index = -1, _openedFrom = 0;
    QList<PhotoButton *> _tiles;
    Picture *_stage;
    Markdown::MediaButton *_previous, *_next, *_original, *_collapse;
    QPointer<Markdown::Lightbox> _box;
};
