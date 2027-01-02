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
from dataclasses import dataclass
from datetime import date, datetime
from html import escape
from pathlib import Path
from urllib.parse import urlsplit
from zoneinfo import ZoneInfo

import yaml
from PIL import Image

from .albums import ALBUM_ID, generated_album
from .article import Article
from .article_links import article_url, valid_image_url
from .code_blocks import highlight_code
from .config import OUTPUT, SOURCE, load_config, validate
from .contract import SCHEMA_VERSION, validate_article
from .diagnostics import Report, Source, grouped_diagnostics
from .figures import render_figures
from .file_plan import FileCopy, changed_files, write_files
from .images import article_image, public_image
from .markdown_text import count_words, summary_from_blocks, words_from_blocks
from .posts import (
    EXTENSIONS, imported_image, is_encrypted, post_id as article_id, publication_order, read_post, timestamp,
)
from .processing import article_nodes
from .reading import add_reading_links, license_override
from .sections import (
    about_page, album_index, anime_list, compass_groups, friend_list, home_sections,
    index_moments, moment_feed, normalized_tags, showcase_pages,
)
from .video_posters import POSTER_DIR, POSTER_PATTERN, render_video_posters


def identifier(prefix, name):
    return prefix + "-" + hashlib.sha256(name.encode("utf-8")).hexdigest()[:16]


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
        if node.get("type") == "video" and "poster" in node:
            yield node["poster"]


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


@dataclass
class PostBatch:
    """供统一排版、正文编码和索引生成复用的文章数据，原稿路径仅用于诊断。"""
    posts: list
    articles: dict
    article_paths: dict
    imported: dict
    series_order: dict
    definitions: dict


def scan_posts(source, output, options, now, report):
    tz = now.tzinfo
    definitions = {}
    for path in sorted((source / "series").glob("*.md")):
        definitions[path.stem] = read_post(path)[0]

    posts, articles, imported, series_order = [], {}, {}, {}
    article_paths = {}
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
        tags = sorted(normalized_tags(str(tag) for tag in (meta.get("tags") or []) if str(tag).strip()))
        encrypted = is_encrypted(meta)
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
            posts[-1]["license"] = license_override(meta["license"], options, post_id)
    return PostBatch(posts, articles, article_paths, imported, series_order, definitions)


def typeset_documents(batch, moments, about, output, report):
    """文章、动态和关于页共用正文排版与媒体缓存。"""
    documents = {**batch.articles, "moments": moments, "about": about}
    assets = render_figures(documents, output, report)
    assets.update(render_video_posters(documents, output, report))
    highlight_code(documents, report)
    index_moments(moments)
    validate_article(about)
    if batch.imported:
        referenced = set(image_urls(batch.articles))
        assets.update({path: content for path, content in batch.imported.items()
                       if path.relative_to(output).as_posix() in referenced})
    return assets


def article_bodies(batch):
    bodies = {}
    for post in batch.posts:
        if name := post["body_url"]:
            try:
                bodies[name] = article_json(batch.articles[name])
            except (ValueError, RecursionError) as exc:
                raise ValueError(f"{batch.article_paths[name]}: {exc}") from exc
            version = hashlib.sha256(bodies[name].encode()).hexdigest()[:12]
            post["body_url"] = f"config/{name}.json?v={version}"
    return bodies


def post_indexes(batch, options, site, moment_count, now):
    posts, definitions = batch.posts, batch.definitions
    posts.sort(key=publication_order)
    if len({p["id"] for p in posts}) != len(posts):
        raise ValueError("文章 ID 重复，请检查 index.md 与同名文章")

    add_reading_links(posts, batch.series_order, options)
    categories = Counter(p["category_name"] for p in posts)
    tags = Counter(t for p in posts for t in p["tags"])
    series = Counter(p["series_id"] for p in posts if p["series_id"])
    dates = [datetime.fromisoformat(p["published_at"]) for p in posts]
    activity = [max(published, datetime.fromisoformat(post["updated_at"])) if post["updated_at"] else published
                for published, post in zip(dates, posts)]
    calendar = Counter(moment.date().isoformat() for moment in dates)
    started = min(dates).date() if dates else None
    if site["started_on"]:
        started = date.fromisoformat(site["started_on"])
    stats = {
        "posts": len(posts), "moments": moment_count, "categories": len(categories),
        "tags": len(tags), "series": len(series), "words": sum(p["word_count"] or 0 for p in posts),
        "started_on": started.isoformat() if started else None,
        "running_days": max(0, (now.date() - started).days) if started else 0,
        "last_activity": max(activity).date().isoformat() if activity else "—",
    }

    def taxonomy(kind, counts):
        return [{"id": identifier(kind, name), "name": name, "count": count} for name, count in sorted(counts.items())]

    series_items = [{"id": sid, "name": definitions[sid].get("title", sid), "count": count}
                    for sid, count in series.items()]
    return {
        "categories": taxonomy("category", categories), "tags": taxonomy("tag", tags),
        "series": sorted(series_items, key=lambda item: item["name"]),
        "stats": stats, "posts": posts, "archive": archive_index(posts),
        "calendar": [{"date": day, "count": count} for day, count in sorted(calendar.items())],
    }


