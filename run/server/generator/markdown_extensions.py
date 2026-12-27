"""Shirone 扩展语法。仅在 Markdown 解析器识别出对应上下文时生效，代码示例保持原文。"""
from __future__ import annotations

import re

from markdown_it import MarkdownIt
from markdown_it.rules_block import StateBlock
from markdown_it.rules_inline import StateInline
from mdit_py_plugins.container import container_plugin
from mdit_py_plugins.gfm import gfm_plugin

from .markdown_text import visible_text

_CONTAINERS = ("note", "info", "tip", "important", "warning", "caution", "details",
               "grid", "steps", "collapse", "tabs", "code-tree", "file-tree")
_CONTAINER = re.compile(r"^\s*(" + "|".join(_CONTAINERS) + r")(?=[\s#{\[]|$)")
_MARKER = re.compile(r"==([^\n]+?)==(?:\{\.(primary|secondary|tertiary|error|tip)})?")
_DEFINITION = re.compile(r"(?:\*\[([\w.+-]+)]|\[\+([\w-]+)]):[ \t]*(.*)")
_INCLUDE = re.compile(r"<!--\s*@include:\s*(?:src/content/)?snippets/([^#{}]+\.md)"
                      r"(?:#([\w-]+)|\{(\d{0,8})-(\d{0,8})})?\s*-->")


def _definition(state: StateBlock, start: int, end: int, silent: bool) -> bool:
    """收集文档局部缩写和注释定义；由行内排版阶段统一关联引用。"""
    line = state.src[state.bMarks[start]:state.eMarks[start]]
    match = _DEFINITION.fullmatch(line)
    if not match:
        return False
    if silent:
        return True
    term, label, text = match.groups()
    notes = state.env.setdefault("notes", {})
    line_no = start + 1
    if term:
        if not text or term in notes:
            return False
        notes[term] = text
    else:
        while line_no < end and (state.tShift[line_no] >= 2 or state.isEmpty(line_no)):
            text += "\n" + state.src[state.bMarks[line_no]:state.eMarks[line_no]]
            line_no += 1
        key = f"[+{label}]"
        notes[key] = (notes.get(key, "") + "\n" + visible_text(text)).strip()
    state.line = line_no
    return True


def _emphasis(state: StateInline, silent: bool) -> bool:
    """荧光标记和剧透内部仍由 markdown-it 解析强调、链接等行内元素。"""
    src, pos, limit = state.src, state.pos, state.posMax
    if src.startswith(":spoiler[", pos):
        start = pos + len(":spoiler[")
        end = state.md.helpers.parseLinkLabel(state, start - 1)
        if end < start:
            return False
        after, attrs = end + 1, {"spoiler": True}
    elif match := _MARKER.match(src, pos, limit):
        start, end = match.span(1)
        after, attrs = match.end(), {"mark": match[2] or "primary"}
    else:
        return False
    if not silent:
        state.pos, state.posMax = start, end
        state.push("highlight_open", "span", 1).meta = attrs
        state.md.inline.tokenize(state)
        state.push("highlight_close", "span", -1)
    state.pos, state.posMax = after, limit
    return True


def make_parser():
    md = MarkdownIt("commonmark").use(gfm_plugin, dollarmath=True)
    md.use(container_plugin, "shirone", validate=lambda info, _: _CONTAINER.match(info))
    md.block.ruler.before("reference", "notes", _definition)
    md.inline.ruler.before("emphasis", "highlight", _emphasis)
    return md


def snippet(comment, directory):
    """只允许包含 snippets 下的 Markdown，不从文章、配置或任意本地路径导入。"""
    match = _INCLUDE.fullmatch(comment.strip())
    if not match:
        return ""
    name, region, first, last = match.groups()
    path = (directory / name).resolve()
    if not path.is_relative_to(directory.resolve()) or not path.is_file():
        raise ValueError(f"无效的 Markdown 片段路径: {name}")
    text = path.read_text(encoding="utf-8-sig")
    if region:
        markers = rf"<!--\s*#region\s+{region}\s*-->(.*?)<!--\s*#endregion(?:\s+{region})?\s*-->"
        block = re.search(markers, text, re.DOTALL)
        if not block:
            raise ValueError(f"{name}: 找不到片段 {region}")
        return block[1]
    lines = text.splitlines(keepends=True)
    return "".join(lines[int(first or 1) - 1:int(last or len(lines))])


def _attributes(spec):
    return {k: value.strip("\"'") for k, value in re.findall(
        r"""([\w-]+)=("[^"]*"|'[^']*'|[^\s}]+)""", spec
    )}


