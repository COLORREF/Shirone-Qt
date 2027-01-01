"""把经过校验的配置副本和本地原稿转换为各栏目的公开数据。"""
import re
import unicodedata
from pathlib import Path
from urllib.parse import parse_qs, quote, unquote, urlsplit

from .albums import scan_albums
from .article import Article
from .config import SHOWCASES
from .contract import validate_article
from .diagnostics import Source
from .file_plan import public_file
from .images import checked_image, public_image
from .markdown_text import search_from_blocks
from .posts import is_encrypted, publication_order, read_post, timestamp


def normalized_tags(tags):
    return list(dict.fromkeys(unicodedata.normalize("NFC", tag.strip()) for tag in tags))


def filter_tags(items):
    return sorted({tag for item in items for tag in item["tags"]}, key=lambda tag: (tag.casefold(), tag))


def visible_links(links, disabled):
    """移除已关闭页面的站内入口和由此清空的菜单，保留外部同名链接。"""
    visible = []
    for link in links:
        if link.get("children"):
            link["children"] = visible_links(link["children"], disabled)
            if not link["children"]:
                continue
        url = urlsplit(link.get("url", ""))
        if not url.scheme and not url.netloc:
            path = unquote(url.path).removeprefix("./").strip("/")
            if path in disabled or ("albums" in disabled and path.startswith("albums/")):
                continue
            if path in ("", "index.html") and disabled.intersection(parse_qs(url.query, keep_blank_values=True)):
                continue
        visible.append(link)
    return visible


def home_sections(data, output, now):
    site, banner = data["site"], data["banner"]
    home_text = {"title": banner["title"] or site["name"], "subtitles": banner["subtitles"],
                 "timezone": site["timezone"], "today": now.date().isoformat()}
    images = {device: {mode: [path.lstrip("/") for path in banner[f"{device}_{mode}"]]
                       for mode in ("light", "dark")} for device in ("desktop", "mobile")}
    fonts = data["fonts"]
    fonts["files"] = [path.lstrip("/") for path in fonts["files"]]
    profile, announcement, music = data["profile"], data["announcement"], data["music"]
    footer = data["footer"]
    footer["copyright"] = footer["copyright"].format(year=now.year, name=profile["name"], site=site["name"])
    top_bar = {"title": site["name"], "subtitle": site["description"], **data["top_bar"]}
    disabled = {key for key in ("anime", "compass", "albums", *SHOWCASES, "about") if not data[key]["enabled"]}
    if disabled:
        top_bar["links"] = visible_links(top_bar["links"], disabled)
    for key in ("avatar_url", "drawer_illustration"):
        profile[key] = public_image(profile.get(key), output)
    for track in music.get("tracks", []):
        track.setdefault("duration_seconds", -1)
        for key in ("audio_url", "cover_url"):
            path = track.get(key, "")
            track[key] = public_file(path, output) if path and not urlsplit(path).scheme else path
    data["post_list"]["article"] = data["article"]
    return {
        "banner": images, "fonts": fonts, "post_list": data["post_list"], "sidebar": data["sidebar"],
        "display": data["display"], "footer": footer, "top_bar": top_bar, "home_text": home_text,
        "profile": profile, "announcement": announcement, "music": music,
    }


def friend_list(friends, output):
    for item in friends["items"]:
        item["host"] = urlsplit(item["url"]).hostname.removeprefix("www.")
        # 编辑器保存的是本地文件名，其中的 #、% 等字符也属于路径。
        item["avatar_url"] = public_image(quote(item["avatar_url"]), output) or ""
        item["tags"] = normalized_tags(item["tags"])
    friends["tags"] = filter_tags(friends["items"])
    return friends


def anime_list(anime, output):
    if not anime["enabled"]:
        anime["items"] = []
    for item in anime["items"]:
        # 观看日期只留在本地配置。封面沿用动态配图校验，缺失或损坏时由卡片绘制占位图。
        del item["period_start"], item["period_end"]
        item["cover_url"] = checked_image(quote(item["cover_url"]), output)["url"]
        item["genres"] = normalized_tags(genre.strip().lstrip("#") for genre in item["genres"])
    anime["statuses"] = list(dict.fromkeys(item["status"] for item in anime["items"]))
    return anime


def compass_groups(compass, output):
    compass["groups"] = [g for g in compass["groups"] if g["entries"]] if compass["enabled"] else []
    for group in compass["groups"]:
        group.setdefault("icon", "")
        group.setdefault("blurb", "")
        for entry in group["entries"]:
            entry["host"] = urlsplit(entry["url"]).hostname
            entry["note"] = entry.get("note", "").strip()
            # 指定图片时不再使用内置图标，图片无效则由卡片显示站点首字母。
            image = entry.get("image_url", "")
            entry["image_url"] = checked_image(quote(image), output)["url"]
            entry["icon"] = "" if image else entry.get("icon", "")
    return compass


def _timeline_key(item):
    # 日期保留作者的原文，只取起止日期排序。连字符既能分隔年月日，也能分隔区间。
    dates = re.findall(r"\d{4}(?:[./-]\d{1,2}(?!\d)){0,2}|至今|present|now|current", item["date"], re.I)
    keys = []
    for value in dates[:2]:
        parts = tuple(map(int, re.findall(r"\d+", value)))
        keys.append(parts or (10000,))  # 进行中的经历排在同一起点的已结束经历之后。
    return tuple(keys)


