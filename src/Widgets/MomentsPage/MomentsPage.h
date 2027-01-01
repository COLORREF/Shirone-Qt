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

signals:
    void scrollToPositionRequested(int localY);

private:
    void buildList(QVBoxLayout *body) override;
    int showResults() override;

    const Home::Moments _data;
    const Home::Profile _profile;
    MarkdownHost _host;
    ImageRenderCache _avatar;
    ViewportImage _avatarRequest;
    QVBoxLayout *_list = nullptr;
    QVector<MomentCard *> _cards;
    ShironeButton *_more = nullptr;
};
