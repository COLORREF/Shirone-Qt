#pragma once

#include "Widgets/CardControls/CollectionPage.h"
#include <QImage>

class MomentCard;
class ShironeButton;

class MomentsPage final : public CollectionPage
{
    Q_OBJECT
public:
    MomentsPage(const Home::Moments &data, const Home::Profile &profile, QWidget *footer, QWidget *parent = nullptr);

private:
    void buildList(QVBoxLayout *body) override;
    int showResults() override;

    const Home::Moments _data;
    const Home::Profile _profile;
    QImage _avatar;
    QVBoxLayout *_list = nullptr;
    QVector<MomentCard *> _cards;
    ShironeButton *_more = nullptr;
};