def showcase_pages(data, output):
    pages = {}
    for name in SHOWCASES:
        page = pages[name] = data[name]
        items = [item for item in page["items"] if page["enabled"] and item.pop("enabled", True)]
        page["items"] = items
        active = {item.get("category") for item in items}
        page["categories"] = [category for category in page["categories"] if category["key"] in active]
        if name == "timeline":
            items.sort(key=_timeline_key, reverse=page.pop("order") == "desc")
        for item in items:
            for field in ("cover_url", "image_url"):
                if image := item.get(field):
                    # 文件选择器返回原始文件名，远程图片保留其查询参数。
                    item[field] = checked_image(image if urlsplit(image).scheme else quote(image), output)["url"]
            if name == "games":
                for field in ("rating", "hours"):
                    if item.get(field) is None:
                        item.pop(field, None)
    return pages


def _body(source, output, report, relative, body, first_line=1):
    parser = Article(lambda value: checked_image(value, output), source / "snippets",
                     tree_root=source / "code-trees", report=report, path=relative, first_line=first_line)
    return parser.parse(body)["blocks"]


def about_page(source, output, page, report):
    path = source / "about.md"
    page["blocks"] = []
    if page["enabled"] and path.is_file():
        page["blocks"] = _body(source, output, report, path.name, path.read_text(encoding="utf-8-sig"))
    return page


def moment_feed(source, output, options, now, report):
    root = source / "moments"
    items = []
    for path in sorted(root.rglob("*.md")):
        if not path.is_file():
            continue
        meta, body, first_line = read_post(path, with_line=True)
        # 先排除非公开动态，不解析正文、标签或资源。
        if meta.get("draft") or meta.get("hidden") or is_encrypted(meta):
            continue
        relative = path.relative_to(source).as_posix()
        try:
            published = timestamp(meta.get("publishedAt", meta.get("published", meta.get("date"))), now.tzinfo)
        except ValueError as exc:
            raise ValueError(f"{relative} 缺少有效的动态发布时间") from exc
        if published > now:
            continue
        tags, images = meta.get("tags", []), meta.get("images", [])
        if not isinstance(tags, list) or not all(isinstance(tag, str) and tag.strip() for tag in tags):
            raise ValueError(f"{relative} 的 tags 应为非空文字组成的列表")
        if not isinstance(images, list):
            raise ValueError(f"{relative} 的 images 应为图片列表")
        if not isinstance(meta.get("pinned", False), bool):
            raise ValueError(f"{relative} 的 pinned 应为布尔值")
        for key in ("mood", "location"):
            if not isinstance(meta.get(key, ""), str):
                raise ValueError(f"{relative} 的 {key} 应为文字")

        blocks = _body(source, output, report, relative, body, first_line)
        photos = []
        for number, item in enumerate(images, 1):
            if not isinstance(item, dict) or not isinstance(item.get("alt", ""), str):
                raise ValueError(f"{relative} 的 images 第 {number} 项应包含图片地址和可选的替代文字")
            image = checked_image(item.get("src"), output)
            alt = item.get("alt", "")
            if not image["url"]:
                report.warn(Source(relative, 1), "MD_IMAGE", f"动态第 {number} 张图片无效，已改用替代文字。")
                blocks.append({"type": "paragraph", "spans": [{"text": alt or "〔图片不可用〕"}]})
                continue
            thumbnail = None
            if image["url"].startswith("Images/moments/"):
                name = Path(urlsplit(image["url"]).path).relative_to("Images/moments").with_suffix("")
                thumbnail = checked_image(f"Images/moments/thumbnails/{name.as_posix()}-384.webp", output)["url"]
            photos.append({**image, "alt": alt, "thumbnail": thumbnail or image["url"]})
        items.append({
            "id": path.relative_to(root).with_suffix("").as_posix(), "published_at": published.isoformat(),
            "pinned": meta.get("pinned", False), "location": meta.get("location", ""), "mood": meta.get("mood", ""),
            "tags": normalized_tags(tags), "images": photos, "blocks": blocks,
        })
    items.sort(key=publication_order)
    return {**options, "items": items, "tags": filter_tags(items)}


def index_moments(moments):
    """共用排版完成后，再从最终正文生成动态检索文本。"""
    for item in moments["items"]:
        try:
            validate_article(item)
            item["text"] = search_from_blocks(item["blocks"])
        except (ValueError, RecursionError) as exc:
            raise ValueError(f"moments/{item['id']}.md: {exc}") from exc


def album_index(source, output, albums, assets):
    albums["items"] = []
    details = {}
    if albums["enabled"]:
        for item, detail, hidden in scan_albums(source, output, assets):
            item["tags"] = normalized_tags(item["tags"])
            details[f"albums/{item['id']}"] = {**item, **detail}
            if not hidden:
                albums["items"].append(item)
        albums["items"].sort(key=lambda item: item["title"].casefold())
        albums["items"].sort(key=lambda item: item["date"], reverse=True)
    albums["tags"] = filter_tags(albums["items"])
    return albums, details
