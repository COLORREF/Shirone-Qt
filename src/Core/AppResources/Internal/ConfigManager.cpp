#include "ConfigManager.h"
#include <QJsonArray>
#include <QJsonObject>
#include "Core/NetworkManager/NetworkManager.h"
#include <QApplication>
#include <QHash>
#include <utility>

Home::MomentImage Home::MomentImage::fromJson(const QJsonObject &photo)
{
    return {photo["url"].toString(),
            photo["thumbnail"].toString(),
            photo["alt"].toString(),
            {photo["width"].toInt(), photo["height"].toInt()}};
}

Home::Album Home::Album::fromJson(const QJsonObject &item)
{
    return {item["id"].toString(),
            item["title"].toString(),
            item["description"].toString(),
            item["date"].toString(),
            item["location"].toString(),
            item["cover_url"].toString(),
            item["tags"].toVariant().toStringList(),
            item["photo_count"].toInt(),
            item["protected"].toBool()};
}

namespace
{
    using ResourcePath::Server::ConfigId;

    // posts.json 只保存标签名。等文章和标签索引都加载完成后统一关联，供列表和详情页共用。
    void resolvePostTags(Home::HomeData &data)
    {
        QHash<QString, QString> ids;
        for (const auto &tag: std::as_const(data.tags))
            ids.insert(tag.name, tag.id);
        for (auto &post: data.posts)
            for (auto &tag: post.tags)
                tag.id = ids.value(tag.name);
    }

    UiMetrics::IconKind iconKind(const QString &name)
    {
        for (int i = 0; i < int(UiMetrics::IconPaths.size()); ++i)
            if (QLatin1StringView(UiMetrics::IconPaths[i]).endsWith("/" + name))
                return static_cast<UiMetrics::IconKind>(i);
        return UiMetrics::IconKind::Count;
    }

    Home::NavLink parseLink(const QJsonObject &item)
    {
        Home::NavLink link;
        link.label = item["label"].toString();
        link.url = QUrl(item["url"].toString());
        link.icon = iconKind(item["icon"].toString());
        return link;
    }

    void readCollection(Home::Collection &collection, const QJsonObject &o, const QString &filters = "tags")
    {
        collection.title = o["title"].toString();
        collection.description = o["description"].toString();
        collection.pageSize = qMax(1, o["page_size"].toInt(collection.pageSize));
        collection.tags = o[filters].toVariant().toStringList();
    }

