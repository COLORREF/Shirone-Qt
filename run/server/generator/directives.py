"""将指令转换为独立内容块或行内标签，不读取目录或执行表达式。"""
import re
from urllib.parse import parse_qs, urlsplit

from .article_links import article_url, link_style
from .extensions import DIRECTIVES, EXTENSIONS, POSTER_OPTIONS, VIDEO_DIRECTIVES

_DIRECTIVE = re.compile(
    r'::(?P<block>[\w-]+)\{(?P<args>[^{}\n]*)}'
    r'|:(?P<inline>[\w-]+)\[(?P<label>[^]\n]*)]\{(?P<options>[^{}\n]*)}'
    r'|(?:@\[|\[@)code-tree(?P<tree>(?:\s+[^]\n]*)?)]\((?P<dir>[^)\n]+)\)'
)
# 官网首页或应用清单公布的图标。导出时只写入地址，不下载图片。
_VIDEO_LOGOS = {
    "youtube": "https://www.gstatic.com/youtube/img/branding/favicon/favicon_144x144_v2.png",
    "bilibili": "https://i0.hdslb.com/bfs/static/jinkela/long/images/favicon.ico",
    "acfun": "https://cdn.aixifan.com/ico/favicon.ico",
}


def attributes(spec):
    return {k: value.strip("\"'") for k, value in re.findall(
        r"""([\w-]+)=("[^"]*"|'[^']*'|[^\s}]+)""", spec
    )}


def media_source(value):
    """播放器仅接受站点根目录资源和 HTTPS 地址。"""
    return article_url(value, media=True) is not None


def audio_span(label, src):
    if label and media_source(src):
        return {"text": label, "href": src, "audio": True}
    return {"text": label or src, **link_style({"href": src})}


def video_block(kind, attrs):
    title = attrs.get("title") or ""
    preload = (attrs.get("preload") or "none").lower()
    if preload not in ("none", "auto"):
        return None
    if kind == "youtube":
        key = attrs.get("id", "")
        if not re.fullmatch(r"[A-Za-z0-9_-]{11}", key):
            return None
        source = "https://www.youtube.com/watch?v=" + key
        player = f"https://www.youtube-nocookie.com/embed/{key}?rel=0&modestbranding=1"
        label = "YouTube"
    elif kind == "bilibili":
        key, part = attrs.get("bvid", ""), attrs.get("p", "1")
        if not re.fullmatch(r"BV[1-9A-HJ-NP-Za-km-z]{10}", key) or not re.fullmatch(r"[1-9][0-9]{0,14}", part):
            return None
        source = f"https://www.bilibili.com/video/{key}?p={part}"
        player = f"https://player.bilibili.com/player.html?bvid={key}&p={part}&high_quality=1&danmaku=0"
        label = "Bilibili"
    elif kind == "acfun":
        key = attrs.get("acid", "").lower()
        if not re.fullmatch(r"ac[1-9][0-9]*", key):
            return None
        source = "https://www.acfun.cn/v/" + key
        player = "https://www.acfun.cn/player/" + key
        if not media_source(player):
            return None
        label = "AcFun"
    elif kind == "artplayer":
        source = player = attrs.get("src", "")
        if not media_source(source):
            return None
        label = urlsplit(source).hostname or "视频源"
    else:
        return None
    block = {"type": "video", "title": title or label, "provider": kind, "label": label,
             "href": source, "src": player, "preload": preload}
    if kind == "artplayer":
        if attrs.get("poster"):
            block["poster"] = attrs["poster"]
        if options := {key: attrs[key] for key in POSTER_OPTIONS if key in attrs}:
            block["poster_options"] = options
    if kind in _VIDEO_LOGOS:
        block["logo_url"] = _VIDEO_LOGOS[kind]
    return block


