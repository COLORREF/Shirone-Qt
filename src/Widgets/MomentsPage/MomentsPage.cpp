#include "MomentsPage.h"
#include "MomentCard.h"
#include "Core/UiFont.h"
#include "Widgets/ShironeButton/ShironeButton.h"
#include <QVBoxLayout>
#include <algorithm>

MomentsPage::MomentsPage(const Home::Moments &data, const Home::Profile &profile, QWidget *footer, QWidget *parent) :
    CollectionPage({Site::Moments, UiMetrics::IconKind::Moments, tr("%1 条动态")}, data, data.items.isEmpty(),
                   footer, parent),
    _data(data),
    _profile(profile),
    _avatarRequest(
        this,
        [this](const QImage &image, const QByteArray &) {
            _avatar.setSource(image);
            update();
        },
        [this] { _avatar.setSource({}); })
{}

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
            [this] { filter({_current.query, _current.selection, _current.page + 1}); });
    _cards.fill(nullptr, _data.items.size());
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
        const bool match = (_current.selection.isEmpty() || item.tags.contains(_current.selection)) &&
                           (term.isEmpty() || found(item.text) || found(item.location) ||
                            std::any_of(item.tags.cbegin(), item.tags.cend(), found));
        if (match)
            ++count;
        const bool visible = match && count <= limit;
        if (visible && !card)
        {
            card = new MomentCard(item, _profile, _avatar, _host, _metrics.rootFontSize(), _list->parentWidget());
            connect(card, &MomentCard::linkRequested, this, &CollectionPage::linkRequested);
            connect(card, &MomentCard::scrollToPositionRequested, this, [this, card](int y) {
                emit scrollToPositionRequested(card->mapTo(this, QPoint(0, y)).y());
            });
            _list->insertWidget(position, card);
        }
        if (card)
        {
            card->setVisible(visible);
            ++position;
        }
    }
    _avatarRequest.setSource(count ? QUrl(_profile.avatarUrl) : QUrl());
    _more->setVisible(count > limit);
    return count;
}