    void parseHomeSection(ConfigId id, const QJsonDocument &json, Home::HomeData *data)
    {
        const auto o = json.object();
        switch (id)
        {
            case ConfigId::display: {
                data->themeMode = o["theme_mode"].toString("system");
                auto &display = data->display;
                display.hue = qBound(0, o["hue"].toInt(display.hue), UiMetrics::ThemeColors::HueCount);
                display.style = o["style"].toString(display.style);
                display.spec = o["spec"].toString(display.spec);
                display.banner = o["background"].toString() != "solid";
                display.grid = o["layout"].toString() == "grid";
                display.texture = o["texture"].toString(display.texture);
                display.textureScale = qBound(UiMetrics::Display::TextureScaleMin,
                                              o["texture_scale"].toDouble(display.textureScale),
                                              UiMetrics::Display::TextureScaleMax);
                display.textureOpacity = qBound(0., o["texture_opacity"].toDouble(display.textureOpacity), 1.);
                display.reduceMotion = o["reduce_motion"].toBool();
                break;
            }
            case ConfigId::post_list: {
                auto &list = data->postList;
                list.pageSize = qMax(1, o["page_size"].toInt(list.pageSize));
                list.cover = o["show_cover"].toBool(true);
                list.coverLeft = o["cover_position"].toString() == "left";
                list.date = o["show_date"].toBool(true);
                list.category = o["show_category"].toBool(true);
                list.wordCount = o["show_word_count"].toBool(true);
                list.description = o["show_description"].toBool(true);
                list.tags = o["show_tags"].toBool(true);
                const auto article = o["article"].toObject();
                auto &options = data->article;
                options.license.enabled = article["license_enabled"].toBool(false);
                options.license.name = article["license_name"].toString();
                options.license.url = article["license_url"].toString();
                options.share = article["share"].toBool(true);
                options.includeCover = article["include_cover"].toBool(true);
                options.minimumAgeDays = article["last_updated"].toBool(true)
                                             ? article["minimum_age_days"].toInt(90) : -1;
                break;
            }
            case ConfigId::sidebar: {
                auto &bar = data->sidebar;
                bar.left = o["left"].toVariant().toStringList();
                bar.sticky = o["sticky"].toVariant().toStringList();
                bar.right = o["right"].toVariant().toStringList();
                bar.statistics = o["statistics"].toVariant().toStringList();
                bar.categoryLimit = qMax(1, o["category_limit"].toInt(bar.categoryLimit));
                bar.seriesLimit = qMax(1, o["series_limit"].toInt(bar.seriesLimit));
                bar.tagLimit = qMax(1, o["tag_limit"].toInt(bar.tagLimit));
                break;
            }
            case ConfigId::footer: {
                data->footer = {o["copyright"].toString(), o["links"].toVariant().toStringList(),
                                o["prefix"].toString(),    o["powered_by"].toVariant().toStringList(),
                                o["suffix"].toString(),    o["version_label"].toString(),
                                o["version"].toString()};
                break;
            }
            case ConfigId::friends: {
                auto &friends = data->friends;
                readCollection(friends, o);
                friends.items.clear();
                for (const auto &value: o["items"].toArray())
                {
                    const auto item = value.toObject();
                    friends.items.append({item["title"].toString(), item["description"].toString(),
                                          item["host"].toString(), item["avatar_url"].toString(),
                                          QUrl(item["url"].toString()), item["tags"].toVariant().toStringList()});
                }
                break;
            }
            case ConfigId::moments: {
                auto &moments = data->moments;
                readCollection(moments, o);
                moments.items.clear();
                for (const auto &value: o["items"].toArray())
                {
                    const auto item = value.toObject();
                    Home::Moment entry;
                    entry.id = item["id"].toString();
                    entry.publishedAt = QDateTime::fromString(item["published_at"].toString(), Qt::ISODate);
                    entry.pinned = item["pinned"].toBool();
                    entry.location = item["location"].toString();
                    const auto mood = item["mood"].toString();
                    entry.mood = iconKind(mood.section(':', -1));
                    if (!mood.isEmpty() && entry.mood == UiMetrics::IconKind::Count)
                        entry.mood = UiMetrics::IconKind::Moments;
                    entry.tags = item["tags"].toVariant().toStringList();
                    entry.text = item["text"].toString();
                    entry.blocks = item["blocks"].toArray();
                    for (const auto &image: item["images"].toArray())
                        entry.images.append(Home::MomentImage::fromJson(image.toObject()));
                    moments.items.append(std::move(entry));
                }
                break;
            }
            case ConfigId::albums: {
                auto &albums = data->albums;
                readCollection(albums, o);
                albums.enabled = o["enabled"].toBool(true);
                albums.items.clear();
                for (const auto &value: o["items"].toArray())
                    albums.items.append(Home::Album::fromJson(value.toObject()));
                break;
            }
            case ConfigId::anime: {
                auto &anime = data->anime;
                readCollection(anime, o, "statuses");
                anime.enabled = o["enabled"].toBool(true);
                anime.items.clear();
                for (const auto &value: o["items"].toArray())
                {
                    const auto item = value.toObject();
                    Home::AnimeItem entry;
                    entry.title = item["title"].toString();
                    entry.coverUrl = item["cover_url"].toString();
                    entry.url = QUrl(item["url"].toString());
                    entry.status = item["status"].toString();
                    entry.rating = item["rating"].toDouble();
                    entry.watched = item["watched"].toInt();
                    entry.total = item["total"].toInt();
                    entry.description = item["description"].toString();
                    entry.year = item["year"].toString();
                    entry.studio = item["studio"].toString();
                    entry.genres = item["genres"].toVariant().toStringList();
                    anime.items.append(std::move(entry));
                }
                break;
            }
            case ConfigId::compass: {
                auto &compass = data->compass;
                readCollection(compass, o);
                compass.enabled = o["enabled"].toBool(true);
                compass.groups.clear();
                for (const auto &value: o["groups"].toArray())
                {
                    const auto row = value.toObject();
                    Home::CompassGroup group;
                    group.key = row["key"].toString();
                    group.name = row["name"].toString();
                    group.blurb = row["blurb"].toString();
                    group.icon = iconKind(row["icon"].toString());
                    for (const auto &entry: row["entries"].toArray())
                    {
                        const auto item = entry.toObject();
                        group.entries.append({item["label"].toString(), item["note"].toString(),
                                              item["host"].toString(), item["image_url"].toString(),
                                              QUrl(item["url"].toString()), iconKind(item["icon"].toString())});
                    }
                    compass.groups.append(std::move(group));
                }
                break;
            }
            case ConfigId::top_bar: {
                auto &bar = data->topBar;
                bar.title = o["title"].toString();
                bar.subtitle = o["subtitle"].toString();
                bar.centered = o["align"].toString() != "left";
                bar.search = o["search"].toString();
                bar.settings = o["settings"].toString();
                bar.theme = o["theme"].toString();
                bar.lightLabel = o["light_label"].toString("Light");
                bar.darkLabel = o["dark_label"].toString("Dark");
                bar.systemLabel = o["system_label"].toString("System");
                bar.links.clear();
                for (const auto &value: o["links"].toArray())
                {
                    const auto item = value.toObject();
                    auto link = parseLink(item);
                    for (const auto &child: item["children"].toArray())
                        link.children.append(parseLink(child.toObject()));
                    bar.links.append(link);
                }
                break;
            }
            case ConfigId::home_text: {
                data->homeText.title = o["title"].toString();
                data->homeText.subtitles.clear();
                for (const auto &text: o["subtitles"].toArray())
                    data->homeText.subtitles.append(text.toString());
                data->timezone = o["timezone"].toString("Asia/Shanghai");
                data->today = QDate::fromString(o["today"].toString(), Qt::ISODate);
                break;
            }
            case ConfigId::profile: {
                data->profile = {o["name"].toString(), o["bio"].toString(), o["avatar_url"].toString(), o["drawer_illustration"].toString(), {}};
                for (const auto &item: o["links"].toArray())
                {
                    const auto link = parseLink(item.toObject());
                    if (link.icon != UiMetrics::IconKind::Count)
                        data->profile.links.append(link);
                }
                break;
            }
            case ConfigId::announcement: {
                auto &a = data->announcement;
                a.id = o["id"].toString();
                a.title = o["title"].toString();
                a.text = o["text"].toString();
                a.enabled = o["enabled"].toBool();
                a.closable = o["closable"].toBool(true);
                a.actionLabel = o["action_label"].toString();
                a.actionUrl = o["action_url"].toString();
                a.actionExternal = o["action_external"].toBool();
                a.hasAction = !a.actionUrl.isEmpty();
                data->hasAnnouncement = a.enabled;
                break;
            }
            case ConfigId::music: {
                auto &m = data->music;
                m.tracks.clear();
                m.enabled = o["enabled"].toBool();
                m.defaultTrackId = o["default_track_id"].toString();
                m.defaultVolume = o["default_volume"].toDouble(ResourceDefaults::MusicVolume);
                m.defaultMode = o["default_mode"].toString("sequence");
                for (const auto &value: o["tracks"].toArray())
                {
                    const auto t = value.toObject();
                    m.tracks.append({t["id"].toString(), t["title"].toString(), t["artist"].toString(),
                                     t["cover_url"].toString(), t["duration_seconds"].toInt(-1)});
                }
                break;
            }
            case ConfigId::categories:
            case ConfigId::series:
            case ConfigId::tags: {
                auto &items = id == ConfigId::categories ? data->categories
                              : id == ConfigId::series   ? data->series
                                                         : data->tags;
                items.clear();
                for (const auto &value: json.array())
                {
                    const auto t = value.toObject();
                    items.append({t["id"].toString(), t["name"].toString(), t["count"].toInt()});
                }
                break;
            }
            case ConfigId::stats: {
                auto &s = data->stats;
                s.posts = o["posts"].toInt();
                s.moments = o["moments"].toInt();
                s.categories = o["categories"].toInt();
                s.tags = o["tags"].toInt();
                s.series = o["series"].toInt();
                s.words = o["words"].toInt();
                s.runningDays = o["running_days"].toInt();
                s.lastActivity = o["last_activity"].toString(QStringLiteral("—"));
                break;
            }
            case ConfigId::calendar: {
                data->calendarDays.clear();
                for (const auto &value: json.array())
                {
                    const auto day = value.toObject();
                    data->calendarDays.append(
                        {QDate::fromString(day["date"].toString(), Qt::ISODate), day["count"].toInt()});
                }
                break;
            }
            case ConfigId::archive: {
                const auto groups = [](const QJsonArray &items) {
                    QVector<Home::ArchiveGroup> result;
                    for (const auto &item: items)
                    {
                        const auto group = item.toObject();
                        QStringList ids;
                        for (const auto &id: group["posts"].toArray())
                            ids.append(id.toString());
                        result.append({group["name"].toString(), ids});
                    }
                    return result;
                };
                data->archive = {groups(o["year"].toArray()), groups(o["category"].toArray()),
                                 groups(o["tag"].toArray())};
                break;
            }
            case ConfigId::posts: {
                data->posts.clear();
                for (const auto &value: json.array())
                {
                    const auto t = value.toObject();
                    Home::PostSummary p;
                    p.id = t["id"].toString();
                    p.title = t["title"].toString();
                    p.description = t["description"].toString();
                    p.publishedAt = QDateTime::fromString(t["published_at"].toString(), Qt::ISODate);
                    p.updatedAt = QDateTime::fromString(t["updated_at"].toString(), Qt::ISODate);
                    p.category = {t["category_id"].toString(), t["category_name"].toString(), 0};
                    for (const auto &tag: t["tags"].toArray())
                        p.tags.append({QString(), tag.toString(), 0});
                    p.seriesId = t["series_id"].toString();
                    p.wordCount = t["word_count"].toInt(-1);
                    p.pinned = t["pinned"].toBool();
                    p.encrypted = t["encrypted"].toBool();
                    p.coverUrl = t["cover_url"].toString();
                    p.bodyUrl = t["body_url"].toString();
                    const auto links = t["reading"].toObject();
                    p.reading = {links["prev"].toString(), links["next"].toString(),
                                 links["related"].toVariant().toStringList(), links["random"].toVariant().toStringList()};
                    if (t["license"].isObject())
                    {
                        const auto l = t["license"].toObject();
                        p.license = Home::License{l["enabled"].toBool(), l["name"].toString(), l["url"].toString(),
                                                  l["author"].toString(), l["author_url"].toString(), l["source"].toString()};
                    }
                    data->posts.append(p);
                }
                break;
            }
            case ConfigId::banner:
            case ConfigId::fonts:
                break;
        }
    }
} // namespace

