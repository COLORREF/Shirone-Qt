#pragma once

class QJsonObject;
namespace Markdown
{
    class View;
    class VideoCard;
} // namespace Markdown
void openArticleVideo(Markdown::View *view, const QJsonObject &block, Markdown::VideoCard *card);
