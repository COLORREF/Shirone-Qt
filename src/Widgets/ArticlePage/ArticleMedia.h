#pragma once
#include "Core/AppResources/AppResources.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/Markdown/Style.h"

namespace Markdown
{
    class Lightbox;
    class View;
} // namespace Markdown

Markdown::Style markdownStyle(const ResponsiveLayout::Metrics &metrics);
Markdown::Style markdownStyle();
void bindMarkdownMedia(Markdown::View *view);
void bindLightboxMedia(Markdown::Lightbox *box, std::function<QUrl(int)> thumbnail);

// 文章中以 / 开头的路径相对站点部署目录，绝对 URL 保持原样。
inline QUrl articleMediaUrl(const QString &source)
{
    return AppResources::instance().resourceUrl(QUrl(source.startsWith('/') ? source.mid(1) : source));
}
