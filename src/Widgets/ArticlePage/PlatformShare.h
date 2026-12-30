#pragma once
#include <QUrl>
#include <QWidget>
#include <functional>

namespace ArticleEnd
{
    bool canShare();
    void copyUrl(QWidget *owner, const QUrl &url, std::function<void(bool)> completed);
    void savePoster(QWidget *owner, const QByteArray &png, const QString &fileName);
    void share(QWidget *owner, const QString &title, const QUrl &url, std::function<void()> failed);
} // namespace ArticleEnd
