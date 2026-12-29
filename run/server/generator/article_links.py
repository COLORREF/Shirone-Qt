"""将源文件相对链接映射为站内文章地址，不暴露源文件目录。"""
from posixpath import normpath
from urllib.parse import quote, unquote, urlsplit


def link_style(attrs, directory=""):
    href = (attrs.get("href") or "").strip()
    try:
        url = urlsplit(href)
    except ValueError:
        return {}
    if not href or url.scheme not in ("", "https", "http", "mailto"):
        return {}
    if not url.scheme and not url.netloc and url.path.endswith((".md", ".mdx")):
        path = unquote(url.path)
        if not path.startswith("/"):
            path = normpath(f"/{directory or '.'}/{path}")
        slug = path.removeprefix("/posts/").lstrip("/").rsplit(".", 1)[0].removesuffix("/index")
        href = url._replace(path=f"/posts/{quote(slug)}/").geturl()
    result = {"href": href}
    if attrs.get("title"):
        result["tooltip"] = attrs["title"]
    return result
