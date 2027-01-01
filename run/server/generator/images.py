"""生成站点图片地址和版本，并按引用场景读取尺寸或校验图片。"""
import hashlib
from io import BytesIO
from pathlib import Path
from urllib.parse import quote, unquote, urlsplit
from xml.etree import ElementTree

from PIL import Image, UnidentifiedImageError

from .article_links import valid_image_url


def webp_bytes(image, quality):
    buffer = BytesIO()
    image.save(buffer, format="WEBP", quality=quality)
    return buffer.getvalue()


def cached_webp(path, *, max_side, min_side=1):
    """只复用生成目录内能正常解码、长边符合要求的单帧预览图。"""
    if path.is_file() and not path.is_symlink():
        try:
            cached = path.read_bytes()
            with Image.open(BytesIO(cached), formats=["WEBP"]) as image:
                if min_side <= max(image.size) <= max_side and not image.is_animated:
                    image.load()
                    return cached
        except (OSError, ValueError, Image.DecompressionBombError):
            pass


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
