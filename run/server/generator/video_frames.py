"""从本地视频读取时长和指定时刻的画面，不依赖播放器或图形界面。"""
from contextlib import contextmanager
from fractions import Fraction


@contextmanager
def _video(path):
    import av

    # 只允许本地容器，禁止通过播放列表或图像序列间接读取其他资源。
    options = {"protocol_whitelist": "file", "format_whitelist": "mov,matroska,webm,avi,ogg,mpegts,flv,asf,mpeg"}
    try:
        with av.open(str(path), container_options=options, timeout=15) as container:
            for stream in container.streams.video:
                if not stream.disposition & av.stream.Disposition.attached_pic:
                    yield container, stream
                    return
            raise ValueError("没有可播放的视频轨")
    except av.FFmpegError as exc:
        raise OSError("无法读取视频") from exc


def duration_ms(path):
    with _video(path) as (container, stream):
        if container.duration and container.duration > 0:
            return container.duration // 1000
        if stream.duration and stream.duration > 0:
            return int(stream.duration * stream.time_base * 1000)


def _frames(container, stream, start_ms):
    if not start_ms:
        yield from container.decode(stream)
        return

    # 定位到前一个关键帧，再按显示时间找到目标时刻正在显示的帧，兼容可变帧率。
    target = (stream.start_time or 0) + Fraction(start_ms, 1000) / stream.time_base
    container.seek(int(target), stream=stream)
    frames = container.decode(stream)
    previous = None
    for frame in frames:
        if frame.pts is None:
            raise ValueError("无法定位视频帧")
        if frame.pts >= target:
            if frame.pts > target and previous is not None:
                yield previous
            yield frame
            yield from frames
            return
        previous = frame
    if previous is not None:
        yield previous


def _image(frame, max_side):
    ratio = min(1, max_side / max(frame.width, frame.height))
    image = frame.to_image(width=max(1, round(frame.width * ratio)), height=max(1, round(frame.height * ratio)))
    return image.rotate(frame.rotation, expand=True) if frame.rotation else image


def poster_frame(path, start_ms, skip_solid, max_side):
    with _video(path) as (container, stream):
        first = None
        for frame in _frames(container, stream, start_ms):
            image = _image(frame, max_side)
            # 有损编码会产生微小色差。逐通道比较，避免把同亮度的彩色画面当成纯色。
            if not skip_solid or any(high - low > 4 for low, high in image.getextrema()):
                return image
            if first is None:
                first = image
        if first is not None:
            return first
        raise ValueError("未能解码视频帧")
