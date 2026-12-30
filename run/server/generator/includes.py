"""在 Markdown 分块前展开共享片段。引用目标限定为可公开的内容目录。"""
import re
from pathlib import Path

_INCLUDE = re.compile(r"([ \t]{0,3})<!--[ \t]*@include:[ \t]*([^\s#{}]+)"
                      r"(?:\{(\d{0,9})-(\d{0,9})\}|#([\w.-]+))?[ \t]*-->[ \t]*")
_FENCE = re.compile(r" {0,3}(`{3,}|~{3,})(.*)")
_START = re.compile(r"(?:#|//|<!--)\s*region\s+([\w.-]+)\s*(?:-->)?\s*$")
_END = re.compile(r"(?:#|//|<!--)\s*endregion(?:\s+[\w.-]+)?\s*(?:-->)?\s*$")
_PUBLIC = {"snippets", "includes", "code-trees", "post-assets"}


def _slice(text, first, last, region):
    lines = text.split("\n")
    if not region:
        start, end = int(first or 1), int(last or len(lines))
        if 1 <= start <= end:
            return "\n".join(lines[start - 1:end])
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
                return "\n".join(lines[start:index])
    return None


def expand_includes(source, snippets, directory):
    root = snippets.parent.resolve()

    def read(match, base, stack):
        indent, name, first, last, region = match.groups()
        path = Path(name.removeprefix("src/content/").removeprefix("content/"))
        if path.anchor or not path.parts or ":" in name:
            return None
        if path.parts[0] in _PUBLIC:
            base = root
        try:
            target = (base / path).resolve()
            relative = target.relative_to(root)
            if (not relative.parts or relative.parts[0] not in _PUBLIC
                    or target in stack or len(stack) >= 32 or not target.is_file()):
                return None
            text = target.read_text(encoding="utf-8-sig")
        except (OSError, ValueError):
            return None
        selected = _slice(text, first, last, region)
        if selected is None:
            return None
        return (indent + line for line in expand(selected, target.parent, stack | {target}))

    def expand(text, base, stack):
        fence = None
        for line in text.split("\n"):
            marker = _FENCE.match(line)
            if fence:
                if marker and marker[1].startswith(fence) and not marker[2].strip():
                    fence = None
            elif marker and (marker[1][0] == "~" or "`" not in marker[2]):
                fence = marker[1]
            elif match := _INCLUDE.fullmatch(line):
                replacement = read(match, base, stack)
                if replacement is not None:
                    yield from replacement
                    continue
            yield line

    return "\n".join(expand(source, root / "posts" / directory, set()))
