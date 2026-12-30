"""在公开文章列表上生成阅读链与推荐。只发布标识，标题、日期等沿用文章索引。"""
from collections import Counter, defaultdict
from datetime import datetime
from math import log2
from urllib.parse import urlsplit


def license_override(value, defaults, slug):
    """只导出声明允许的字段，避免将其他 frontmatter 带入公开索引。"""
    if isinstance(value, str):
        value = {"name": value}
    elif isinstance(value, bool):
        value = {"enable": value}
    if not isinstance(value, dict):
        raise ValueError(f"{slug} 的 license 应为协议名称、开关或对象")
    author = value.get("author") or {}
    if isinstance(author, str):
        author = {"name": author}
    if not isinstance(author, dict):
        raise ValueError(f"{slug} 的 license.author 应为作者名或对象")

    def link(url):
        url = str(url or "").strip()
        parts = urlsplit(url)
        if url and (parts.scheme not in ("http", "https") or not parts.hostname):
            raise ValueError(f"{slug} 的版权链接应为 HTTP(S) 地址")
        return url

    return {
        "enabled": value.get("enable", defaults["license_enabled"]),
        "name": str(value.get("name") or "").strip() or defaults["license_name"],
        "url": link(value.get("url")) or defaults["license_url"],
        "author": str(author.get("name") or "").strip(),
        "author_url": link(author.get("url")),
        "source": link(value.get("source")),
    }


def stable_rank(seed):
    # 与 Shirone 的 article-discovery.ts 一致，按 JS 的 UTF-16 码元做 FNV-1a。
    units = seed.encode("utf-16-le")
    rank = 0x811c9dc5
    for i in range(0, len(units), 2):
        rank = ((rank ^ (units[i] | units[i + 1] << 8)) * 0x01000193) & 0xffffffff
    return rank


def add_reading_links(posts, order, options):
    """posts 已按置顶、发布时间、标识排序。系列内覆盖已有方向，边界保留全站邻居。"""
    series = defaultdict(list)
    dates = {}
    tags = {}
    categories = {}
    for i, post in enumerate(posts):
        slug = post["id"]
        dates[slug] = datetime.fromisoformat(post["published_at"])
        tags[slug] = {tag.lower() for tag in post["tags"]}
        categories[slug] = post["category_name"].lower()
        post["reading"] = {
            "prev": posts[i + 1]["id"] if i + 1 < len(posts) else None,
            "next": posts[i - 1]["id"] if i else None,
        }
        if post["series_id"]:
            series[post["series_id"]].append(post)

    for members in series.values():
        members.sort(key=lambda p: (order.get(p["id"], float("inf")), dates[p["id"]], p["id"]))
        for left, right in zip(members, members[1:]):
            left["reading"]["next"] = right["id"]
            right["reading"]["prev"] = left["id"]

    # 标签越少见，相关度越高。同分沿用公开索引的顺序。
    frequency = Counter(tag for values in tags.values() for tag in values)
    weights = {tag: 2 + log2((len(posts) + 1) / count) for tag, count in frequency.items()}
    for post in posts:
        current = post["id"]
        candidates = [slug for slug in tags if slug != current]
        related = []
        if options["related_count"]:
            scores = {}
            for slug in candidates:
                score = sum(weights[tag] for tag in sorted(tags[current] & tags[slug]))
                if categories[current] != "未分类" and categories[current] == categories[slug]:
                    score += 1
                if score:
                    scores[slug] = score
            related = sorted(scores, key=scores.get, reverse=True)[:options["related_count"]]
        random = []
        if options["random_count"]:
            remaining = (slug for slug in candidates if slug not in related)
            random = sorted(remaining, key=lambda slug: (stable_rank(current + "\0" + slug), slug))[:options["random_count"]]
        post["reading"].update(related=related, random=random)