def prepare(source: Path, output: Path, config, now=None):
    """仅在内存中生成发布数据，编辑器预览不改动磁盘或原始配置。"""
    if source.resolve().is_relative_to(output.resolve()) or output.resolve().is_relative_to(source.resolve()):
        raise ValueError("私有内容目录和公开目录不能相同或互相包含")
    validate(config, output)
    data = deepcopy(config)
    tz = ZoneInfo(data["site"]["timezone"])
    now = now.astimezone(tz) if now else datetime.now(tz)
    files = home_sections(data, output, now)
    friends = friend_list(data["friends"], output)
    anime = anime_list(data["anime"], output)
    compass = compass_groups(data["compass"], output)
    files.update(showcase_pages(data, output))

    report = Report()
    batch = scan_posts(source, output, data["article"], now, report)
    moments = moment_feed(source, output, data["moments"], now, report)
    files["about"] = about_page(source, output, data["about"], report)
    assets = typeset_documents(batch, moments, files["about"], output, report)
    albums, details = album_index(source, output, data["albums"], assets)
    bodies = article_bodies(batch)
    files.update(friends=friends, moments=moments, anime=anime, compass=compass, albums=albums)
    files.update(post_indexes(batch, data["article"], data["site"], len(moments["items"]), now))
    return SiteFiles({**batch.articles, **details, **files}, bodies, assets, report.entries)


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


def startup_manifest(output, configs, font_paths):
    """从本次发布的内容生成清单，正文和相册详情仍按需读取。"""
    entries = []
    directory = output / "config"
    for path in sorted((path for path in configs if path.parent == directory), key=lambda path: path.name):
        data = configs[path].encode("utf-8")
        entries.append({"path": path.relative_to(output).as_posix(), "size": len(data),
                        "version": hashlib.sha256(data).hexdigest()[:12]})

    fonts = []
    for path in dict.fromkeys(font_paths):
        entry = {"path": path}
        if not urlsplit(path).scheme:
            with (output / path).open("rb") as stream:
                font = FileCopy.scan(stream)
            entry.update(size=font.size, version=font.digest[:12])
        fonts.append(entry)
    return {"configs": entries, "fonts": fonts}


def publication(output, config, files):
    # 解析异常时仍能预览诊断，但不能用占位内容覆盖已发布的正文。
    for diagnostic in files.diagnostics:
        if diagnostic.code == "MD_INTERNAL":
            raise ValueError(f"正文生成异常，已停止发布。{diagnostic}")
    plan = json_files(output, files)
    startup = startup_manifest(output, plan, files["fonts"]["files"])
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
    collect(output / POSTER_DIR, POSTER_PATTERN, "视频封面发布路径越界")
    collect(output / "Images/albums", r"[a-f0-9]{24}(\.(png|jpg|webp|gif)|-\d+\.webp)", "相册图片发布路径越界")
    collect(output / "config/albums", ALBUM_ID + r"\.json", "相册详情发布路径越界", generated_album)
    directory = output / "config/articles"
    collect(directory, r"post-[0-9a-f]{16}\.json", f"正文发布路径越界: {directory}")
    plan[output / "index.html"] = render_index(output, config["site"])
    for name in ("player.html", "startup.js"):
        plan[output / name] = (OUTPUT / name).read_text(encoding="utf-8")
    plan[output / "startup.json"] = json.dumps(startup, ensure_ascii=False, indent=2) + "\n"
    return plan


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
