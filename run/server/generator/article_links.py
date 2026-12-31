"""将源文件相对链接映射为站内文章地址，不暴露源文件目录。"""
from posixpath import normpath
from urllib.parse import quote, unquote, urlsplit


def article_url(href, *, media=False, image=False):
    """与 Qt 的正文入口共用来源限制。返回已拆分的地址供转换器继续处理。"""
    if (not href or len(href) > 4096 or "\\" in href or href.startswith("//")
            or any(ord(c) < 32 for c in href)):
        return None
    try:
        url = urlsplit(href)
        if url.username is not None or url.port == 0:
            return None
    except ValueError:
        return None
    if url.scheme:
        if not media and not image and url.scheme == "mailto":
            return url
        if url.hostname and (url.scheme == "https" or not media and url.scheme == "http"):
            return url
        return None
    path = unquote(url.path)
    if path.startswith("//") or "\\" in path or (media and (not href.startswith("/") or ".." in path.split("/"))):
        return None
    return url


def link_style(attrs, directory=""):
    href = (attrs.get("href") or "").strip()
    url = article_url(href)
    if not url:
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
