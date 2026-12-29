#pragma once
#include "Core/Home/HomeTypes.h"
#include "Core/SizeManager/ResponsiveLayout.h"
#include "Widgets/TransitionStackedWidget/TransitionStackedWidget.h"
#include <QHash>
#include <QJsonObject>

class ArticleHeader;
class ArticleToc;
class ShironeCard;
class QVBoxLayout;
namespace Markdown
{
    class View;
}

class ArticlePage final : public TransitionPage
{
    Q_OBJECT
public:
    ArticlePage(const Home::HomeData &data, QWidget *footer, QWidget *parent);
    void navigate(const QString &id, const QString &anchor = {});
    void applyLayout(const ResponsiveLayout::Metrics &metrics);
    void updateScroll(int localY);
    const Home::PostSummary &post() const
    {
        return _current;
    }
    ShironeCard *card() const
    {
        return _card;
    }
    ArticleToc *toc() const
    {
        return _toc;
    }
    Markdown::View *body() const
    {
        return _view;
    }

signals:
    void linkRequested(const QUrl &url);
    void categoryRequested(const QString &id);
    void tagRequested(const QString &id);
    void scrollRequested(int localY);

private:
    bool hasPendingContent() const override;
    void commitContent() override;
    QList<Item> transitionItems() const override;
    void refreshStyle();
    void loadBody();
    void openLink(const QString &href);
    void copyLink(const QString &anchor = {}) const;
    void scrollToAnchor(const QString &anchor);
    void showMessage(const QString &message, bool retry = false);

    QHash<QString, Home::PostSummary> _posts;
    Home::PostSummary _current;
    QString _target, _anchor;
    QHash<QUrl, QString> _imageRequests;
    QHash<QString, QJsonObject> _repositories;
    ResponsiveLayout::Metrics _metrics;
    ShironeCard *_card;
    ArticleHeader *_header;
    ArticleToc *_toc;
    QVBoxLayout *_body;
    Markdown::View *_view = nullptr;
};
