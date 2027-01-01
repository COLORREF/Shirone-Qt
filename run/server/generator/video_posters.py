"""在公开正文排版后为本地视频生成静态封面，不访问外部视频或播放列表。"""
from functools import cache
import re
from urllib.parse import unquote

from .article_links import article_url
from .file_plan import FileCopy
from .images import cached_webp, webp_bytes
from .processing import article_nodes
from .video_frames import duration_ms, poster_frame

POSTER_DIR = "Images/video-posters"
POSTER_PATTERN = r"[a-f0-9]{24}-\d+(?:-\d+s?)?\.webp"
MAX_SIDE = 1280
_VIDEO_ERRORS = (ImportError, OSError, ValueError, RuntimeError, OverflowError)


def _local_file(root, path):
    try:
        source = (root / unquote(path).lstrip("/")).resolve()
        if source.is_relative_to(root) and source.is_file():
            return source
    except (OSError, ValueError, RuntimeError):
        return None


def _options(options, length, node, report):
    start_ms = 0
    time = options.get("poster_time", "0").strip()
    match = re.fullmatch(r"([0-9]{1,10})(?:\.([0-9]{1,3}))?", time)
    if match:
        start_ms = int(match[1]) * 1000 + int((match[2] or "").ljust(3, "0"))
    if not match or (length and start_ms >= length):
        report.warn_node(node, "MD_VIDEO_POSTER",
                         "poster_time 应为视频时长内的非负秒数，最多三位小数，已从首帧开始。")
        start_ms = 0
    skip = options.get("poster_skip_solid", "false").strip().lower()
    if skip not in ("true", "false"):
        report.warn_node(node, "MD_VIDEO_POSTER", "poster_skip_solid 应为 true 或 false，已关闭跳过纯色。")
    return start_ms, skip == "true"


def render_video_posters(documents, output, report):
    assets = {}
    root = output.resolve()
    if not (root / POSTER_DIR).resolve().is_relative_to(root):
        raise ValueError("视频封面发布路径越界")

    @cache
    def duration(source):
        try:
            return duration_ms(source)
        except _VIDEO_ERRORS:
            return None

    @cache
    def digest(source):
        with source.open("rb") as stream:
            return FileCopy.scan(stream).digest[:24]

    @cache
    def generate(source, start_ms, skip_solid):
        # 同一原片的多个截帧位置共用摘要。旧版黑帧自动快进的封面不能当作首帧复用。
        try:
            variant = f"{start_ms}{'s' if skip_solid else ''}"
            url = f"{POSTER_DIR}/{digest(source)}-{MAX_SIDE}-{variant}.webp"
            target = output / url
            if target not in assets:
                assets[target] = cached_webp(target, max_side=MAX_SIDE) or webp_bytes(
                    poster_frame(source, start_ms, skip_solid, MAX_SIDE), 85)
            return url
        except _VIDEO_ERRORS:
            return None

    for node in article_nodes(documents, lambda item: item.get("type") == "video"):
        if node.get("provider") != "artplayer":
            continue
        options = node.pop("poster_options", {})
        url = article_url(node["src"], media=True)
        if not url or url.scheme:
            continue
        if source := _local_file(root, url.path):
            length = duration(source)
            if length and 0 < length < 2_147_483_648_000:
                node["duration_seconds"] = max(1, length // 1000)
            if node.get("poster"):
                continue
            start_ms, skip_solid = _options(options, length, node, report)
            if poster := generate(source, start_ms, skip_solid):
                node["poster"] = poster
        if not node.get("poster"):
            report.warn_node(node, "MD_VIDEO_POSTER",
                             "无法截取本地视频封面，已保留播放入口。请检查视频、PyAV 或指定 poster。")
    return assets
