"""部署前运行：python build_static.py。仅依赖 PyYAML，不依赖 Django。"""
from __future__ import annotations

import argparse
import hashlib
import json
import unicodedata
from collections import Counter
from datetime import date, datetime, time
from pathlib import Path
from urllib.parse import urlsplit
from zoneinfo import ZoneInfo

import yaml

from wordcount import count_words, summary_from_markdown

BASE = Path(__file__).resolve().parent


def read_post(path):
    text = path.read_text(encoding="utf-8-sig")
    if not text.startswith("---\n") or "\n---" not in text[4:]:
        raise ValueError(f"{path}: 缺少 Markdown frontmatter")
    head, body = text[4:].split("\n---", 1)
    return yaml.safe_load(head) or {}, body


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
    if urlsplit(value).scheme in ("http", "https"):
        return value
    path = value.lstrip("/")
    if relative_dir is not None and not value.startswith("/") and not path.startswith("Images/"):
        path = (Path("Images/Posts") / relative_dir / value).as_posix()
    target = (output / path).resolve()
    if not target.is_relative_to(output.resolve()):
        raise ValueError(f"图片路径越界: {value}")
    if not target.is_file():
        return None
    # 资源更新后可直接刷新，不依赖程序重编译或清空浏览器缓存。
    version = hashlib.sha256(target.read_bytes()).hexdigest()[:12]
    return target.relative_to(output.resolve()).as_posix() + "?v=" + version


def generate(source: Path, output: Path, now=None):
    config = source / "config"
    def load(name):
        return json.loads((config / f"{name}.json").read_text(encoding="utf-8"))
    home_text = load("home_text")
    tz = ZoneInfo(home_text.get("timezone", "Asia/Shanghai"))
    now = now.astimezone(tz) if now else datetime.now(tz)
    home_text["today"] = now.date().isoformat()
    output.mkdir(parents=True, exist_ok=True)
    config_output = output / "config"
    config_output.mkdir(parents=True, exist_ok=True)
    profile, announcement, music = load("profile"), load("announcement"), load("music")
    footer = load("footer")
    footer["copyright"] = footer["copyright"].format(year=now.year, name=profile["name"])
    profile["avatar_url"] = public_image(profile.get("avatar_url"), output)
    for track in music.get("tracks", []):
        track["cover_url"] = public_image(track.get("cover_url"), output)

    definitions = {}
    for path in sorted((source / "series").glob("*.md")):
        definitions[path.stem] = read_post(path)[0]

    posts = []
    for path in sorted((source / "posts").rglob("*")):
        if path.suffix.lower() not in (".md", ".mdx"):
            continue
        meta, body = read_post(path)
        published = timestamp(meta.get("publishedAt", meta.get("published")), tz)
        if meta.get("draft") or meta.get("hidden") or published > now:
            continue
        relative = path.relative_to(source / "posts")
        post_id = relative.with_suffix("").as_posix()
        if relative.stem == "index":
            post_id = relative.parent.as_posix()
        series_id = meta.get("series")
        if series_id not in definitions:
            series_id = None
        category = str(meta.get("category") or definitions.get(series_id, {}).get("defaultCategory") or "未分类").strip()
        category = unicodedata.normalize("NFC", category)
        tags = sorted({unicodedata.normalize("NFC", str(tag).strip()) for tag in (meta.get("tags") or []) if str(tag).strip()})
        encrypted = bool(meta.get("encrypted"))
        hidden_body = encrypted and meta.get("hideHomeContent", False)
        description = ("该文章内容已加密，请输入密码后查看。" if hidden_body else
                       meta.get("description") or ("" if encrypted else summary_from_markdown(body, 160)))
        updated = meta.get("updatedAt", meta.get("updated"))
        posts.append({
            "id": post_id, "title": str(meta["title"]), "published_at": published.isoformat(),
            "updated_at": timestamp(updated, tz).isoformat() if updated else None,
            "description": description, "category_id": identifier("category", category),
            "category_name": category, "tags": tags, "series_id": series_id,
            "word_count": None if hidden_body else count_words(body),
            "pinned": bool(meta.get("pinned")), "encrypted": encrypted,
            "cover_url": None if hidden_body else public_image(meta.get("image") or meta.get("cover"), output, relative.parent),
        })
    posts.sort(key=lambda p: (not p["pinned"], -datetime.fromisoformat(p["published_at"]).timestamp(), p["id"]))
    if len({p["id"] for p in posts}) != len(posts):
        raise ValueError("文章 ID 重复，请检查 index.md 与同名文章")

    categories = Counter(p["category_name"] for p in posts)
    tags = Counter(t for p in posts for t in p["tags"])
    series = Counter(p["series_id"] for p in posts if p["series_id"])
    moments = 0
    for path in (source / "moments").glob("*.md"):
        meta, _ = read_post(path)
        published = timestamp(meta.get("publishedAt", meta.get("published", meta.get("date"))), tz)
        moments += not meta.get("draft") and not meta.get("hidden") and published <= now
    dates = [datetime.fromisoformat(p["published_at"]) for p in posts]
    activity = [max(datetime.fromisoformat(p["published_at"]), datetime.fromisoformat(p["updated_at"] or p["published_at"])) for p in posts]
    calendar = Counter(moment.date().isoformat() for moment in dates)
    stats = {
        "posts": len(posts), "moments": moments, "categories": len(categories),
        "tags": len(tags), "series": len(series), "words": sum(p["word_count"] or 0 for p in posts),
        "started_on": min(dates).date().isoformat() if dates else None,
        "running_days": max(0, (now.date() - min(dates).date()).days) if dates else 0,
        "last_activity": max(activity).date().isoformat() if activity else "—",
    }
    files = {
        "display": load("display"), "footer": footer, "top_bar": load("top_bar"), "home_text": home_text,
        "profile": profile, "announcement": announcement, "music": music,
        "categories": [{"id": identifier("category", name), "name": name, "count": count} for name, count in sorted(categories.items())],
        "tags": [{"id": identifier("tag", name), "name": name, "count": count} for name, count in sorted(tags.items())],
        "series": [{"id": sid, "name": definitions[sid].get("title", sid), "count": count} for sid, count in sorted(series.items(), key=lambda item: definitions[item[0]].get("title", item[0]))],
        "stats": stats, "posts": posts,
        "calendar": [{"date": day, "count": count} for day, count in sorted(calendar.items())],
    }
    for name, data in files.items():
        (config_output / f"{name}.json").write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    return files


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=BASE / "content/shirone")
    parser.add_argument("--output", type=Path, default=BASE / "www")
    args = parser.parse_args()
    files = generate(args.source, args.output)
    print(f"已生成 {len(files)} 个静态配置，{len(files['posts'])} 篇公开文章 → {args.output}")
