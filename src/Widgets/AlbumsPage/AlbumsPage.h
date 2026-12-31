#pragma once
#include "Widgets/CardControls/CollectionPage.h"

class AlbumCard;
class CardGrid;

class AlbumsPage final : public CollectionPage
{
    Q_OBJECT
public:
    AlbumsPage(const Home::Albums &data, QWidget *footer, QWidget *parent = nullptr);
    void applyLayout(const ResponsiveLayout::Metrics &metrics) override;

private:
    void buildList(QVBoxLayout *body) override;
    void buildDetail(QVBoxLayout *body) override;
    int showResults() override;
    void openAlbum(const QString &id);

    const QVector<Home::Album> _albums;
    CardGrid *_grid = nullptr;
    QList<AlbumCard *> _cards;
    class Detail;
    Detail *_detail = nullptr;
};