def html_video(tag, src, attrs):
    """第三方 iframe 只复用已知平台的标识，链接及播放参数由本站构造。"""
    if tag == "iframe" and src.startswith("//"):
        src = "https:" + src
    if not media_source(src):
        return None
    if tag == "video":
        preload = "auto" if attrs.get("preload") == "auto" else "none"
        return video_block("artplayer", {**attrs, "src": src, "preload": preload})
    url = urlsplit(src)
    title = attrs.get("title")
    if url.hostname in ("www.youtube.com", "www.youtube-nocookie.com") and url.path.startswith("/embed/"):
        return video_block("youtube", {"id": url.path[7:], "title": title})
    if url.hostname == "player.bilibili.com" and url.path == "/player.html":
        query = parse_qs(url.query)
        bvid, part = query.get("bvid", [""])[0], query.get("p", ["1"])[0]
        return video_block("bilibili", {"bvid": bvid, "p": part, "title": title})
    if url.hostname == "www.acfun.cn" and url.path.startswith("/player/"):
        return video_block("acfun", {"acid": url.path[8:], "title": title})


def repository_name(attrs):
    repo = attrs.get("repo", "")
    if (len("https://github.com/" + repo) <= 4096 and re.fullmatch(r"[\w.-]+/[\w.-]+", repo, re.ASCII)
            and not {".", ".."}.intersection(repo.split("/"))):
        return repo


def _video_directive(kind, attrs):
    if attrs.get("title", "").strip():
        return video_block(kind, attrs)


def embed(text, *, warn=None, line=1):
    """解析单行卡片，句中、标题和表格内仍然使用链接。"""
    match = _DIRECTIVE.fullmatch(text.strip())
    if not match or match["inline"]:
        return None
    kind = match["block"] or "code-tree"
    attrs = attributes(match["args"] or match["tree"] or "")
    if match["dir"]:
        attrs["dir"] = match["dir"]
    if kind == "code-tree" and attrs.get("dir"):
        block = {"type": kind, "attrs": attrs}
    elif kind == "github" and (repo := repository_name(attrs)):
        block = {"type": kind, "repo": repo}
    else:
        block = _video_directive(kind, attrs)
    if block and warn and attrs.keys() - EXTENSIONS[DIRECTIVES[kind]].attributes:
        warn("MD_DIRECTIVE_ATTRIBUTE", "已忽略未支持的指令属性，请核对参数。", line)
    return block


def emit_block(state, start, after, block):
    """扩展语法共用的块入口，保留原始行范围供后续诊断。"""
    token = state.push("embed", "", 0)
    token.meta = block
    token.map = [start, after]
    state.line = after
    return True


def embed_rule(state, start, end, silent):
    if state.is_code_block(start):
        return False
    line = state.src[state.bMarks[start] + state.tShift[start]:state.eMarks[start]]
    if not line.startswith(("::", "@[", "[@")):
        return False
    block = embed(line, warn=None if silent else state.env.get("warn"), line=start + 1)
    if not block:
        return False
    return silent or emit_block(state, start, start + 1, block)


def _fallback(match):
    if match["tree"] is not None:
        attrs = attributes(match["tree"])
        return {"text": attrs.get("title") or attrs.get("entry") or "代码目录", "bold": True}
    kind = match["block"] or match["inline"]
    attrs = attributes(match["args"] or match["options"] or "")
    label = match["label"] or attrs.get("title")
    if kind == "audio-reader":
        src = attrs.get("src", "").strip()
        if match["inline"] and label and label.strip() and media_source(src):
            return audio_span(label.strip(), src)
        return {"text": match[0]}
    if kind == "github":
        if repo := repository_name(attrs):
            return {"text": label or repo, "href": "https://github.com/" + repo}
        return {"text": label or attrs.get("repo") or "GitHub"}
    if kind in VIDEO_DIRECTIVES:
        if video := _video_directive(kind, attrs):
            return {"text": label, "href": video["href"]}
        return {"text": match[0]}
    return {"text": label or "〔此处内容暂时无法显示〕"}


def directive(state, silent):
    match = _DIRECTIVE.match(state.src, state.pos, state.posMax)
    if not match:
        return False
    if not silent:
        token = state.push("directive", "", 0)
        token.meta = _fallback(match)
        kind = match["block"] or match["inline"] or "code-tree"
        if kind not in DIRECTIVES:
            token.info = "MD_DIRECTIVE_UNKNOWN"
        elif kind != "code-tree" and not token.meta.get("href"):
            token.info = "MD_DIRECTIVE_INVALID"
    state.pos = match.end()
    return True


def directive_text(text):
    return _DIRECTIVE.sub(lambda match: match[0] if match.start() and text[match.start() - 1] == "`"
                          else _fallback(match)["text"], text)
