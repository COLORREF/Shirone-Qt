"""将指令转换为独立内容块或行内标签，不读取目录或执行表达式。"""
import re
from urllib.parse import urlsplit

from .article_links import link_style

_DIRECTIVE = re.compile(
    r'::(?P<block>[\w-]+)\{(?P<args>[^{}\n]*)}'
    r'|:(?P<inline>[\w-]+)\[(?P<label>[^]\n]*)]\{(?P<options>[^{}\n]*)}'
    r'|@\[code-tree(?P<tree>(?:\s+[^]\n]*)?)]\([^)\n]*\)'
)
_MEDIA = {
    "github": ("repo", "https://github.com/"),
    "youtube": ("id", "https://www.youtube.com/watch?v="),
    "bilibili": ("bvid", "https://www.bilibili.com/video/"),
    "acfun": ("acid", "https://www.acfun.cn/v/"),
    "artplayer": ("src", ""),
    "audio-reader": ("src", ""),
}


def attributes(spec):
    return {k: value.strip("\"'") for k, value in re.findall(
        r"""([\w-]+)=("[^"]*"|'[^']*'|[^\s}]+)""", spec
    )}


def media_source(value):
    """播放器仅接受站点根目录资源和 HTTPS 地址。"""
    if not value or "\\" in value:
        return False
    if value.startswith("/"):
        return not value.startswith("//")
    try:
        url = urlsplit(value)
        return url.scheme == "https" and bool(url.hostname)
    except ValueError:
        return False


def audio_span(label, src):
    if label and media_source(src):
        return {"text": label, "href": src, "audio": True}
    return {"text": label or src, **link_style({"href": src})}


def embed(text):
    """只将独占段落的指令提升为卡片，句中、标题和表格内仍然使用链接。"""
    match = _DIRECTIVE.fullmatch(text.strip())
    if not match or not match["block"]:
        return None
    attrs = attributes(match["args"])
    if match["block"] == "github":
        repo = attrs.get("repo", "")
        if re.fullmatch(r"[\w.-]+/[\w.-]+", repo, re.ASCII) and not {".", ".."}.intersection(repo.split("/")):
            return {"type": "github", "repo": repo}


def _fallback(match):
    if match["tree"] is not None:
        attrs = attributes(match["tree"])
        return {"text": attrs.get("title") or attrs.get("entry") or "代码目录", "bold": True}
    kind = match["block"] or match["inline"]
    attrs = attributes(match["args"] or match["options"] or "")
    label = match["label"] or attrs.get("title")
    if kind not in _MEDIA:
        return {"text": label or kind}
    key, prefix = _MEDIA[kind]
    target = attrs.get(key, "")
    if not target:
        return {"text": label or kind}
    if kind == "audio-reader":
        return audio_span(label, target)
    url = prefix + target
    if kind == "bilibili" and attrs.get("p", "").isdigit():
        url += "?p=" + attrs["p"]
    link = link_style({"href": url})
    return {"text": label or (target if link else kind), **link}


def directive(state, silent):
    match = _DIRECTIVE.match(state.src, state.pos, state.posMax)
    if not match:
        return False
    if not silent:
        state.push("directive", "", 0).meta = _fallback(match)
    state.pos = match.end()
    return True


def directive_text(text):
    return _DIRECTIVE.sub(lambda match: match[0] if match.start() and text[match.start() - 1] == "`"
                          else _fallback(match)["text"], text)
