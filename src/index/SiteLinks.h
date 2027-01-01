#pragma once
#include "Core/Home/CollectionRoute.h"
#include "Widgets/ArchivePage/ArchivePage.h"

// 仅解析目标。页面切换和系统浏览器调用由 ContentWidget 负责。
class SiteLinks
{
public:
    using View = ArchivePage::View;
    using Kind = Site::Kind;
    struct Target
    {
        Kind kind = Kind::Ignore;
        QString id;
        View view = View::All;
        QUrl url;
    };

    explicit SiteLinks(const Home::HomeData &data);
    bool enabled(Kind kind) const
    {
        return !_disabledCollections.contains(kind);
    }
    Target resolve(const QUrl &link, const QUrl &base) const;

private:
    QSet<QString> _posts;
    QHash<QString, QString> _categories, _tags, _series;
    QSet<Kind> _disabledCollections;
};
