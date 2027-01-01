"""按相册生成独立清单。只把允许公开的图片加入站点发布计划。"""
import json
import re
from datetime import date
from io import BytesIO

from PIL import Image, ImageOps

from .article_links import article_url
from .file_plan import FileCopy
from .posts import IMAGE_TYPES, is_encrypted

ALBUM_ID = r"[A-Za-z0-9][A-Za-z0-9_-]*"
THUMBNAIL_SIZE = 640
EXTENSIONS = {".jpg", ".jpeg", ".webp", ".png", ".gif", ".bmp", ".tif", ".tiff", ".avif"}


def _webp(image, quality):
    buffer = BytesIO()
    image.save(buffer, format="WEBP", quality=quality)
    return buffer.getvalue()


def _thumbnail(image, path):
    # 缓存以原文件的摘要和预览尺寸命名，缓存损坏时从原件重建。
    if path.is_file() and not path.is_symlink():
        try:
            cached = path.read_bytes()
            with Image.open(BytesIO(cached), formats=["WEBP"]) as thumb:
                if max(thumb.size) == min(max(image.size), THUMBNAIL_SIZE):
                    thumb.load()
                    return cached
        except (OSError, ValueError, Image.DecompressionBombError):
            pass
    image.thumbnail((THUMBNAIL_SIZE, THUMBNAIL_SIZE), Image.Resampling.LANCZOS)
    return _webp(image, 82)


def _local_photo(path, output, assets, *, cover=False):
    try:
        with path.open("rb") as stream:
            data = FileCopy.scan(stream)
            digest = data.digest[:24]
            thumb = f"Images/albums/{digest}-{THUMBNAIL_SIZE}.webp"
            stream.seek(0)
            with Image.open(stream) as image:
                if max(image.size) > 32768:
                    raise ValueError("图片尺寸超限")
                suffix = IMAGE_TYPES.get(image.format)
                # Qt 读取原图时不自动旋转。对有方向标记或缺少通用解码器的图片预先转换。
                if image.getexif().get(274, 1) != 1 or suffix in (None, "avif"):
                    image = ImageOps.exif_transpose(image)
                    if not cover:
                        data, suffix = _webp(image, 95), "webp"
                width, height = image.size
                target = output / thumb
                if target not in assets:
                    assets[target] = _thumbnail(image, target)
    except (OSError, ValueError, SyntaxError, Image.DecompressionBombError) as exc:
        raise ValueError(f"无法处理图片 {path.name}：{exc}") from exc
    if cover:
        return thumb
    url = f"Images/albums/{digest}.{suffix}"
    assets[output / url] = data
    title, *tags = path.stem.split("_")
    return {"url": url, "thumbnail": thumb, "width": width, "height": height,
            "alt": title or path.stem, "tags": [tag for tag in tags if tag]}


def _local_album(directory, output, assets):
    paths = sorted(p for p in directory.iterdir() if p.suffix.lower() in EXTENSIONS and p.is_file())
    if any(p.resolve().parent != directory.resolve() for p in paths):
        raise ValueError("照片不能指向相册目录以外的文件")
    webp = {p.stem.casefold() for p in paths if p.suffix.lower() == ".webp"}
    paths = [p for p in paths if p.stem.casefold() not in webp or p.suffix.lower() == ".webp"]
    cover = next((p for p in paths if p.stem.lower() == "cover"), None)

    def natural_order(path):
        return [int(s) if s.isdecimal() else s for s in re.split(r"(\d+)", path.name.casefold())]

    photos = [_local_photo(p, output, assets) for p in sorted(paths, key=natural_order) if p.stem.lower() != "cover"]
    cover_url = _local_photo(cover, output, assets, cover=True) if cover else ""
    return cover_url or (photos[0]["thumbnail"] if photos else ""), photos


