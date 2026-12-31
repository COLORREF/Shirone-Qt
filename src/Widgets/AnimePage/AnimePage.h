#pragma once
#include "Widgets/CardControls/PagedCollectionPage.h"

class AnimePage final : public PagedCollectionPage
{
    Q_OBJECT
public:
    AnimePage(const Home::Anime &data, QWidget *footer, QWidget *parent = nullptr);

private:
    QWidget *tools(QWidget *parent) override;
    void buildFilters(CardFlow *flow) override;
    void setListMode(bool list);
    int columns(int width) const override;
    int gridGap() const override
    {
        return _metrics.narrowArchive ? 12 : 16;
    }
    bool matches(int index, const QString &term) const override;
    QWidget *createCard(int index, QWidget *parent) override;
    const QVector<Home::AnimeItem> _items;
    bool _list = false;
};
