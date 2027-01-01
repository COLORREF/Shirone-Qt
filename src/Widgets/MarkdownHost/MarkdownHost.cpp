#include "MarkdownHost.h"
#include "Core/AppResources/AppResources.h"
#include "Widgets/Markdown/Lightbox.h"
#include "Widgets/Markdown/View.h"
#include <QPointer>
#include <QSet>
#include <utility>

namespace
{
    template <typename Target> void bindImages(Target *target)
    {
        // 灯箱和注解弹窗挂在窗口下，关闭后可能比所属正文晚一个事件循环销毁。
        QObject::connect(target, &Target::imageRequested, target,
                         [target = QPointer<Target>(target)](const QString &url, QObject *request) {
                             AppResources::instance().loadImage(
                                 QUrl(url), request, [target, url](const QImage &image, const QByteArray &animation) {
                                     if (target)
                                         target->setImage(url, image, animation);
                                 });
                         });
    }
} // namespace

QUrl MarkdownHost::mediaUrl(const QString &source)
{
    if (source.isEmpty())
        return {};
    // 以 / 开头的媒体路径也相对部署目录，绝对 URL 保持原样。
    return AppResources::instance().resourceUrl(QUrl(source.startsWith('/') ? source.mid(1) : source));
}

bool MarkdownHost::isLocalAnchor(const QUrl &url)
{
    return url.isRelative() && url.authority().isEmpty() && url.path().isEmpty() && !url.hasQuery() && url.hasFragment();
}

void MarkdownHost::bindLightbox(Markdown::Lightbox *box, std::function<QUrl(int, QObject *)> thumbnail)
{
    bindImages(box);
    QObject::connect(box, &Markdown::Lightbox::thumbnailRequested, box,
                     [box, thumbnail = std::move(thumbnail)](int index, const QString &url, QObject *request) {
                         if (const auto source = thumbnail(index, request); !source.isEmpty())
                             AppResources::instance().loadImage(source, request,
                                                                [box, url](const QImage &image, const QByteArray &) {
                                                                    box->setThumbnail(url, image);
                                                                });
                     });
}

// 独立正文的脚注和章节只在当前视图中查找，向宿主上报相对本页的滚动位置。
void MarkdownHost::bindBody(Markdown::View *view, QWidget *owner, std::function<void(const QUrl &)> open,
                            std::function<void(int)> scroll)
{
    bind(view);
    QObject::connect(view, &Markdown::View::linkActivated, view, [view, owner, open, scroll](const QString &href) {
        const QUrl url(href);
        if (!isLocalAnchor(url))
            return open(url);
        const int y = view->revealAnchor(url.fragment(QUrl::FullyDecoded));
        if (y >= 0)
            scroll(view->mapTo(owner, QPoint(0, y)).y());
    }, Qt::QueuedConnection);
}

void MarkdownHost::bind(Markdown::View *view)
{
    bindAudio(view);
    bindVideo(view);
    bindImages(view);
    QObject::connect(view, &Markdown::View::diagramRequested, view, [view](const QString &url) {
        AppResources::instance().requestJson(QUrl(url), view, [view, url](const QJsonObject &doc) {
            view->setDiagram(url, doc["svg"].toString().toUtf8());
        });
    });
    // 小卡片和文章共用同一套请求逻辑。成功结果在所属页面内复用，切换正文时取消旧请求。
    QObject::connect(view, &Markdown::View::repositoryRequested, view,
                     [this, view, requested = QSet<QString>()](const QString &repo) mutable {
                         if (requested.contains(repo))
                             return;
                         requested.insert(repo);
                         if (_repositories.contains(repo))
                             return view->setRepository(repo, _repositories.value(repo));
                         const QUrl url("https://api.github.com/repos/" + repo);
                         AppResources::instance().requestJson(url, view, [this, view, repo](const QJsonObject &data) {
                             if (data.contains("stargazers_count"))
                             {
                                 _repositories.insert(repo, data);
                                 view->setRepository(repo, data);
                             }
                         });
                     });
}
