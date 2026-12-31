"""文件树和代码树共享目录结构。高亮前保留文件索引，让客户端只排版当前文件。"""
import re
from pathlib import Path

from .code_blocks import code_block
from .directives import attributes

_INDENT = re.compile(r"^(?:[│| ]   )*")
_BRANCH = re.compile(r"^(?:[├└]──|[+\\]---|[|\x60]--)")
_DIFF = re.compile(r"^(\+\+|--|—|–)\s+")
_FILENAME = re.compile(r"(?:<!--|//|#|/\*)\s*([\w./-]+\.\w+)\s*(?:-->|\*/)?")
_ACTIVE = re.compile(r"(?:^|\s):?active(?=\s|$|=)")
_HEIGHT = re.compile(r"(\d{1,4}(?:\.\d+)?)(px|rem|em|vh|%)")
_LANGUAGES = {
    "ts": "typescript", "mts": "typescript", "cts": "typescript",
    "js": "javascript", "mjs": "javascript", "cjs": "javascript",
    "styl": "stylus", "md": "markdown", "mdx": "markdown", "htm": "html",
    "py": "python", "rs": "rust", "sh": "shellsession", "bash": "shellsession",
    "yml": "yaml", "svg": "xml",
}
_MAX_FILE_SIZE = 256 * 1024


def _tree(kind, attrs, items):
    return {"type": kind, "title": attrs.get("title", "").strip()[:200],
            "icon": "simple" if attrs.get("icon") == "simple" else "colored", "items": items}


def _entry(text):
    name, *comment = re.split(r"\s+#\s+", text.strip(), maxsplit=1)
    entry = {}
    if marker := _DIFF.match(name):
        entry["status"] = "added" if marker[1] == "++" else "deleted"
        name = name[marker.end():]
    if comment:
        entry["comment"] = comment[0]
    if name.endswith(("/", "\\")):
        name = name[:-1].rstrip()
        entry.update(items=[], closed=True)
    if name:
        entry["name"] = name
        return entry


def _list_entries(items):
    """每项只接受文件名和子列表。任何一项含其他正文都退回原列表。"""
    result = []
    for item in items:
        blocks = item["blocks"]
        if not blocks or "checked" in item or blocks[0]["type"] != "paragraph":
            return None
        spans = blocks[0]["spans"]
        name = "".join(span.get("text", "") for span in spans)
        if not name.strip(" /\\") or any(span.keys() - {"text", "bold", "code"} for span in spans):
            return None
        if not (entry := _entry(name)):
            return None
        if any(span.get("bold") for span in spans):
            entry["bold"] = True
        for child in blocks[1:]:
            if child["type"] != "list" or (children := _list_entries(child["items"])) is None:
                return None
            entry.setdefault("items", []).extend(children)
        result.append(entry)
    return result


def file_tree(attrs, items):
    entries = _list_entries(items)
    if entries is not None:
        return _tree("file-tree", attrs, entries)


def terminal_tree(block):
    """接受 tree 的 Unicode、ASCII 以及 Windows tree /A 的分支和缩进。"""
    lines = []
    for line in block["code"].expandtabs(4).splitlines():
        indent = _INDENT.match(line).end()
        value, branch = _BRANCH.subn("", line[indent:])
        if value.strip():
            if not (entry := _entry(value)):
                return block
            lines.append((indent // 4 + branch, entry))
    if not lines:
        return block
    base = min(level for level, _ in lines)
    items, stack = [], []
    for level, entry in lines:
        del stack[level - base:]
        parent = stack[-1].setdefault("items", []) if stack else items
        parent.append(entry)
        stack.append(entry)
    return _tree("file-tree", attributes(block["meta"]), items)


def _skip(name):
    return name.startswith(".") or name in {"dist", "node_modules", "__pycache__"}


def _scan(directory, base):
    entries = sorted(directory.iterdir(), key=lambda p: (not p.is_dir(), p.name.casefold(), p.name))
    for path in entries:
        if _skip(path.name) or path.is_symlink() or path.resolve() != path:
            continue
        if path.is_dir():
            yield from _scan(path, base)
        elif path.is_file() and path.stat().st_size <= _MAX_FILE_SIZE:
            try:
                text = path.read_text(encoding="utf-8-sig")
            except (OSError, UnicodeError):
                continue
            if "\0" in text:
                continue
            ext = path.suffix[1:].lower() or "text"
            name = path.relative_to(base).as_posix()
            yield name, code_block(_LANGUAGES.get(ext, ext), text)


def _import(directory, root):
    # 与 Markdown 片段一样，只发布指定内容目录里的源码，不允许窥探文章、配置或仓库。
    relative = Path(directory.strip().replace("\\", "/").lstrip("/"))
    root = root.resolve()
    path = root / relative
    if relative.anchor or any(_skip(part) for part in relative.parts) or path.resolve() != path:
        raise ValueError("代码树路径不允许公开")
    if not path.is_dir():
        raise FileNotFoundError("代码树目录不存在")
    return _scan(path, path)


def _normalize(path):
    return path.strip().replace("\\", "/").removeprefix("./").strip("/")


def _file_name(block, index):
    attrs = attributes(block["meta"])
    path = attrs.get("title") or attrs.get("file")
    if not path and (comment := _FILENAME.fullmatch(block["code"].partition("\n")[0])):
        path = comment[1]
    return _normalize(path or "") or f"file-{index + 1}.{block['language'] or 'txt'}"


def code_tree(attrs, blocks, root):
    if any(block["type"] != "code" for block in blocks):
        return blocks
    if not blocks and root is not None and attrs.get("dir"):
        files = []
        size = 0
        for name, block in _import(attrs["dir"], root):
            size += len(block["code"].encode())
            if len(files) >= 512 or size > 4 * 1024 * 1024:
                raise OverflowError("代码树过大")
            files.append((name, block))
        for path, block in files:
            block["meta"] = 'title="' + path.replace('"', '\\"') + '"'
    else:
        files = [(_file_name(block, index), block) for index, block in enumerate(blocks)]
    if not files:
        return []

    items, directories = [], {}
    entry = _normalize(attrs.get("entry", ""))
    selected = None
    for index, (path, block) in enumerate(files):
        parts = re.split("/+", path)
        parent = items
        for depth, part in enumerate(parts[:-1], 1):
            key = tuple(parts[:depth])
            if key not in directories:
                directories[key] = []
                parent.append({"name": part, "items": directories[key]})
            parent = directories[key]
        parent.append({"name": parts[-1], "file": index})
        match = path == entry or path.endswith("/" + entry) if entry else _ACTIVE.search(block["meta"])
        if selected is None and match:
            selected = index
    tree = _tree("code-tree", attrs, items)
    tree.update(files=[block for _, block in files], selected=selected or 0)
    if (height := _HEIGHT.fullmatch(attrs.get("height", "").strip())) and float(height[1]) > 0:
        tree.update(height=float(height[1]), unit=height[2])
    return [tree]