ConfigManager &ConfigManager::instance()
{
    static auto *manager = new ConfigManager;
    return *manager;
}

ConfigManager::ConfigManager() :
    QObject(qApp)
{}

void ConfigManager::initialize(const QUrl &baseUrl)
{
    _home = {};
    _banner = {};
    _fonts.clear();
    _home.resourceBase = baseUrl;
    const auto configs = QMetaEnum::fromType<ConfigId>();
    _pending = configs.keyCount();
    // 每批请求共享一个上下文，失败时销毁它以取消本批剩余下载。
    auto *batch = new QObject(this);
    for (int i = 0; i < configs.keyCount(); ++i)
    {
        const auto id = static_cast<ConfigId>(configs.value(i));
        const auto url = baseUrl.resolved(QUrl(ResourcePath::Server::configPath(id)));
        NetworkManager::instance().get(url, batch, [this, batch, id](const QByteArray &data) {
            const auto json = QJsonDocument::fromJson(data);
            if (json.isNull())
            {
                if (!data.isEmpty())
                    qWarning() << "配置格式错误" << ResourcePath::Server::configPath(id);
                delete batch;
                emit failed();
                return;
            }
            applyConfig(id, json);
            if (--_pending == 0)
            {
                delete batch;
                resolvePostTags(_home);
                emit ready();
            }
        });
    }
}

