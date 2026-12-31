#pragma once
#include "Widgets/ArchivePage/ArchivePage.h"

// 仅解析目标。页面切换和系统浏览器调用由 ContentWidget 负责。
class SiteLinks
{
public:
    using View = ArchivePage::View;
    enum class Kind
    {
        Ignore,
        Home,
        Post,
        Archive,
        Friends,
        Moments,
        Anime,
        External
    };
    struct CollectionRoute
    {
        const char *key;
        Kind kind;
    };
    static constexpr CollectionRoute collections[] = {
        {"moments", Kind::Moments}, {"friends", Kind::Friends}, {"anime", Kind::Anime}};
    struct Target
    {
        Kind kind = Kind::Ignore;
        QString id;
        View view = View::All;
        QUrl url;
    };

    explicit SiteLinks(const Home::HomeData &data);
    Target resolve(const QUrl &link, const QUrl &base) const;

private:
    QSet<QString> _posts;
    QHash<QString, QString> _categories, _tags, _series;
    bool _animeEnabled;
};
