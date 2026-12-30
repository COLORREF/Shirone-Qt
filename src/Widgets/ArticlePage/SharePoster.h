#pragma once
#include "ArticleEnd.h"
#include <QImage>

namespace ArticleEnd
{
    QImage renderPoster(const Context &context, const QImage &cover, const QImage &avatar);
    QString posterFileName(QString title);
} // namespace ArticleEnd
