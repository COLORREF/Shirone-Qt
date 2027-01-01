"""在公开正文排版后为本地视频生成静态封面，不访问外部视频或播放列表。"""
import subprocess
from functools import cache
from io import BytesIO
from urllib.parse import unquote

from PIL import Image

from .article_links import article_url
from .file_plan import FileCopy
from .images import cached_webp, webp_bytes
from .processing import article_nodes

POSTER_DIR = "Images/video-posters"
POSTER_PATTERN = r"[a-f0-9]{24}-\d+\.webp"
MAX_SIDE = 1280


def _frame(executable, path, *, seek=None):
    # 限制输入协议和容器，拒绝让播放列表或图像序列间接读取其他资源。
    command = [
        executable, "-nostdin", "-loglevel", "error", "-protocol_whitelist", "file",
        "-format_whitelist", "mov,matroska,webm,avi,ogg,mpegts,flv,asf,mpeg",
    ]
    if seek is not None:
        command.extend(["-ss", str(seek)])
    # 选择首条非附图视频轨。用单帧 PPM 管道交给 Pillow，预览和 --check 都不落盘。
    scale = f"scale='min(iw,{MAX_SIDE})':'min(ih,{MAX_SIDE})':force_original_aspect_ratio=decrease"
    command.extend(["-i", str(path), "-map", "0:V:0", "-frames:v", "1", "-vf", scale,
                    "-c:v", "ppm", "-f", "image2pipe", "pipe:1"])
    result = subprocess.run(command, check=True, timeout=15, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    with Image.open(BytesIO(result.stdout), formats=["PPM"]) as frame:
        return frame.copy()


def _extract(path):
    from imageio_ffmpeg import get_ffmpeg_exe

    executable = get_ffmpeg_exe()
    image = _frame(executable, path)
    # 片头接近全黑时尝试半秒处的画面。极短片或无法定位时仍用首帧。
    if image.convert("L").getextrema()[1] < 24:
        try:
            image = _frame(executable, path, seek=0.5)
        except (OSError, ValueError, subprocess.SubprocessError):
            pass
    return webp_bytes(image, 85)


def _poster(source, output, assets):
    with source.open("rb") as stream:
        digest = FileCopy.scan(stream).digest[:24]
    url = f"{POSTER_DIR}/{digest}-{MAX_SIDE}.webp"
    target = output / url
    if target not in assets:
        assets[target] = cached_webp(target, max_side=MAX_SIDE) or _extract(source)
    return url


def render_video_posters(documents, output, report):
    assets = {}
    root = output.resolve()
    if not (root / POSTER_DIR).resolve().is_relative_to(root):
        raise ValueError("视频封面发布路径越界")

    @cache
    def generate(source):
        # 多处引用或只有查询参数不同的同一文件，每轮发布只计算一次摘要和封面。
        try:
            if source.is_relative_to(root) and source.is_file():
                return _poster(source, output, assets)
        except (ImportError, OSError, ValueError, RuntimeError, subprocess.SubprocessError):
            pass

    for node in article_nodes(documents, lambda item: item.get("type") == "video"):
        if node.get("provider") != "artplayer" or node.get("poster"):
            continue
        url = article_url(node["src"], media=True)
        if not url or url.scheme:
            continue
        try:
            poster = generate((root / unquote(url.path).lstrip("/")).resolve())
        except (OSError, ValueError, RuntimeError):
            poster = None
        if poster:
            node["poster"] = poster
        else:
            report.warn_node(node, "MD_VIDEO_POSTER",
                             "无法截取本地视频封面，已保留播放入口。请检查视频、FFmpeg 或指定 poster。")
    return assets
