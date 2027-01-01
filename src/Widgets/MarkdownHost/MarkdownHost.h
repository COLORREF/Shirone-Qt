#pragma once
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/Markdown/Style.h"
#include <QHash>
#include <QJsonObject>
#include <QUrl>
#include <functional>

namespace Markdown
{
    class Lightbox;
    class View;
} // namespace Markdown

// 由页面持有。站点主题、网络和播放能力只在宿主层接入，正文视图仍可独立使用。
class MarkdownHost final
{
public:
    void bind(Markdown::View *view);
    void bindBody(Markdown::View *view, QWidget *owner, std::function<void(const QUrl &)> open,
                  std::function<void(int)> scroll);
    static Markdown::Style style(const ResponsiveLayout::Metrics &metrics);
    static Markdown::Style style();
    static QUrl mediaUrl(const QString &source);
    static bool isLocalAnchor(const QUrl &url);
    static void bindLightbox(Markdown::Lightbox *box, std::function<QUrl(int, QObject *)> thumbnail);

private:
    static void bindAudio(Markdown::View *view);
    static void bindVideo(Markdown::View *view);
    QHash<QString, QJsonObject> _repositories;
};
