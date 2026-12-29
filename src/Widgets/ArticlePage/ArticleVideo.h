#pragma once
#include "Widgets/Markdown/Style.h"

class QJsonObject;
namespace Markdown
{
    class View;
}
void openArticleVideo(Markdown::View *view, const QJsonObject &block, const Markdown::Style &style);
