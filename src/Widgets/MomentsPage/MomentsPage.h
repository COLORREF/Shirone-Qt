#pragma once

#include "Widgets/CardControls/CollectionPage.h"
#include "Widgets/MarkdownHost/MarkdownHost.h"
#include "Widgets/ViewportImage.h"
#include "ImageProcessing/ImageRenderCache.h"

class MomentCard;
class ShironeButton;

class MomentsPage final : public CollectionPage
{
    Q_OBJECT
public:
    MomentsPage(const Home::Moments &data, const Home::Profile &profile, QWidget *footer, QWidget *parent = nullptr);

private:
    void buildList(QVBoxLayout *body) override;
    bool refreshListLayout() override;
    int showResults() override;

    const Home::Moments _data;
    const Home::Profile _profile;
    MarkdownHost _host;
    Markdown::Style _style;
    ImageRenderCache _avatar;
    ViewportImage _avatarRequest;
    QVBoxLayout *_list = nullptr;
    QVector<MomentCard *> _cards;
    ShironeButton *_more = nullptr;
};
