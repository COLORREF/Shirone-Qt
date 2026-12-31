"""在 Markdown 分块前展开共享片段。引用目标限定为可公开的内容目录。"""
import re
from pathlib import Path

from .diagnostics import Source

_INCLUDE = re.compile(r"([ \t]{0,3})<!--[ \t]*@include:[ \t]*([^\s#{}]+)"
                      r"(?:\{(\d{0,9})-(\d{0,9})\}|#([\w.-]+))?[ \t]*-->[ \t]*")
_INCLUDE_COMMENT = re.compile(r"([ \t]{0,3})<!--[ \t]*@include:(?:(?!-->).)*-->[ \t]*")
_FENCE = re.compile(r" {0,3}(`{3,}|~{3,})(.*)")
_START = re.compile(r"(?:#|//|<!--)\s*region\s+([\w.-]+)\s*(?:-->)?\s*$")
_END = re.compile(r"(?:#|//|<!--)\s*endregion(?:\s+[\w.-]+)?\s*(?:-->)?\s*$")
_PUBLIC = {"snippets", "includes", "code-trees", "post-assets"}


MAX_BYTES = 2 * 1024 * 1024
MAX_REFERENCES = 512
UNAVAILABLE = "〔引用片段不可用〕"
_LITERAL = re.compile(r"<(/?)(pre|code|script|style|template|head)\b[^>]*>", re.I)


def _slice(text, first, last, region):
    lines = text.split("\n")
    if not region:
        start, end = int(first or 1), int(last or len(lines))
        if 1 <= start <= end and start <= len(lines):
            return start, lines[start - 1:end]
        return None

    depth = 0
    for index, line in enumerate(lines):
        if match := _START.search(line):
            if depth or match[1] == region:
                if not depth:
                    start = index + 1
                depth += 1
        elif depth and _END.search(line):
            depth -= 1
            if not depth:
                return start + 1, lines[start:index]
    return None


def _candidates(lines):
    """独占一行的注释才可引用。示例代码、原文区域及独立公式里的指令不展开。"""
    fence = literal = None
    math = False
    for index, line in enumerate(lines):
        marker = _FENCE.match(line)
        if fence:
            if marker and marker[1].startswith(fence) and not marker[2].strip():
                fence = None
        elif not literal and line.strip() == "$$":
            math = not math
        elif math:
            continue
        elif not literal and marker and (marker[1][0] == "~" or "`" not in marker[2]):
            fence = marker[1]
        elif not literal and (match := _INCLUDE_COMMENT.fullmatch(line)):
            yield index, match
        elif "<" in line:
            for tag in _LITERAL.finditer(re.sub(r"\x60+[^\x60]*\x60+", "", line)):
                name = tag[2].lower()
                if not literal and not tag[1] and not tag[0].endswith("/>"):
                    literal = name
                elif tag[1] and name == literal:
                    literal = None


def expand_includes(source, snippets, directory, *, origin=None, locations=None, report=None):
    """保留每一输出行的原始文件位置。读取预算在整篇文章及其全部子引用间共享。"""
    root = snippets.parent.resolve() if snippets else None
    origin = origin or Source("正文", 1)
    budget = MAX_BYTES
    remaining = MAX_REFERENCES

    def read(match, base, stack):
        nonlocal remaining, budget
        match = _INCLUDE.fullmatch(match.string)
        if not match:
            return "SYNTAX", "引用格式无效"
        _, name, first, last, region = match.groups()
        remaining -= 1
        if remaining < 0 or len(stack) >= 32:
            return "LIMIT", "超过引用数量或嵌套上限"
        path = Path(name.removeprefix("src/content/").removeprefix("content/"))
        if not root or path.anchor or not path.parts or ":" in name:
            return "DENIED", "引用路径不在公开范围"
        if path.parts[0] in _PUBLIC:
            base = root
        try:
            target = (base / path).resolve()
            if not target.is_relative_to(root) or target == root:
                return "DENIED", "引用路径越界"
            relative = target.relative_to(root)
            if relative.parts[0] not in _PUBLIC:
                return "DENIED", "引用目录未获准公开"
            if target in stack:
                return "CYCLE", "片段循环引用"
            if not target.is_file():
                return "MISSING", "未找到引用片段"
            size = target.stat().st_size
            if size > budget:
                return "LIMIT", "超过文章引用总量上限"
            budget -= size
            text = target.read_text(encoding="utf-8-sig")
        except (OSError, ValueError, RuntimeError):
            return "READ", "无法读取 UTF-8 引用片段"
        selected = _slice(text, first, last, region)
        if not selected or not selected[1]:
            return "RANGE", "引用区域为空或范围无效"
        return target, selected

    def expand(lines, base, stack, start, indent):
        candidates = dict(_candidates(lines))
        for i, line in enumerate(lines):
            here = Source(start.path, start.line + i, start.chain)
            if match := candidates.get(i):
                target, result = read(match, base, stack)
                if isinstance(target, Path):
                    first, children = result
                    child = Source(target.relative_to(root).as_posix(), first,
                                   (*here.chain, f"{here.path}:{here.line}"))
                    yield from expand(children, target.parent, stack | {target}, child, indent + match[1])
                    continue
                if report:
                    report.warn(here, "MD_INCLUDE_" + target, result + "，已显示占位提示。请检查引用。")
                line = match[1] + UNAVAILABLE
            if locations is not None:
                locations.append(here)
            yield indent + line

    return "\n".join(expand(source.split("\n"), root / "posts" / directory if root else None,
                            set(), origin, ""))
