#pragma once

#include "Core/Home/CollectionRoute.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/TransitionStackedWidget/TransitionStackedWidget.h"

class ShironeCard;

// 栏目共用主卡片、页脚转场和站内导航，正文页不创建列表与筛选控件。
class SectionPage : public TransitionPage
{
    Q_OBJECT
public:
    virtual void applyLayout(const ResponsiveLayout::Metrics &metrics) = 0;
    virtual void navigate(const QUrl &url) = 0;
    virtual QUrl location() const = 0;
    Site::Kind kind() const
    {
        return _route.kind;
    }
    ShironeCard *card() const
    {
        return _card;
    }

signals:
    void linkRequested(const QUrl &url);
    void locationChanged();
    void scrollRequested();
    void scrollToPositionRequested(int localY);

protected:
    SectionPage(Site::CollectionRoute route, QWidget *footer, QWidget *parent);
    const Site::CollectionRoute _route;

private:
    QList<Item> transitionItems() const override;
    virtual bool animateCard() const
    {
        return true;
    }

    QWidget *_footer;
    ShironeCard *_card;
};
