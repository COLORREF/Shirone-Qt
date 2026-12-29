#include "ArticleVideo.h"
#include "InlineVideo.h"
#include "Widgets/Markdown/VideoCard.h"
#include "ArticleMedia.h"
#include "Widgets/Markdown/MediaControls.h"
#include "Widgets/Markdown/View.h"
#include <QJsonDocument>
#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#ifdef Q_OS_WASM
#include <emscripten/val.h>
#elif defined(QT_WEBVIEW_LIB)
#include <QtWebView/QWebView>
#endif

#if defined(Q_OS_WASM) || defined(QT_WEBVIEW_LIB)
namespace
{
    using namespace Markdown;
    using namespace Markdown::Metrics;

    // 第三方平台共用同一静态播放页。地址片段只交给播放器，不进入站点请求参数。
    QUrl playerUrl(const QJsonObject &block)
    {
        auto url = AppResources::instance().resourceUrl(QUrl("player.html"));
        const auto config = QJsonDocument(block).toJson(QJsonDocument::Compact);
        url.setFragment(QString::fromUtf8(config), QUrl::DecodedMode);
        return url;
    }

    class VideoOverlay final : public MediaOverlay
    {
    public:
        VideoOverlay(View *view, const QJsonObject &block, const Style &style) :
            MediaOverlay(view),
            _style(style),
            _title(block["title"].toString()),
            _close(new MediaButton(this, _style, Icon::Close, tr("关闭视频"))),
            _source(new MediaButton(this, _style, Icon::Link, tr("打开视频来源")))
        {
            setAccessibleName(_title);
            connect(_close, &QAbstractButton::clicked, this, &QWidget::close);
            connect(_source, &QAbstractButton::clicked, view,
                    [view, href = block["href"].toString()] { emit view->linkActivated(href); });
            connect(view, &View::playbackStopped, this, &QWidget::close);
            const auto url = playerUrl(block);
#ifdef Q_OS_WASM
            const auto document = emscripten::val::global("document");
            _frame = document.call<emscripten::val>("createElement", std::string("iframe"));
            _frame.set("title", _title.toStdString());
            _frame.set("allow", std::string("autoplay; fullscreen; picture-in-picture; encrypted-media"));
            _frame.set("src", url.toEncoded().toStdString());
            document["body"].call<void>("appendChild", _frame);
#else
            auto *player = new QWebView;
            _frame = QWidget::createWindowContainer(player, this);
            player->setUrl(url);
#endif
        }

#ifdef Q_OS_WASM
        ~VideoOverlay() override
        {
            _frame.call<void>("remove");
        }
#endif

    private:
        static constexpr int BarHeight = 56, ButtonSize = 40;
        void resizeEvent(QResizeEvent *) override
        {
            const int inset = _style.compact ? Small : Large;
            const int w =
                qMax(1, std::min({width() - inset * 2, 64 * _style.rem, (height() - inset * 2 - BarHeight) * 16 / 9}));
            _panel = QRect(0, 0, w, BarHeight + w * 9 / 16);
            _panel.moveCenter(rect().center());
            const int right = _panel.right() - Small - ButtonSize;
            _close->setGeometry(right, _panel.top() + Small, ButtonSize, ButtonSize);
            _source->setGeometry(right - ButtonSize, _panel.top() + Small, ButtonSize, ButtonSize);
            const auto stage = _panel.adjusted(0, BarHeight, 0, 0);
#ifdef Q_OS_WASM
            const auto topLeft = mapToGlobal(stage.topLeft());
            const auto css =
                QStringLiteral("position:fixed;z-index:10;border:0;left:%1px;top:%2px;width:%3px;height:%4px;"
                               "border-radius:0 0 %5px %5px;background:black")
                    .arg(topLeft.x())
                    .arg(topLeft.y())
                    .arg(stage.width())
                    .arg(stage.height())
                    .arg(Gap);
            _frame["style"].set("cssText", css.toStdString());
#else
            _frame->setGeometry(stage);
#endif
        }

        void mousePressEvent(QMouseEvent *event) override
        {
            if (!_panel.contains(event->pos()))
                close();
            event->accept();
        }

        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.fillRect(rect(), QColor(0, 0, 0, 160));
            p.setPen(Qt::NoPen);
            p.setBrush(_style.container);
            p.drawRoundedRect(_panel, Gap, Gap);
            p.setFont(_style.font);
            p.setPen(_style.text);
            const QRect title(_panel.left() + Gap, _panel.top(), _panel.width() - 2 * (ButtonSize + Gap), BarHeight);
            p.drawText(title, Qt::AlignVCenter, p.fontMetrics().elidedText(_title, Qt::ElideRight, title.width()));
        }

        Style _style;
        QString _title;
        MediaButton *_close, *_source;
        QRect _panel;
#ifdef Q_OS_WASM
        emscripten::val _frame = emscripten::val::undefined();
#else
        QWidget *_frame;
#endif
    };
} // namespace
#endif

void openArticleVideo(Markdown::View *view, const QJsonObject &block, Markdown::VideoCard *card)
{
    if (block["provider"] == "artplayer")
    {
        auto *video = new InlineVideo(card, articleMediaUrl(block["src"].toString()));
        QObject::connect(view, &Markdown::View::playbackStopped, video, &QWidget::close);
        QObject::connect(view, &Markdown::View::audioRequested, video, &QWidget::close);
        return;
    }
#if defined(Q_OS_WASM) || defined(QT_WEBVIEW_LIB)
    auto *player = new VideoOverlay(view, block, card->mediaStyle());
    player->open();
#else
    emit view->linkActivated(block["href"].toString());
#endif
}
