"""将围栏代码和 Expressive Code 元数据转成按行组织的语义色标。"""
from __future__ import annotations

import re

from pygments import token as T
from pygments.lexers import get_lexer_by_name
from pygments.util import ClassNotFound

_TERMINALS = {"bash", "sh", "shell", "zsh", "fish", "console", "powershell", "ps", "ps1",
              "shellsession", "cmd", "bat", "batch", "terminal"}
_ALIASES = {"ps": "powershell", "shellsession": "console", "cmd": "bat",
            "svelte": "html", "astro": "html", "mdx": "markdown"}
_OPTION = re.compile(r"""(?:([\w-]+)=)?(\{[^}]*\}|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|/(?:\\.|[^/\\])*/|\S+)""")
_FILENAME = re.compile(r"(?:<!--|//|#|/\*)\s*([\w./-]+\.\w+)\s*(?:-->|\*/)?")
_SGR = re.compile(r"\x1b\[([0-9;]*)m")
_FONT_FLAGS = {1: "bold", 2: "dim", 3: "italic", 4: "underline"}
_KINDS = (
    (T.Comment, "comment"), (T.String, "string"), (T.Number, "number"),
    (T.Keyword.Constant, "constant"), (T.Keyword.Type, "type"), (T.Keyword, "keyword"),
    (T.Operator, "operator"), (T.Name.Function, "function"), (T.Name.Builtin, "constant"),
    (T.Name.Class, "type"), (T.Name.Constant, "constant"), (T.Name.Tag, "tag"),
    (T.Name.Attribute, "variable"), (T.Name.Variable, "variable"),
    (T.Generic.Heading, "keyword"), (T.Generic.Subheading, "function"),
)


def _ranges(expr, count):
    """行号从 1 开始，截断越界范围，避免按原稿中的任意大行号展开。"""
    for part in expr.split(","):
        m = re.fullmatch(r"\s*(\d{1,9})(?:-(\d{1,9}))?\s*", part)
        if m:
            first, last = int(m[1]), min(count, int(m[2] or m[1]))
            if 1 <= first <= last:
                yield first, last


def _options(meta, lines):
    props, collapse, inline = {}, [], []
    for key, value in _OPTION.findall(meta):
        if value.startswith("{"):
            label, _, spec = value[1:-1].rpartition(":")
            for first, last in _ranges(spec, len(lines)):
                if key == "collapse":
                    collapse.append([first, last])
                elif key in ("", "mark", "ins", "del"):
                    for line in lines[first - 1:last]:
                        line["mark"] = key or "mark"
                    if label:
                        lines[first - 1]["label"] = label.strip("\"'")
        elif value[0] in "\"'/" and key in ("", "mark", "ins", "del"):
            pattern = value[1:-1] if value[0] == "/" else re.escape(value[1:-1])
            try:
                inline.append((key or "mark", re.compile(pattern)))
            except re.error as exc:
                raise ValueError(f"无效的代码标记 {value}: {exc}") from exc
        elif key:
            props[key] = value.strip("\"'")
        else:
            props[value] = "true"
    return props, collapse, inline


def _syntax(language, text):
    # 整块词法分析，保留多行字符串、块注释等跨行状态。
    try:
        lexer = get_lexer_by_name(_ALIASES.get(language, language))
    except ClassNotFound:
        return
    for pos, token, value in lexer.get_tokens_unprocessed(text):
        kind = next((name for group, name in _KINDS if token in group), None)
        if not kind and token in T.Name and text.startswith("(", pos + len(value)):
            kind = "function"
        if kind:
            yield pos, len(value), kind


def _ansi_style(style, parameters):
    """SGR 属性持续到复位指令；16/256 色保留索引，RGB 保留原色。"""
    values = iter(int(v or 0) for v in parameters.split(";"))
    for code in values:
        if code == 0:
            style.clear()
        elif code in _FONT_FLAGS:
            style[_FONT_FLAGS[code]] = True
        elif code == 22:
            style.pop("dim", None)
            style.pop("bold", None)
        elif code in (23, 24):
            style.pop(_FONT_FLAGS[code - 20], None)
        elif 30 <= code <= 49 or 90 <= code <= 107:
            key = "bg" if 40 <= code <= 49 or code >= 100 else "fg"
            if code in (39, 49):
                style.pop(key, None)
            elif code in (38, 48):
                mode = next(values, None)
                if mode == 5:
                    style[key] = next(values, 0)
                elif mode == 2:
                    style[key] = "#" + "".join(f"{next(values, 0):02x}" for _ in range(3))
            elif code % 10 < 8:
                style[key] = code % 10 + (8 if code >= 90 else 0)


def _ansi(rows, lines):
    style = {}
    for row, line in zip(rows, lines):
        spans = line["spans"] = []
        start = 0
        for match in _SGR.finditer(row):
            if start < match.start():
                spans.append({"text": row[start:match.start()], **style})
            _ansi_style(style, match[1])
            start = match.end()
        if start < len(row):
            spans.append({"text": row[start:], **style})


def _highlight(language, rows, lines, inline):
    text = "\n".join(rows)
    colors = [None] * len(text)
    for start, length, kind in _syntax(language, text):
        colors[start:start + length] = [kind] * length
    offset = 0
    for row, line in zip(rows, lines):
        marks = [None] * len(row)
        for kind, pattern in inline:
            for m in pattern.finditer(row):
                marks[m.start():m.end()] = [kind] * len(m[0])
        # 合并连续同色文字；行标记与行内标记可以叠加。
        spans = line["spans"] = []
        start = 0
        while start < len(row):
            color, mark = colors[offset + start], marks[start]
            end = start + 1
            while end < len(row) and colors[offset + end] == color and marks[end] == mark:
                end += 1
            span = {"text": row[start:end]}
            if color:
                span["kind"] = color
            if mark:
                span["mark"] = mark
            spans.append(span)
            start = end
        offset += len(row) + 1


def code_block(info: str, content: str) -> dict:
    fields = info.strip().split(maxsplit=1)
    language = fields[0].lower() if fields else ""
    meta = fields[1] if len(fields) > 1 else ""
    rows = content.removesuffix("\n").split("\n")
    lines = [{} for _ in rows]
    props, collapse, inline = _options(meta, lines)
    title = props.get("title", "")
    if not title and len(rows) > 1 and (match := _FILENAME.fullmatch(rows[0])):
        title = match[1]
        rows.pop(0)
        lines.pop(0)
        collapse = [[max(1, a - 1), b - 1] for a, b in collapse if b > 1]

    if language == "diff":
        patch = rows[0].startswith(("--- ", "diff "))
        for i, row in enumerate(rows):
            if row.startswith(("+", "-")):
                lines[i]["mark"] = "ins" if row[0] == "+" else "del"
            if not patch and row.startswith(("+", "-", " ")):
                rows[i] = row[1:]
        language = props.get("lang", language)
    if language == "ansi":
        _ansi(rows, lines)
    else:
        _highlight(language, rows, lines, inline)
    frame = props.get("frame", "terminal" if language in _TERMINALS else "code")
    start = props.get("startLineNumber", "1")
    return {
        "type": "code", "language": language, "title": "" if frame == "none" else title,
        "frame": frame, "wrap": props.get("wrap") != "false",
        "preserveIndent": props.get("preserveIndent") != "false",
        "numbers": props.get("showLineNumbers", str(language != "shellsession").lower()) == "true",
        "start": int(start) if re.fullmatch(r"\d{1,9}", start) else 1,
        "collapse": collapse, "lines": lines,
    }
