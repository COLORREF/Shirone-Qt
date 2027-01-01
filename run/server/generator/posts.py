"""私有文章原稿和导入资源。编辑器保存与站点发布分开进行。"""
import hashlib
import ntpath
import re
from datetime import date, datetime, time
from pathlib import Path, PureWindowsPath
from urllib.parse import unquote, urlsplit

import yaml
from PIL import Image
from markdown_it import MarkdownIt

from .article import Article

HEADER = re.compile(r"\A---[ \t]*\r?\n(.*?)^---[ \t]*(?:\r?\n|\Z)", re.M | re.S)
EXTENSIONS = {".md", ".mdx"}
IMAGE_TYPES = {"PNG": "png", "JPEG": "jpg", "WEBP": "webp", "GIF": "gif", "AVIF": "avif"}


def is_encrypted(meta):
    """数字 0 等 YAML 标量也可能是密码。只有未设置、null 和空串表示无密码。"""
    return bool(meta.get("encrypted") or meta.get("password") not in (None, ""))


def split_post(text, required=False):
    match = HEADER.match(text)
    if match:
        meta = yaml.safe_load(match[1])
        if isinstance(meta, dict) or meta is None:
            return meta or {}, text[match.end():]
    if required:
        raise ValueError("缺少有效的 YAML 元数据，请在文章管理中补齐标题和发布时间")
    return {}, text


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


def publication_order(item):
    return not item["pinned"], -datetime.fromisoformat(item["published_at"]).timestamp(), item["id"]


def suggested_title(body, path):
    tokens = MarkdownIt().parse(body)
    for i, token in enumerate(tokens):
        if token.type == "heading_open" and token.tag == "h1":
            return tokens[i + 1].content.strip()
    return path.parent.name if path.stem == "index" else path.stem


def post_id(path):
    return (path.parent if path.stem == "index" else path.with_suffix("")).as_posix()


def destination(posts, slug, suffix):
    # 使用相同的保留名规则，避免在不同平台间同步原稿时出现无法检出的目录。
    reserved = ntpath.isreserved(slug) if hasattr(ntpath, "isreserved") else PureWindowsPath(slug).is_reserved()
    if not re.fullmatch(r"[\w-]+", slug) or reserved:
        raise ValueError("文章标识请使用中文、字母、数字、下划线或短横线，不能使用系统保留名称。")
    # 文章标识相对 posts 计算。单文件与目录入口共享名称，跨系统时也按大小写不敏感比较。
    key = slug.casefold()
    for path in posts.glob("*"):
        if path.name.casefold() == key or (path.suffix.lower() in EXTENSIONS and path.stem.casefold() == key):
            raise ValueError("该文章标识已经存在，请更换标识，或从列表编辑已有文章。")
    return posts / slug / ("index" + suffix.lower())


def relative_image(value):
    try:
        url = urlsplit(str(value))
    except ValueError:
        return None
    if url.scheme or url.netloc or not url.path:
        return None
    path = Path(unquote(url.path))
    if path.anchor or ".." in path.parts or not path.parts or path.parts[0] == "Images":
        return None
    return path


def attachments(original, body, cover, target):
    """仅收集正文实际引用的同目录或子目录图片，不扫描整个原稿目录。"""
    names = set()

    def collect(url):
        names.add(url)
        return {}

    Article(collect, None).parse(body)
    if cover:
        names.add(cover)
    files, skipped = {}, []
    for name in sorted(names):
        path = relative_image(name)
        if path is None:
            if not name.startswith(("/", "Images/", "https://", "http://")):
                skipped.append(name)
            continue
        source = (original.parent / path).resolve()
        if not source.is_relative_to(original.parent.resolve()) or not source.is_file():
            skipped.append(name)
            continue
        try:
            with Image.open(source) as image:
                if image.format not in IMAGE_TYPES:
                    skipped.append(name)
                    continue
                image.verify()
        except (OSError, SyntaxError):
            skipped.append(name)
            continue
        files[target / path] = source.read_bytes()
    return files, skipped


def imported_image(value, directory, output, assets):
    path = relative_image(value)
    if not path:
        return None
    source = (directory / path).resolve()
    if not source.is_relative_to(directory.resolve()) or not source.is_file():
        return None
    with Image.open(source) as image:
        suffix = IMAGE_TYPES[image.format]
        width, height = image.size
    data = source.read_bytes()
    url = f"Images/Imported/{hashlib.sha256(data).hexdigest()[:24]}.{suffix}"
    assets[output / url] = data
    return {"url": url, "width": width, "height": height}
