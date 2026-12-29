#include "ArticleVideo.h"
#include "ArticleMedia.h"
#include "EmbeddedPlayer.h"
#include "InlineVideo.h"
#include "Widgets/Markdown/VideoCard.h"
#include "Widgets/Markdown/View.h"
#include <QEvent>
#include <QJsonDocument>
#include <QPainterPath>
#include <QAbstractScrollArea>
#include <memory>

namespace
{
    using namespace Markdown;
#if defined(Q_OS_WASM) || defined(QT_WEBVIEW_LIB)
    // 与静态播放页共用平台白名单。文章参数放在片段内，不发送给站点服务器。
    QUrl playerUrl(const QJsonObject &block, bool autoplay)
    {
        auto url = AppResources::instance().resourceUrl(QUrl("player.html"));
        QJsonObject config = block;
        config.insert("autoplay", autoplay);
        url.setFragment(QString::fromUtf8(QJsonDocument(config).toJson(QJsonDocument::Compact)), QUrl::DecodedMode);
        return url;
    }

    // 只裁切平台画面，不改变播放器的内部视口。滚动时视频内容和控制条一起移出屏幕。
    QPolygon playerMask(VideoCard *card, const QRect &bounds)
    {
        const auto *window = card->window();
        const QRect local(QPoint(), bounds.size());
        const QPoint origin = -bounds.topLeft();
        QPainterPath mask;
        mask.addRoundedRect(local, Metrics::Gap, Metrics::Gap);
        // 浮动的阅读按钮、顶栏和弹层可能是半透明控件，visibleRegion 不会扣除它们。
        for (QWidget *child = card; child != window; child = child->parentWidget())
        {
            auto *parent = child->parentWidget();
            auto *scroll = qobject_cast<QAbstractScrollArea *>(parent->parentWidget());
            if (parent != window && !(scroll && parent == scroll->viewport()))
                continue;
            const QPoint offset = parent->mapTo(window, QPoint()) + origin;
            const QRect viewport = parent->rect().translated(offset);
            if (!viewport.contains(local))
            {
                QPainterPath clip;
                clip.addRect(viewport);
                mask = mask.intersected(clip);
            }
            const auto &layers = parent->children();
            for (auto i = layers.indexOf(child) + 1; i < layers.size(); ++i)
            {
                auto *panel = qobject_cast<QWidget *>(layers[i]);
                if (!panel || !panel->isVisible() || panel->isWindow())
                    continue;
                const QRect rect = panel->geometry().translated(offset);
                if (!local.intersects(rect))
                    continue;
                QPainterPath cover;
                if (qobject_cast<QAbstractButton *>(panel))
                    cover.addEllipse(rect);
                else
                    cover.addRect(rect);
                mask = mask.subtracted(cover);
            }
        }
        return mask.toFillPolygon().toPolygon();
    }

    class EmbeddedVideo final : public QObject
    {
    public:
        EmbeddedVideo(View *view, VideoCard *card, const QJsonObject &block) :
            QObject(card),
            _card(card),
            _block(block),
            _preload(block["preload"] == "auto")
        {
            card->installEventFilter(this);
            card->window()->installEventFilter(this);
            connect(view, &View::videoRequested, this, [this](const QJsonObject &, VideoCard *target) {
                if (target == _card)
                    open(true);
            });
            connect(view, &View::playbackStopped, this, &EmbeddedVideo::stop);
            connect(view, &View::audioRequested, this, &EmbeddedVideo::stop);
        }

    private:
        void open(bool autoplay)
        {
            _player = std::make_unique<EmbeddedPlayer>(_card->window(), playerUrl(_block, autoplay),
                                                       _block["title"].toString());
            _card->update();
        }

        void stop()
        {
            _player.reset();
        }

        void updatePosition()
        {
            if (!_preload && !_player)
                return;
            auto *window = _card->window();
            const auto stage = _card->stageRect();
            QRect bounds(_card->mapTo(window, stage.topLeft()), stage.size());
            const auto margin = Metrics::VideoPreloadMargin;
            // 只在进入预加载范围时打开，避免切换媒体后下一次重绘立即重新加载。
            const bool nearViewport = window->rect().adjusted(0, -margin, 0, margin).intersects(bounds);
            if (_preload && nearViewport && !_nearViewport && !_player)
                open(false);
            _nearViewport = nearViewport;
            if (!_player)
                return;

            const auto mask = window->rect().intersects(bounds) ? playerMask(_card, bounds) : QPolygon();
#ifdef Q_OS_WASM
            bounds.translate(window->mapToGlobal(QPoint()));
#endif
            _player->place(bounds, mask);
        }

        bool eventFilter(QObject *object, QEvent *event) override
        {
            if (object == _card && event->type() == QEvent::Hide)
            {
                _player.reset();
                _nearViewport = false;
            }
            // Qt 将滚动、排版和弹层动画合并到窗口刷新，不为每个播放器设定时器。
            if (event->type() == QEvent::UpdateRequest && _card->isVisible())
                updatePosition();
            return false;
        }

        VideoCard *_card;
        QJsonObject _block;
        const bool _preload;
        bool _nearViewport = false;
        std::unique_ptr<EmbeddedPlayer> _player;
    };
#endif
} // namespace

void bindArticleVideo(Markdown::View *view)
{
#if defined(Q_OS_WASM) || defined(QT_WEBVIEW_LIB)
    const bool canEmbed = EmbeddedPlayer::supported();
    if (canEmbed)
    {
        QObject::connect(view, &View::videoCardCreated, view, [view](const QJsonObject &block, Markdown::VideoCard *card) {
            if (block["provider"] != "artplayer")
                new EmbeddedVideo(view, card, block);
        });
    }
#else
    constexpr bool canEmbed = false;
#endif
    QObject::connect(view, &View::videoRequested, view,
                     [view, canEmbed](const QJsonObject &block, Markdown::VideoCard *card) {
                         if (block["provider"] != "artplayer")
                         {
                             if (!canEmbed)
                                 emit view->linkActivated(block["href"].toString());
                             return;
                         }
                         auto *video = new InlineVideo(card, articleMediaUrl(block["src"].toString()));
                         QObject::connect(view, &Markdown::View::playbackStopped, video, &QWidget::close);
                         QObject::connect(view, &Markdown::View::audioRequested, video, &QWidget::close);
                     });
}