const QList<QUrl> &ConfigManager::bannerImages(bool mobile, bool dark) const
{
    if (mobile)
        return dark ? _banner.mobileDark : _banner.mobileLight;
    return dark ? _banner.desktopDark : _banner.desktopLight;
}

void ConfigManager::applyConfig(ConfigId id, const QJsonDocument &json)
{
    if (id == ConfigId::fonts)
    {
        const auto config = json.object();
        _families = {config["families"].toVariant().toStringList(), config["medium_family"].toString(),
                     config["calendar_families"].toVariant().toStringList(),
                     config["mono_families"].toVariant().toStringList()};
        for (const auto &font: config["files"].toArray())
            _fonts.append(_home.resourceBase.resolved(QUrl(font.toString())));
        return;
    }
    if (id != ConfigId::banner)
    {
        parseHomeSection(id, json, &_home);
        return;
    }
    const auto object = json.object();
    // Media paths are relative to the site entry, not the config/ directory.
    const auto base = _home.resourceBase;
    const auto urls = [&object, &base](const char *viewport, const char *theme) {
        QList<QUrl> result;
        for (const auto &value: object[viewport].toObject()[theme].toArray())
            if (!value.toString().isEmpty())
                result.append(base.resolved(QUrl(value.toString())));
        return result;
    };
    _banner = {urls("desktop", "light"), urls("desktop", "dark"), urls("mobile", "light"), urls("mobile", "dark")};
}
