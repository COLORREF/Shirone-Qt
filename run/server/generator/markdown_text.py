"""Markdown/MDX 可见文本的清洗与词数统计。

约定：CJK 字符逐字计词；连续的拉丁字母/数字串计 1 词。清洗会移除 frontmatter、
围栏代码块（``` 与 ~~~，含 info string）、MDX ``import``/``export`` 语句（含多行
对象/数组）、HTML 注释与标签、图片、裸 URL，保留链接可见文本与行内代码文本。
"""

from __future__ import annotations

import re

from .directives import directive_text

_FENCE = re.compile(r"^[ \t]*(?P<fence>`{3,}|~{3,})(?P<info>.*)$")
_HTML_COMMENT = re.compile(r"(?s)<!--.*?-->")
_MODULE_START = re.compile(r"(?m)^[ \t]*(?:import|export)\b")
_HIDDEN = re.compile(r"<(script|style|template|head)\b[^>]*>.*?</\1\s*>", re.I | re.S)
_HTML_TAG = re.compile(r"<[^>]+>")
_IMAGE = re.compile(r"!\[([^\]]*)\]\([^)]*\)")
_LINK = re.compile(r"\[([^\]]*)\]\([^)]*\)")
_URL = re.compile(r"(?:https?|ftp)://\S+")
_ENTITY = re.compile(r"&(?:#\d+|#x[0-9a-fA-F]+|[A-Za-z][A-Za-z0-9]*);")
_MARKUP = re.compile(r"[#*_~`>|]+")

_CJK_RANGES = (
    (0x3040, 0x30FF),  # 日文假名
    (0x3400, 0x4DBF),  # CJK 扩展 A
    (0x4E00, 0x9FFF),  # CJK 基本区
    (0xAC00, 0xD7AF),  # 韩文音节
    (0xF900, 0xFAFF),  # 兼容汉字
    (0x20000, 0x2FA1F),  # CJK 扩展 B-F
)


def _strip_fenced_code(markdown: str) -> str:
    """逐行移除围栏代码块（``` 或 ~~~，允许 info string 与更长围栏）。

    未闭合的围栏会一直剥离到文末，避免把代码内容计入词数。
    """

    lines = markdown.splitlines(keepends=True)
    result: list[str] = []
    fence: str | None = None
    for line in lines:
        body = line.rstrip("\r\n")
        match = _FENCE.match(body)
        if fence is None:
            if match is not None:
                fence = match.group("fence")
                result.append("\n")
                continue
            result.append(line)
            continue
        closes = (
            match is not None
            and match.group("fence")[0] == fence[0]
            and len(match.group("fence")) >= len(fence)
            and not match.group("info").strip()
        )
        if closes:
            fence = None
        result.append("\n")
    return "".join(result)


def _module_statement_end(text: str, start: int) -> int:
    """返回从 ``start`` 起的 MDX 模块语句结束位置（含分号/换行）。

    跟踪引号、转义与括号深度；在顶层分号、空行或文末结束，因此多行
    ``export const x = {...};`` 也能整体剥离。不解析或执行 JS。
    """

    length = len(text)
    index = start
    depth = 0
    quote: str | None = None
    escaped = False
    while index < length:
        char = text[index]
        if quote is not None:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = None
            index += 1
            continue
        if char in "\"'`":
            quote = char
            index += 1
            continue
        if char in "([{":
            depth += 1
            index += 1
            continue
        if char in ")]}":
            if depth > 0:
                depth -= 1
            index += 1
            continue
        if char == ";" and depth == 0:
            return index + 1
        if char == "\n" and depth == 0:
            following = index + 1
            while following < length and text[following] in " \t":
                following += 1
            if following >= length or text[following] == "\n":
                return index + 1
        index += 1
    return length


def strip_mdx_preamble(text: str) -> str:
    """只略过 MDX 开头的模块声明，正文示例中的 import / export 保留原文。"""
    while match := re.match(r"\s*(?:import|export)\b", text):
        text = text[_module_statement_end(text, match.end()):]
    return text


def _strip_mdx_modules(text: str) -> str:
    """移除行首的 MDX ``import``/``export`` 语句（可跨行）。"""

    pieces: list[str] = []
    position = 0
    while True:
        match = _MODULE_START.search(text, position)
        if match is None:
            pieces.append(text[position:])
            break
        pieces.append(text[position : match.start()])
        position = _module_statement_end(text, match.start())
        pieces.append(" ")
    return "".join(pieces)


def strip_markup(markdown: str) -> str:
    """返回清洗后的 Markdown/MDX 文本（保留可见文字）。"""

    text = _strip_fenced_code(markdown)
    text = _HTML_COMMENT.sub(" ", text)
    text = _HIDDEN.sub(" ", text)
    text = _strip_mdx_modules(text)
    text = directive_text(text)
    text = _IMAGE.sub(" ", text)
    text = _LINK.sub(r"\1", text)
    text = _HTML_TAG.sub(" ", text)
    text = _URL.sub(" ", text)
    text = _ENTITY.sub(" ", text)
    return _MARKUP.sub(" ", text)


def visible_text(markdown: str) -> str:
    """清洗后的可见文本，空白折叠为单个空格。"""

    return " ".join(strip_markup(markdown).split())


def _summary_spans(spans):
    parts = []
    hidden = False
    for span in spans:
        if span.get("spoiler"):
            if not hidden:
                parts.append("…")
            hidden = True
        else:
            hidden = False
            if not span.get("note") and not span.get("formula") and not span.get("pre"):
                parts.append(span.get("text", ""))
    return "".join(parts)


def _summary_lines(blocks):
    """仅遍历初次打开正文时展示的段落，跳过代码、弹窗和收起的面板。"""
    for block in blocks:
        kind = block["type"]
        if kind in ("paragraph", "heading", "admonition"):
            yield _summary_spans(block.get("spans", []))
        if kind == "admonition" and block["kind"] == "details" and not block.get("open"):
            continue
        if kind == "tabs":
            items = block["items"]
            active = next((item for item in items if item["open"]), items[0])
            yield from _summary_lines(active["blocks"])
        elif kind == "list":
            for item in block["items"]:
                yield from _summary_lines(item["blocks"])
        elif kind == "collapse":
            yield from _summary_lines(block["items"])
        elif kind == "table":
            for row in block["rows"]:
                for cell in row:
                    if cell:
                        yield _summary_spans(cell if isinstance(cell, list) else cell["spans"])
        elif "blocks" in block:
            yield from _summary_lines(block["blocks"])


def summary_from_blocks(blocks, limit: int = 160) -> str:
    text = _URL.sub(" ", " ".join(_summary_lines(blocks)))
    return " ".join(text.split())[:limit]


def summary_from_markdown(markdown: str, limit: int = 160) -> str:
    """独立预览使用与发布相同的正文解析，发布时直接复用已有块树。"""
    from .article import Article

    article = Article(lambda url: {"url": url}, None).parse(markdown)
    return summary_from_blocks(article["blocks"], limit)


def is_cjk(char: str) -> bool:
    code = ord(char)
    return any(start <= code <= end for start, end in _CJK_RANGES)


def count_words(markdown: str) -> int:
    """统计清洗后文本的词数（CJK 逐字，拉丁/数字连续串计 1）。"""

    total = 0
    in_latin_run = False
    for char in strip_markup(markdown):
        if is_cjk(char):
            total += 1
            in_latin_run = False
        elif char.isalnum():
            if not in_latin_run:
                total += 1
                in_latin_run = True
        else:
            in_latin_run = False
    return total