def _external_album(info):
    def remote(value):
        url = article_url(value, image=True) if isinstance(value, str) else None
        if not url or not url.scheme or any(c.isspace() for c in value):
            raise ValueError("外链图片需要完整的 HTTP(S) 地址")
        return value

    photos = []
    if not isinstance(info.get("photos"), list):
        raise ValueError("外链相册需要 photos 列表")
    for i, photo in enumerate(info["photos"], 1):
        if not isinstance(photo, dict):
            raise ValueError(f"photos 第 {i} 项应为对象")
        src = remote(photo.get("src"))
        alt = photo.get("alt") or photo.get("title") or f"图片 {i}"
        width, height = photo.get("width", 0), photo.get("height", 0)
        if not isinstance(alt, str) or any(type(n) is not int or not 0 <= n <= 32768 for n in (width, height)):
            raise ValueError(f"请检查 photos 第 {i} 项的说明和图片尺寸")
        photos.append({"url": src, "thumbnail": remote(photo.get("thumbnail") or src),
                       "alt": alt, "width": width, "height": height})
    cover = remote(info["cover"]) if info.get("cover") else ""
    return cover or (photos[0]["thumbnail"] if photos else ""), photos


def _album(path, output, assets):
    directory = path.parent
    info = json.loads(path.read_text(encoding="utf-8-sig"))
    if not isinstance(info, dict):
        raise ValueError("相册配置应为对象")
    if not all(isinstance(info.get(k, ""), str) for k in ("title", "description", "date", "location")):
        raise ValueError("标题、说明、日期和地点应为文字")
    if not all(isinstance(info.get(k, False), bool) for k in ("hidden", "protected", "encrypted")):
        raise ValueError("hidden、protected、encrypted 应为布尔值")
    tags = info.get("tags", [])
    if not isinstance(tags, list) or not all(isinstance(tag, str) and tag.strip() for tag in tags):
        raise ValueError("tags 应为非空文字组成的列表")
    layout, columns = info.get("layout", "masonry"), info.get("columns", 3)
    if layout not in ("grid", "masonry") or type(columns) is not int or not 2 <= columns <= 4:
        raise ValueError("layout 应为 grid 或 masonry，columns 应为 2、3 或 4")
    # 与文章相同，受保护内容在扫描媒体之前截断，绝不复制密码、提示和照片地址。
    locked = info.get("protected", False) or is_encrypted(info)
    mode = info.get("mode", "local")
    if locked:
        cover, photos = "", []
    elif mode == "external":
        cover, photos = _external_album(info)
    elif mode == "local":
        cover, photos = _local_album(directory, output, assets)
    else:
        raise ValueError("mode 应为 local 或 external")
    item = {"id": directory.name, "title": info.get("title", "").strip() or directory.name,
            "description": info.get("description", "").strip(), "location": info.get("location", "").strip(),
            "date": date.fromisoformat(info["date"]).isoformat() if info.get("date") else "",
            "tags": tags, "protected": locked, "cover_url": cover, "photo_count": len(photos)}
    return item, {"layout": layout, "columns": columns, "photos": photos}, info.get("hidden", False)


def scan_albums(source, output, assets):
    root = source / "albums"
    if root.resolve().parent != source.resolve() or not (output / "Images/albums").resolve().is_relative_to(output.resolve()):
        raise ValueError("相册目录越界")
    seen = set()
    for path in sorted(root.glob("*/info.json")):
        name = path.parent.name
        if (not re.fullmatch(ALBUM_ID, name) or name.casefold() in seen or
                path.resolve().parent != root.resolve() / name or path.parent.is_symlink()):
            raise ValueError(f"{path} 相册目录名无效、越界或重复")
        seen.add(name.casefold())
        try:
            yield _album(path, output, assets)
        except (ValueError, OSError) as exc:
            raise ValueError(f"albums/{name}/info.json: {exc}") from exc


def generated_album(path):
    """相册详情按目录名命名。删除已下架的相册时保留无关 JSON。"""
    try:
        item = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return False
    return isinstance(item, dict) and item.get("id") == path.stem and isinstance(item.get("photos"), list)
