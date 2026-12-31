#include "MomentsPage.h"
#include "MomentCard.h"
#include "Core/AppResources/AppResources.h"
#include "Core/UiFont.h"
#include "Widgets/ShironeButton/ShironeButton.h"
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

MomentsPage::MomentsPage(const Home::Moments &data, const Home::Profile &profile, QWidget *footer, QWidget *parent) :
    CollectionPage({"moments", UiMetrics::IconKind::Moments, tr("%1 条动态"), false}, data, data.items.isEmpty(),
                   footer, parent),
    _data(data),
    _profile(profile)
{
    connect(&AppResources::instance(), &AppResources::imageReady, this,
            [this](QObject *owner, const QUrl &, const QImage &image) {
                if (owner != this)
                    return;
                _avatar = image;
                for (auto *card: std::as_const(_cards))
                    if (card)
                        card->setAvatar(image);
            });
}

void MomentsPage::buildList(QVBoxLayout *body)
{
    const int rem = _metrics.rootFontSize();
    _list = new QVBoxLayout;
    _list->setSpacing(rem);
    body->addLayout(_list);
    _more = new ShironeButton(body->parentWidget());
    _more->setObjectName("momentsMore");
    _more->setText(tr("加载更多"));
    _more->setFont(UiFont::make(rem));
    _more->setFixedSize(9 * rem, 3 * rem);
    _list->addWidget(_more, 0, Qt::AlignHCenter);
    connect(_more, &QAbstractButton::clicked, this,
            [this] { filter({_current.query, _current.tag, _current.page + 1}); });
    const bool firstVisit = _cards.isEmpty();
    _cards.fill(nullptr, _data.items.size());
    if (firstVisit && !_cards.isEmpty() && !_profile.avatarUrl.isEmpty())
        AppResources::instance().requestImage(QUrl(_profile.avatarUrl), this, false);
}

int MomentsPage::showResults()
{
    const auto term = _current.query.trimmed();
    const auto found = [&](const QString &value) { return value.contains(term, Qt::CaseInsensitive); };
    const auto limit = qint64(_current.page) * _data.pageSize;
    int count = 0, position = 0;
    // 按原顺序插入首次显示的动态，避免搜索或加载更多时重建已有的正文和图库。
    for (int i = 0; i < _data.items.size(); ++i)
    {
        const auto &item = _data.items[i];
        auto *&card = _cards[i];
        const bool match = (_current.tag.isEmpty() || item.tags.contains(_current.tag)) &&
                           (term.isEmpty() || found(item.text) || found(item.location) ||
                            std::any_of(item.tags.cbegin(), item.tags.cend(), found));
        if (match)
            ++count;
        const bool visible = match && count <= limit;
        if (visible && !card)
        {
            card = new MomentCard(item, _profile, _metrics.rootFontSize(), _list->parentWidget());
            connect(card, &MomentCard::linkRequested, this, &CollectionPage::linkRequested);
            card->setAvatar(_avatar);
            _list->insertWidget(position, card);
        }
        if (card)
        {
            card->setVisible(visible);
            ++position;
        }
    }
    _more->setVisible(count > limit);
    return count;
}
