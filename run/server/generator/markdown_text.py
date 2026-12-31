"""从正文块提取摘要、字数与检索文本。加密文章的字数和容器标题只做纯文本清洗。"""

from __future__ import annotations

import re

from .directives import directive_text

_FENCE = re.compile(r"^[ \t]*(`{3,}|~{3,})(.*)$")
_BLANK_LINE = re.compile(r"[ \t]*(?:\n|\Z)")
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
    """同类且不短于开头的空围栏才能关闭。未闭合时忽略到文末。"""
    result = []
    fence = None
    for line in markdown.splitlines(keepends=True):
        match = _FENCE.match(line.rstrip("\r\n"))
        if not fence and not match:
            result.append(line)
            continue
        if not fence:
            fence = match[1]
        elif match and match[1].startswith(fence) and not match[2].strip():
            fence = None
        result.append("\n")
    return "".join(result)


def mdx_delimiters(text: str, start: int, limit: int, *, skip_comments: bool):
    """依次返回引号外的分隔符和其后的位置。原文计词沿用只跳过字符串的规则。"""
    index, quote = start, None
    while index < limit:
        char = text[index]
        index += 1
        if quote:
            if char == "\\":
                index += 1
            elif char == quote:
                quote = None
        elif char in "\"'`":
            quote = char
        elif skip_comments and char == "/" and index < limit and text[index] in "*/":
            marker = "*/" if text[index] == "*" else "\n"
            end = text.find(marker, index + 1, limit)
            if end < 0:
                return
            index = end + len(marker)
        elif char in "()[]{};\n":
            yield char, index


def _module_statement_end(text: str, start: int) -> int:
    """在顶层分号、空行或文末结束，可跨行。"""
    depth = 0
    for char, index in mdx_delimiters(text, start, len(text), skip_comments=False):
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth = max(0, depth - 1)
        elif not depth and (char == ";" or (char == "\n" and _BLANK_LINE.match(text, index))):
            return index
    return len(text)


def _strip_mdx_modules(text: str) -> str:
    pieces = []
    position = 0
    while match := _MODULE_START.search(text, position):
        pieces.append(text[position:match.start()])
        pieces.append(" ")
        position = _module_statement_end(text, match.end())
    pieces.append(text[position:])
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


_NOTICE = re.compile(r"〔(?:动态内容|(?:引用片段|代码目录|媒体|图片|链接)不可用|此处内容暂时无法显示)〕")


def _span_text(spans, mode):
    parts = []
    hidden = False
    for span in spans:
        if mode == "summary" and span.get("spoiler"):
            if not hidden:
                parts.append("…")
            hidden = True
            continue
        hidden = False
        if mode == "search" or not (span.get("note") or span.get("formula") or span.get("pre")):
            parts.append(span.get("text", ""))
        if mode == "search" and span.get("note"):
            parts.extend((" ", search_from_blocks(span["note"]["blocks"]), " "))
    return "".join(parts)


def _component_text(node):
    """只读展示标签，不遍历任意组件数据、输入框值或事件。"""
    props = node.get("props", {})
    yield node.get("text") or props.get("label") or ""
    for item in props.get("items", props.get("options", [])):
        yield item["label"]
    for child in node.get("children", []):
        yield from _component_text(child)


def _tree_names(items):
    for item in items:
        yield item["name"]
        yield from _tree_names(item.get("items", []))


def _lines(blocks, mode):
    """摘要只含初始可见正文。字数还包含其他选项、折叠正文和剧透。"""
    summary = mode == "summary"
    for block in blocks:
        kind = block["type"]
        if mode == "search":
            # 从排版后的可读字段提取，避免把目标链接、资源地址和组件属性混入正文。
            if not block.get("spans") and block.get("title"):
                yield block["title"]
            if kind == "code":
                for line in block["lines"]:
                    yield _span_text(line["spans"], mode)
            elif kind in ("file-tree", "code-tree"):
                yield from _tree_names(block["items"])
                yield from _lines(block.get("files", []), mode)
            elif kind == "field":
                yield from (block["name"], block["value_type"], block["default"])
            elif kind == "github":
                yield block["repo"]
            elif kind == "equation":
                yield block["text"]
        if kind in ("paragraph", "heading", "admonition"):
            yield _span_text(block.get("spans", []), mode)
        if summary and kind == "admonition" and block["kind"] == "details" and not block.get("open"):
            continue
        if kind in ("tabs", "list"):
            items = block["items"]
            if summary and kind == "tabs":
                items = [next((item for item in items if item["open"]), items[0])]
            for item in items:
                if mode == "search" and kind == "tabs":
                    yield item["title"]
                yield from _lines(item["blocks"], mode)
        elif kind == "collapse":
            yield from _lines(block["items"], mode)
        elif kind == "table":
            for row in block["rows"]:
                for cell in row:
                    if cell:
                        yield _span_text(cell if isinstance(cell, list) else cell["spans"], mode)
        elif kind == "mdx":
            yield from _component_text(block["root"])
        elif "blocks" in block:
            yield from _lines(block["blocks"], mode)


def _prose(blocks, mode):
    return _NOTICE.sub(" ", _URL.sub(" ", " ".join(_lines(blocks, mode))))


def summary_from_blocks(blocks, limit: int = 160) -> str:
    return " ".join(_prose(blocks, "summary").split())[:limit]


def search_from_blocks(blocks):
    """保留显示的网址、代码和可展开内容，无摘要长度上限。"""
    return " ".join(" ".join(_lines(blocks, "search")).split())


def words_from_blocks(blocks):
    return _count_text(_prose(blocks, "count"))


def summary_from_markdown(markdown: str, limit: int = 160) -> str:
    """独立预览使用与发布相同的正文解析，发布时直接复用已有块树。"""
    from .article import Article

    article = Article(lambda url: {"url": url}, None).parse(markdown)
    return summary_from_blocks(article["blocks"], limit)


def is_cjk(char: str) -> bool:
    code = ord(char)
    return any(start <= code <= end for start, end in _CJK_RANGES)


def count_words(markdown: str) -> int:
    """仅供允许显示字数的加密文章使用。不解析组件或读取引用。"""
    return _count_text(strip_markup(markdown))


def _count_text(text):
    """中日韩字符逐字计数，其他连续字母和数字按一个词计算。"""
    total = 0
    in_word = False
    for char in text:
        cjk = is_cjk(char)
        alnum = not cjk and char.isalnum()
        if cjk or (alnum and not in_word):
            total += 1
        in_word = alnum
    return total
