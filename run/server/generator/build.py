"""生成静态站点配置、文章索引和独立正文。使用 --check 可预览变更。"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
import unicodedata
from collections import Counter
from copy import deepcopy
from datetime import date, datetime, time
from html import escape
from pathlib import Path
from tempfile import NamedTemporaryFile
from urllib.parse import parse_qs, quote, unquote, urlsplit
from xml.etree import ElementTree
from zoneinfo import ZoneInfo

import yaml
from PIL import Image, UnidentifiedImageError

from .albums import ALBUM_ID, generated_album, scan_albums
from .article import Article
from .article_links import article_url, valid_image_url
from .contract import SCHEMA_VERSION, validate_article
from .diagnostics import Report, Source, grouped_diagnostics
from .reading import add_reading_links, license_override
from .code_blocks import highlight_code
from .posts import EXTENSIONS, imported_image, post_id as article_id, split_post
from .processing import article_nodes
from .figures import render_figures
from .config import OUTPUT, SOURCE, load_config, validate
from .markdown_text import count_words, search_from_blocks, summary_from_blocks, words_from_blocks


def read_post(path, *, with_line=False):
    text = path.read_text(encoding="utf-8-sig")
    try:
        meta, body = split_post(text, required=True)
        if with_line:
            return meta, body, 1 + text.count("\n", 0, len(text) - len(body))
        return meta, body
    except (ValueError, yaml.YAMLError) as exc:
        raise ValueError(f"{path}: {exc}") from exc


def timestamp(value, tz):
    if isinstance(value, datetime):
        result = value
    elif isinstance(value, date):
        result = datetime.combine(value, time())
    else:
        result = datetime.fromisoformat(str(value).replace("Z", "+00:00"))
    return result.replace(tzinfo=tz) if result.tzinfo is None else result.astimezone(tz)


def identifier(prefix, name):
    return prefix + "-" + hashlib.sha256(name.encode("utf-8")).hexdigest()[:16]


def public_image(value, output, relative_dir=None):
    if not value:
        return None
    value = str(value)
    parsed = urlsplit(value)
    if parsed.scheme in ("http", "https"):
        return value
    if parsed.scheme:
        return None
    if parsed.netloc:
        return "https:" + value
    path = unquote(parsed.path).lstrip("/")
    if value.startswith("/images/") and (output / "Images").is_dir():
        path = "Images/" + path[len("images/"):]
    if relative_dir is not None and not value.startswith("/") and not path.startswith("Images/"):
        path = (Path("Images/Posts") / relative_dir / path).as_posix()
    target = (output / path).resolve()
    if not target.is_relative_to(output.resolve()):
        raise ValueError(f"图片路径越界: {value}")
    if not target.is_file():
        return None
    # 资源更新后可直接刷新，不依赖程序重编译或清空浏览器缓存。
    version = hashlib.sha256(target.read_bytes()).hexdigest()[:12]
    return quote(target.relative_to(output.resolve()).as_posix()) + "?v=" + version


def article_image(value, output, relative_dir, *, verify=False):
    url = public_image(value, output, relative_dir)
    width = height = 0
    if url and not urlsplit(url).scheme:
        path = output / unquote(urlsplit(url).path)
        try:
            with Image.open(path) as image:
                width, height = image.size
                if verify:
                    if max(width, height) > 32768:
                        raise ValueError("图片尺寸超限")
                    image.load()
        except UnidentifiedImageError:
            # SVG 由 Qt 确定显示尺寸。校验图片时要求文件可解析且根元素为 svg。
            if verify and (path.suffix.lower() != ".svg" or ElementTree.parse(path).getroot().tag not in
                           ("svg", "{http://www.w3.org/2000/svg}svg")):
                raise
    return {"url": url or "", "width": width, "height": height}


def normalized_tags(tags):
    return list(dict.fromkeys(unicodedata.normalize("NFC", tag.strip()) for tag in tags))


def filter_tags(items):
    return sorted({tag for item in items for tag in item["tags"]}, key=lambda tag: (tag.casefold(), tag))


def publication_order(item):
    return not item["pinned"], -datetime.fromisoformat(item["published_at"]).timestamp(), item["id"]


def checked_image(value, output):
    if not valid_image_url(value) or any(c.isspace() for c in urlsplit(value).netloc):
        return {"url": ""}
    try:
        image = article_image(value, output, None, verify=True)
        if valid_image_url(image["url"]):
            return image
    except (OSError, ValueError, SyntaxError, LookupError, Image.DecompressionBombError):
        pass
    return {"url": ""}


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


def moment_feed(source, output, options, now, report):
    root = source / "moments"
    items = []
    for path in sorted(root.rglob("*.md")):
        if not path.is_file():
            continue
        meta, body, first_line = read_post(path, with_line=True)
        # 先排除非公开动态，不解析正文、标签或资源。YAML 中的数字 0 也可能是密码。
        if (meta.get("draft") or meta.get("hidden") or meta.get("encrypted")
                or meta.get("password") not in (None, "")):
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

        parser = Article(lambda value: checked_image(value, output), source / "snippets",
                         tree_root=source / "code-trees", report=report, path=relative, first_line=first_line)
        blocks = parser.parse(body)["blocks"]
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


def article_json(article):
    """正文按块分行，避免代码 token 缩进占用大量下载体积，便于编辑器预览差异。"""
    validate_article(article)

    def compact(value):
        return json.dumps(value, ensure_ascii=False, separators=(",", ":"), allow_nan=False)

    cover = '"cover":' + compact(article["cover"]) + "," if "cover" in article else ""
    blocks = ",\n".join(map(compact, article["blocks"]))
    return '{"schemaVersion":' + str(SCHEMA_VERSION) + "," + cover + '"blocks":[\n' + blocks + "\n]}\n"


def image_urls(value):
    """只发布最终正文和封面实际引用的图片，排除转换时舍弃的候选节点。"""
    for node in article_nodes(value):
        if isinstance(node.get("url"), str):
            yield node["url"]


def archive_index(posts):
    """按发布时间建立轻量索引，首页置顶不改变归档顺序。"""
    groups = {"year": {}, "category": {}, "tag": {}}
    for post in sorted(posts, key=lambda p: datetime.fromisoformat(p["published_at"]), reverse=True):
        groups["year"].setdefault(post["published_at"][:4], []).append(post["id"])
        groups["category"].setdefault(post["category_name"], []).append(post["id"])
        for tag in post["tags"]:
            groups["tag"].setdefault(tag, []).append(post["id"])

    return {
        kind: [{"name": name, "posts": buckets[name]} for name in
               sorted(buckets, key=str.casefold, reverse=kind == "year")]
        for kind, buckets in groups.items()
    }


class SiteFiles(dict):
    """保留结构化预览。正文只发布计算版本号时已校验的那份 JSON。"""
    def __init__(self, configs, bodies, images, diagnostics):
        super().__init__(configs)
        self.bodies = bodies
        self.images = images
        self.diagnostics = diagnostics


def prepare(source: Path, output: Path, config, now=None):
    """仅在内存中生成发布数据，编辑器预览不改动磁盘或原始配置。"""
    if source.resolve().is_relative_to(output.resolve()) or output.resolve().is_relative_to(source.resolve()):
        raise ValueError("私有内容目录和公开目录不能相同或互相包含")
    validate(config, output)
    data = deepcopy(config)
    site, banner = data["site"], data["banner"]
    tz = ZoneInfo(site["timezone"])
    now = now.astimezone(tz) if now else datetime.now(tz)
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
    disabled = {key for key in ("anime", "compass", "albums") if not data[key]["enabled"]}
    if disabled:
        top_bar["links"] = visible_links(top_bar["links"], disabled)
    for key in ("avatar_url", "drawer_illustration"):
        profile[key] = public_image(profile.get(key), output)
    for track in music.get("tracks", []):
        track["cover_url"] = public_image(track.get("cover_url"), output)
    friends = data["friends"]
    for item in friends["items"]:
        item["host"] = urlsplit(item["url"]).hostname.removeprefix("www.")
        # 编辑器保存的是本地文件名，其中的 #、% 等字符也属于路径。
        item["avatar_url"] = public_image(quote(item["avatar_url"]), output) or ""
        item["tags"] = normalized_tags(item["tags"])
    friends["tags"] = filter_tags(friends["items"])
    anime = data["anime"]
    if not anime["enabled"]:
        anime["items"] = []
    for item in anime["items"]:
        # 观看日期只留在本地配置。封面沿用动态配图校验，缺失或损坏时由卡片绘制占位图。
        del item["period_start"], item["period_end"]
        item["cover_url"] = checked_image(quote(item["cover_url"]), output)["url"]
        item["genres"] = normalized_tags(genre.strip().lstrip("#") for genre in item["genres"])
    anime["statuses"] = list(dict.fromkeys(item["status"] for item in anime["items"]))
    compass = data["compass"]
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

    definitions = {}
    for path in sorted((source / "series").glob("*.md")):
        definitions[path.stem] = read_post(path)[0]

    posts, articles, imported, series_order = [], {}, {}, {}
    article_paths = {}
    report = Report()
    for path in sorted((source / "posts").rglob("*")):
        if not path.is_file() or path.suffix.lower() not in EXTENSIONS:
            continue
        meta, body, first_line = read_post(path, with_line=True)
        published = timestamp(meta.get("publishedAt", meta.get("published")), tz)
        if meta.get("draft") or meta.get("hidden") or published > now:
            continue
        relative = path.relative_to(source / "posts")
        post_id = article_id(relative)
        series_id = meta.get("series")
        if series_id not in definitions:
            series_id = None
        elif isinstance(meta.get("seriesOrder"), (int, float)):
            series_order[post_id] = meta["seriesOrder"]
        category = str(meta.get("category") or definitions.get(series_id, {}).get("defaultCategory") or "未分类").strip()
        category = unicodedata.normalize("NFC", category)
        tags = sorted({unicodedata.normalize("NFC", str(tag).strip()) for tag in (meta.get("tags") or []) if str(tag).strip()})
        encrypted = bool(meta.get("encrypted") or str(meta.get("password") or "").strip())
        hidden_body = encrypted and meta.get("hideHomeContent", False)
        description = "该文章内容已加密，请输入密码后查看。" if hidden_body else meta.get("description") or ""
        updated = meta.get("updatedAt", meta.get("updated"))
        body_url = None
        cover = meta.get("image") or meta.get("cover")

        def resolve(value):
            if not isinstance(value, str) or not article_url(value, image=True):
                return {"url": ""}
            try:
                directory = source / "post-assets" / relative.parent
                image = None if encrypted else imported_image(value, directory, output, imported)
                image = image or article_image(value, output, relative.parent)
                if not valid_image_url(image["url"]):
                    return {"url": ""}
                if max(image["width"], image["height"]) > 32768:
                    image.update(width=0, height=0)
                return image
            except (OSError, ValueError, KeyError, Image.DecompressionBombError):
                return {"url": ""}

        cover_image = resolve(cover) if cover and not hidden_body else None
        cover_url = cover_image["url"] or None if cover_image else None
        if cover_image and not cover_url:
            report.warn(Source(path.relative_to(source).as_posix(), 1), "MD_COVER",
                        "封面不存在或地址无效，已省略封面。请检查文章头部的 image 或 cover。")
        if encrypted:
            word_count = None if hidden_body else count_words(body)
        else:
            directory = relative.parent.as_posix()
            parser = Article(resolve, source / "snippets", directory, tree_root=source / "code-trees",
                             report=report, path=path.relative_to(source).as_posix(), first_line=first_line)
            article = parser.parse(body, mdx=path.suffix.lower() == ".mdx")
            word_count = words_from_blocks(article["blocks"])
            if not description:
                description = summary_from_blocks(article["blocks"])
            if cover_url:
                article["cover"] = {**cover_image, "alt": str(meta["title"])}
            name = "articles/" + identifier("post", post_id)
            articles[name] = article
            article_paths[name] = parser.origin.path
            body_url = name
        posts.append({
            "id": post_id, "title": str(meta["title"]), "published_at": published.isoformat(),
            "updated_at": timestamp(updated, tz).isoformat() if updated else None,
            "description": description, "category_id": identifier("category", category),
            "category_name": category, "tags": tags, "series_id": series_id,
            "word_count": word_count,
            "pinned": bool(meta.get("pinned")), "encrypted": encrypted,
            "cover_url": cover_url, "body_url": body_url,
        })
        if meta.get("license") is not None:
            posts[-1]["license"] = license_override(meta["license"], data["article"], post_id)
    moments = moment_feed(source, output, data["moments"], now, report)
    # 动态和文章共用同一批图表、公式与代码排版，复用上次发布的公式缓存。
    documents = {**articles, "moments": moments}
    figures = render_figures(documents, output, report)
    highlight_code(documents, report)
    for item in moments["items"]:
        try:
            validate_article(item)
            item["text"] = search_from_blocks(item["blocks"])
        except (ValueError, RecursionError) as exc:
            raise ValueError(f"moments/{item['id']}.md: {exc}") from exc
    if imported:
        referenced = set(image_urls(articles))
        figures.update({path: data for path, data in imported.items() if path.relative_to(output).as_posix() in referenced})
    albums = data["albums"]
    albums["items"] = []
    details = {}
    if albums["enabled"]:
        for item, detail, hidden in scan_albums(source, output, figures):
            item["tags"] = normalized_tags(item["tags"])
            details[f"albums/{item['id']}"] = {**item, **detail}
            if not hidden:
                albums["items"].append(item)
        albums["items"].sort(key=lambda item: item["title"].casefold())
        albums["items"].sort(key=lambda item: item["date"], reverse=True)
    albums["tags"] = filter_tags(albums["items"])
    bodies = {}
    for post in posts:
        if name := post["body_url"]:
            try:
                bodies[name] = article_json(articles[name])
            except (ValueError, RecursionError) as exc:
                raise ValueError(f"{article_paths[name]}: {exc}") from exc
            version = hashlib.sha256(bodies[name].encode()).hexdigest()[:12]
            post["body_url"] = f"config/{name}.json?v={version}"
    posts.sort(key=publication_order)
    if len({p["id"] for p in posts}) != len(posts):
        raise ValueError("文章 ID 重复，请检查 index.md 与同名文章")

    add_reading_links(posts, series_order, data["article"])
    data["post_list"]["article"] = data["article"]
    categories = Counter(p["category_name"] for p in posts)
    tags = Counter(t for p in posts for t in p["tags"])
    series = Counter(p["series_id"] for p in posts if p["series_id"])
    dates = [datetime.fromisoformat(p["published_at"]) for p in posts]
    activity = [max(datetime.fromisoformat(p["published_at"]), datetime.fromisoformat(p["updated_at"] or p["published_at"])) for p in posts]
    calendar = Counter(moment.date().isoformat() for moment in dates)
    started = min(dates).date() if dates else None
    if site["started_on"]:
        started = date.fromisoformat(site["started_on"])
    stats = {
        "posts": len(posts), "moments": len(moments["items"]), "categories": len(categories),
        "tags": len(tags), "series": len(series), "words": sum(p["word_count"] or 0 for p in posts),
        "started_on": started.isoformat() if started else None,
        "running_days": max(0, (now.date() - started).days) if started else 0,
        "last_activity": max(activity).date().isoformat() if activity else "—",
    }
    files = {
        "banner": images, "fonts": fonts, "post_list": data["post_list"], "sidebar": data["sidebar"],
        "display": data["display"], "footer": footer, "top_bar": top_bar, "home_text": home_text,
        "profile": profile, "announcement": announcement, "music": music, "friends": friends, "moments": moments,
        "anime": anime, "compass": compass, "albums": albums,
        "categories": [{"id": identifier("category", name), "name": name, "count": count} for name, count in sorted(categories.items())],
        "tags": [{"id": identifier("tag", name), "name": name, "count": count} for name, count in sorted(tags.items())],
        "series": [{"id": sid, "name": definitions[sid].get("title", sid), "count": count} for sid, count in sorted(series.items(), key=lambda item: definitions[item[0]].get("title", item[0]))],
        "stats": stats, "posts": posts, "archive": archive_index(posts),
        "calendar": [{"date": day, "count": count} for day, count in sorted(calendar.items())],
    }
    return SiteFiles({**articles, **details, **files}, bodies, figures, report.entries)


def render_index(output, site):
    # 只更新两个带标记的区块，保留入口页加载器和 WASM 构建信息。
    path = output / "index.html"
    html = (path if path.exists() else OUTPUT / "index.html").read_text(encoding="utf-8")
    name = escape(site["name"])
    head = [f"<title>{name}</title>", f'<meta name="description" content="{escape(site["description"])}">']
    icon = public_image(site["icon"], output) or "data:,"
    head.append(f'<link rel="icon" href="{escape(icon)}">')
    loader = [f'<h1 class="loader-title">{name}</h1>', f'<p class="loader-meta">Qt for WebAssembly · {name}</p>']
    for block, lines, indent in [("head", head, "    "), ("loader", loader, "        ")]:
        start, end = f"<!-- site:{block} -->", f"<!-- /site:{block} -->"
        if html.count(start) != 1 or html.count(end) != 1 or html.index(start) >= html.index(end):
            raise ValueError(f"{path} 缺少有效的 {block} 配置标记")
        before, after = html.split(start)
        html = before + start + ("\n" + indent).join(["", *lines, ""]) + end + after.split(end)[1]
    return html


def json_files(directory, objects):
    bodies = objects.bodies if isinstance(objects, SiteFiles) else {}

    def encode(name, value):
        if name.startswith("articles/"):
            return bodies[name] if name in bodies else article_json(value)
        return json.dumps(value, ensure_ascii=False, indent=2) + "\n"

    return {directory / "config" / f"{name}.json": encode(name, value) for name, value in objects.items()}


def publication(output, config, files):
    # 解析异常时仍能预览诊断，但不能用占位内容覆盖已发布的正文。
    for diagnostic in files.diagnostics:
        if diagnostic.code == "MD_INTERNAL":
            raise ValueError(f"正文生成异常，已停止发布。{diagnostic}")
    plan = json_files(output, files)
    plan.update(files.images)

    # 只清理生成器命名的旧资源，正文下架、转草稿或加密后也要移除已发布的明文。
    def collect(directory, pattern, error, owns=None):
        if not directory.resolve().is_relative_to(output.resolve()):
            raise ValueError(error)
        for path in directory.glob("*"):
            if path not in plan and re.fullmatch(pattern, path.name) and (not owns or owns(path)):
                plan[path] = None

    collect(output / "Images/Imported", r"[a-f0-9]{24}\.(png|jpg|webp|gif|avif)", "导入图片发布路径越界")
    collect(output / "Images/Diagrams", r"[a-f0-9]{24}\.(png|json)", "图表发布路径越界")
    collect(output / "Images/albums", r"[a-f0-9]{24}(\.(png|jpg|webp|gif)|-\d+\.webp)", "相册图片发布路径越界")
    collect(output / "config/albums", ALBUM_ID + r"\.json", "相册详情发布路径越界", generated_album)
    directory = output / "config/articles"
    collect(directory, r"post-[0-9a-f]{16}\.json", f"正文发布路径越界: {directory}")
    plan[output / "index.html"] = render_index(output, config["site"])
    plan[output / "player.html"] = (OUTPUT / "player.html").read_text(encoding="utf-8")
    return plan


def changed_files(plan):
    def changed(path, value):
        if value is None:
            return path.exists()
        if not path.exists():
            return True
        current = path.read_bytes() if isinstance(value, bytes) else path.read_text(encoding="utf-8")
        return current != value

    return {path: value for path, value in plan.items() if changed(path, value)}


def write_files(plan):
    """同目录暂存后替换，避免读到半写入的 JSON。"""
    staged = {}
    try:
        for path, text in plan.items():
            if text is None:
                continue
            path.parent.mkdir(parents=True, exist_ok=True)
            with NamedTemporaryFile("wb", dir=path.parent, delete=False) as tmp:
                staged[path] = Path(tmp.name)
                tmp.write(text.encode() if isinstance(text, str) else text)
        for path, text in plan.items():
            if text is None:
                path.unlink(missing_ok=True)
                continue
            tmp = staged[path]
            if path.exists():
                tmp.chmod(path.stat().st_mode)
            else:
                tmp.chmod(0o644)
            tmp.replace(path)
    finally:
        for tmp in staged.values():
            tmp.unlink(missing_ok=True)


def generate(source: Path, output: Path, now=None):
    config = load_config(source)
    files = prepare(source, output, config, now)
    write_files(changed_files(publication(output, config, files)))
    return files


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=SOURCE)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    parser.add_argument("--check", action="store_true", help="校验并列出待更新文件，不写入")
    parser.add_argument("--strict-markdown", action="store_true", help="出现文章降级诊断时退出且不写入")
    args = parser.parse_args()
    try:
        config = load_config(args.source)
        files = prepare(args.source, args.output, config)
        for diagnostic in grouped_diagnostics(files.diagnostics):
            print(diagnostic, file=sys.stderr)
        if args.strict_markdown and files.diagnostics:
            parser.exit(1, f"严格检查发现 {len(files.diagnostics)} 条文章诊断，未写入文件\n")
        changes = changed_files(publication(args.output, config, files))
        count = sum(name.startswith("articles/") for name in files)
        details = sum(name.startswith("albums/") for name in files)
        print(f"{len(files) - count - details} 份配置，{len(files['posts'])} 篇公开文章，{count} 份正文，"
              f"{details} 份相册详情，{len(changes)} 个文件有变化")
        for path, text in changes.items():
            print("删除" if text is None else "更新", path)
        if not args.check:
            write_files(changes)
            print(f"已更新 {args.output}")
    except (OSError, ValueError, KeyError, yaml.YAMLError) as exc:
        parser.exit(1, f"生成失败：{exc}\n")
