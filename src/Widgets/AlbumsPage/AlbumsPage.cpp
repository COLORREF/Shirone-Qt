#include "AlbumsPage.h"
#include "AlbumCard.h"
#include "AlbumGallery.h"
#include "Core/AppResources/AppResources.h"
#include "Core/Paltette/Palette.h"
#include "Core/UiFont.h"
#include "Widgets/CardControls/CardFlow.h"
#include "Widgets/CardControls/CardGrid.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <utility>

using Icon = UiMetrics::IconKind;

// 保留照片墙和已打开的大图，跨过字号断点时只替换页眉。
class AlbumsPage::Detail final : public QWidget
{
public:
    Detail(AlbumsPage *page, QWidget *parent) :
        QWidget(parent),
        _page(page),
        _body(new QVBoxLayout(this)),
        _status(new QLabel(this)),
        _actions(new CardFlow(this, 0, 0, Qt::AlignHCenter))
    {
        _body->setContentsMargins(0, 0, 0, 0);
        _status->setObjectName("albumStatus");
        _status->setAlignment(Qt::AlignCenter);
        _status->setWordWrap(true);
        auto refresh = [this] {
            _status->setStyleSheet("color:" + Palette::instance()[ColorRole::OnSurfaceVariant].name());
        };
        connect(&Palette::instance(), &Palette::appColorChange, this, refresh);
        refresh();
        _body->addWidget(_status);
        _body->addWidget(_actions);
        updateHeader();
        auto *retry = _actions->addAction(tr("重新加载"), _page->_metrics.rootFontSize(), Icon::Refresh);
        retry->setObjectName("albumRetry");
        connect(retry, &QAbstractButton::clicked, this, &Detail::load);
        load();
    }

    void updateHeader()
    {
        const int rem = _page->_metrics.rootFontSize();
        _body->setSpacing(rem);
        _status->setFont(UiFont::make(rem));
        _status->setMinimumHeight(6 * rem);
        delete _header;
        _header = new AlbumHeader(_album, rem, this);
        connect(_header->back, &QAbstractButton::clicked, this, [this] { _page->openAlbum({}); });
        _body->insertWidget(0, _header);
    }

private:
    void load()
    {
        _status->setText(tr("正在加载相册…"));
        _actions->hide();
        const auto id = _page->_current.detail;
        AppResources::instance().requestJson(
            QUrl("config/albums/" + id + ".json"), this, [this, id](const QJsonObject &data) {
                if (data["id"] != id)
                {
                    _status->setText(tr("无法加载相册，请检查链接或稍后重试。"));
                    _actions->show();
                    return;
                }
                _album = Home::Album::fromJson(data);
                updateHeader();
                if (_album.isProtected)
                    return _status->setText(tr("这是一个受保护相册，照片未公开。"));
                QVector<Home::MomentImage> photos;
                const auto list = data["photos"].toArray();
                for (const auto &entry: list)
                    photos.append(Home::MomentImage::fromJson(entry.toObject()));
                if (photos.isEmpty())
                    return _status->setText(tr("相册中还没有照片"));
                _status->hide();
                _body->addWidget(new AlbumGallery(photos, data["layout"] == "masonry", data["columns"].toInt(3),
                                                  _page->_metrics, this));
            });
    }

    AlbumsPage *_page;
    QVBoxLayout *_body;
    QLabel *_status;
    CardFlow *_actions;
    AlbumHeader *_header = nullptr;
    Home::Album _album;
};

AlbumsPage::AlbumsPage(const Home::Albums &data, QWidget *footer, QWidget *parent) :
    CollectionPage({"albums", Icon::Albums, tr("%1 个相册"), false, "tag", tr("暂无相册"), Icon::Albums,
                    tr("没有符合条件的相册"), "album"},
                   data, data.items.isEmpty(), footer, parent),
    _albums(data.items)
{}

void AlbumsPage::applyLayout(const ResponsiveLayout::Metrics &metrics)
{
    const bool resizeHeader = _metrics.rootFontSize() != metrics.rootFontSize();
    const bool changed = _metrics.wideAlbums != metrics.wideAlbums;
    CollectionPage::applyLayout(metrics);
    if (resizeHeader && _detail)
        _detail->updateHeader();
    if (changed && _grid)
        _grid->arrange();
}

void AlbumsPage::openAlbum(const QString &id)
{
    auto url = location();
    QUrlQuery query(url);
    query.removeAllQueryItems("album");
    if (!id.isEmpty())
        query.addQueryItem("album", id);
    url.setQuery(query);
    emit linkRequested(url);
}

void AlbumsPage::buildList(QVBoxLayout *body)
{
    _detail = nullptr;
    _grid = new CardGrid(body->parentWidget(), _metrics.rootFontSize(), [this](int) {
        return _metrics.narrowArchive ? 1 : _metrics.wideAlbums ? 3 : 2;
    });
    body->addWidget(_grid);
    _cards.clear();
    for (const auto &album: _albums)
    {
        auto *card = new AlbumCard(album, _metrics.rootFontSize(), _grid);
        card->hide();
        connect(card, &QAbstractButton::clicked, this, [this, id = album.id] { openAlbum(id); });
        _cards.append(card);
    }
}

int AlbumsPage::showResults()
{
    const auto term = _current.query.trimmed();
    QList<QWidget *> matches;
    for (int i = 0; i < _albums.size(); ++i)
    {
        const auto &album = _albums[i];
        if (!_current.tag.isEmpty() && !album.tags.contains(_current.tag))
            continue;
        if (!term.isEmpty() &&
            !QStringList{album.title, album.description, album.location, album.tags.join(' ')}.join(' ').contains(
                term, Qt::CaseInsensitive))
            continue;
        _cards[i]->reveal(matches.size());
        matches.append(_cards[i]);
    }
    const int count = matches.size();
    _grid->display(std::move(matches));
    return count;
}

void AlbumsPage::buildDetail(QVBoxLayout *body)
{
    _grid = nullptr;
    _cards.clear();
    _detail = new Detail(this, body->parentWidget());
    body->addWidget(_detail);
}
