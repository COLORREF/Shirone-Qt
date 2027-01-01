#include "SectionPage.h"
#include "Widgets/ShironeCard/ShironeCard.h"
#include <QVBoxLayout>

SectionPage::SectionPage(Site::CollectionRoute route, QWidget *footer, QWidget *parent) :
    TransitionPage(parent),
    _route(route),
    _footer(footer),
    _card(new ShironeCard(this))
{
    _card->setBorderVisible(false);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(UiMetrics::Gap);
    outer->addWidget(_card);
    outer->addStretch();
    auto *body = new QVBoxLayout(_card);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSizeConstraints(QLayout::SetDefaultConstraint, QLayout::SetFixedSize);
}

QList<TransitionPage::Item> SectionPage::transitionItems() const
{
    // 详情可能包含很长的照片墙，避免转场按全部照片的总高度创建离屏贴图。
    QList<Item> items;
    if (animateCard())
        items.append({_card, 0});
    if (_footer->parentWidget() == this)
        items.append({_footer, UiMetrics::PageTransition::FooterDelayMs});
    return items;
}