def _code_tree_path(block):
    # 标签页在批量高亮前构建。文件路径可以来自围栏标题或首行文件名注释。
    attrs = _attributes(block["meta"])
    if attrs.get("frame") == "none":
        return None
    if "title" in attrs:
        return attrs["title"]
    first = block["code"].partition("\n")[0]
    if match := re.fullmatch(r"(?:<!--|//|#|/\*)\s*([\w./-]+\.\w+)\s*(?:-->|\*/)?", first):
        return match[1]


def _grid(attrs, images):
    columns = attrs.get("columns", "")
    aspect = attrs.get("aspect", "")
    ratio = 16 / 10
    if match := re.fullmatch(r"(\d{1,6}(?:\.\d+)?)/(\d{1,6}(?:\.\d+)?)", aspect):
        if float(match[1]) > 0 and float(match[2]) > 0:
            ratio = float(match[1]) / float(match[2])
    return {"type": "grid", "images": images, "aspect": ratio,
            "fit": "contain" if attrs.get("fit") == "contain" else "cover",
            "columns": int(columns) if re.fullmatch("[1-6]", columns) else 3}


def _panels(items, spec):
    panels = []
    accordion = "accordion" in spec
    for item in items:
        if not item["blocks"]:
            return None
        head, *body = item["blocks"]
        title = "".join(span["text"] for span in head.get("spans", []))
        if not title or not body:
            return None
        opened = title.startswith(":+") or ("expand" in spec and not title.startswith(":-"))
        panels.append({"type": "admonition", "kind": "details", "blocks": body,
                       "title": re.sub(r"^:[+-]\s*", "", title),
                       "open": opened and not (accordion and any(p["open"] for p in panels))})
    return [{"type": "collapse", "accordion": accordion, "items": panels}]


def _tabs(blocks, spec):
    items = []
    for block in blocks:
        text = "".join(s["text"] for s in block.get("spans", []))
        tab = re.fullmatch(r"@tab(:active)?\s+([^#]+)(?:#(.+))?", text)
        if tab:
            items.append({"title": tab[2], "value": tab[3] or tab[2], "open": bool(tab[1]), "blocks": []})
        elif not items:
            return None
        else:
            items[-1]["blocks"].append(block)
    if len(items) >= 2 and all(item["blocks"] for item in items):
        return {"type": "tabs", "id": spec.removeprefix("#"), "items": items}


def container(info, blocks):
    kind = _CONTAINER.match(info)[1]
    spec = info.strip()[len(kind):].strip()
    attrs = _attributes(spec)
    title = attrs.get("title") or visible_text(spec.split("{", 1)[0].strip("[]"))
    if kind == "grid":
        if blocks and all(block["type"] == "image" for block in blocks):
            return [_grid(attrs, blocks)]
    elif kind in ("steps", "collapse"):
        if len(blocks) == 1 and blocks[0]["type"] == "list":
            if kind == "steps" and blocks[0]["ordered"]:
                blocks[0].update(steps=True, title=title)
                if re.fullmatch(r"\d{1,9}", attrs.get("start", "")):
                    blocks[0]["start"] = int(attrs["start"])
            elif kind == "collapse":
                return _panels(blocks[0]["items"], spec) or blocks
    elif kind == "tabs":
        if group := _tabs(blocks, spec):
            return [group]
    elif kind == "code-tree":
        if blocks and all(block["type"] == "code" for block in blocks):
            paths = [_code_tree_path(block) for block in blocks]
            if not all(paths):
                return blocks
            return [{"type": "tabs", "id": "", "items": [
                {"title": path, "value": path, "blocks": [block],
                 "open": path == attrs.get("entry")} for path, block in zip(paths, blocks)
            ]}]
    elif kind == "file-tree":
        if title:
            return [{"type": "paragraph", "spans": [{"text": title, "bold": True}]}, *blocks]
    else:
        return [{"type": "admonition", "kind": kind, "title": title, "blocks": blocks}]
    return blocks


def media_link(text):
    match = re.fullmatch(r"::(\w+)\{(.*)}", text)
    if match:
        attrs = _attributes(match[2])
        key, prefix = {
            "github": ("repo", "https://github.com/"),
            "youtube": ("id", "https://www.youtube.com/watch?v="),
            "bilibili": ("bvid", "https://www.bilibili.com/video/"),
            "acfun": ("acid", "https://www.acfun.cn/v/"),
            "artplayer": ("src", ""),
        }.get(match[1], ("", ""))
        if key and key in attrs and (prefix or attrs[key].startswith("https://")):
            return {"text": attrs.get("title") or attrs[key], "href": prefix + attrs[key]}
