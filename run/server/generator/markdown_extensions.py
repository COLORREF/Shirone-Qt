"""Shirone 扩展语法。仅在 Markdown 解析器识别出对应上下文时生效，代码示例保持原文。"""
from __future__ import annotations

import re

from markdown_it import MarkdownIt
from markdown_it.rules_block import StateBlock
from markdown_it.rules_inline import StateInline, emphasis, strikethrough
from mdit_py_plugins.container import container_plugin
from mdit_py_plugins.dollarmath import dollarmath_plugin
from mdit_py_plugins.gfm import gfm_plugin

from .contract import ADMONITIONS, CONTAINERS, EXTENSIONS
from .directives import attributes, directive, embed_rule
from .markdown_text import is_cjk, visible_text
from .html_content import install_html_rules
from .mdx import component_rule, expression_rule
from .trees import file_tree

_CONTAINER = re.compile(r"^\s*([a-zA-Z][\w-]*)(?=[\s#{\[]|$)")
_MARKER = re.compile(r"(?<!=)==(?!=)((?:[^=\n]|=(?!=))+)==(?!=)(?:\{\.([^}\n]*)})?")
_MARKS = {"primary", "secondary", "tertiary", "error", "tip"}
_DEFINITION = re.compile(r'(?:\*\[([^\W_][\w.+-]{0,47})]:[ \t]+|\[\+([^]\s"{}=]+)]:[ \t]*)(.*)')
_FIELD_TAG = re.compile(r"@(name|type|default|required|optional|deprecated|description)(?:\s+(.+))?", re.I)
_ASCII_OPEN = "([{\"'`"
_ASCII_CLOSE = ")]}\"'`.,:;!?"
_CJK_PUNCT = re.compile(r"[、。〈-】〔-〟！-／：-＠［-｀｛-～“”‘’…—·]")


def _cjk_delimiters(tokenize):
    """保留原生的嵌套、转义与配对规则，仅放宽全角标点和紧邻中日韩文字的半角标点。"""
    def rule(state, silent):
        pos, count = state.pos, len(state.delimiters)
        if not tokenize(state, silent):
            return False
        left = state.src[pos - 1] if pos else " "
        right = state.src[state.pos] if state.pos < state.posMax else " "
        for marker in state.delimiters[count:]:
            if _CJK_PUNCT.fullmatch(right) or (is_cjk(left) and right in _ASCII_OPEN):
                marker.open = True
            if _CJK_PUNCT.fullmatch(left) or (is_cjk(right) and left in _ASCII_CLOSE):
                marker.close = True
        return True
    return rule


def _definition(state: StateBlock, start: int, end: int, silent: bool) -> bool:
    """收集文档局部缩写和注释定义；由行内排版阶段统一关联引用。"""
    line = state.src[state.bMarks[start]:state.eMarks[start]]
    match = _DEFINITION.fullmatch(line)
    if not match:
        return False
    term, label, text = match.groups()
    line_no = start + 1
    if term:
        if not text.strip():
            return False
        if silent:
            return True
        notes = state.env.setdefault("notes", {})
        if term in notes:
            token = state.push("embed", "", 0)
            token.meta = {"type": "paragraph", "spans": [{"text": line}]}
            token.map = [start, line_no]
        else:
            notes[term] = text.strip()
    else:
        # 只移除定义自身的缩进，保留列表、段落和围栏代码内部的相对缩进。
        lines = [text]
        while line_no < end:
            line = state.src[state.bMarks[line_no]:state.eMarks[line_no]]
            if line.strip() and not line.startswith(("  ", "\t")):
                break
            lines.append(line[1:] if line.startswith("\t") else line[2:])
            line_no += 1
        body = "\n".join(lines).strip("\n")
        if not body.strip():
            return False
        if silent:
            return True
        state.env.setdefault("notes", {}).setdefault(f"[+{label}]", []).append(body)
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
        variant = match[2].lower() if match[2] is not None else "primary"
        if not match[1].strip() or match[1].endswith("\\") or variant not in _MARKS:
            if not silent:
                state.pending += match[0]
            state.pos = match.end()
            return True
        after, attrs = match.end(), {"mark": variant}
    else:
        return False
    if not silent:
        state.pos, state.posMax = start, end
        state.push("highlight_open", "span", 1).meta = attrs
        state.md.inline.tokenize(state)
        state.push("highlight_close", "span", -1)
    state.pos, state.posMax = after, limit
    return True


def _container_header(info, _):
    match = _CONTAINER.match(info)
    if not match:
        return False
    if match[1].lower() != "collapse":
        return True
    spec = info[match.end():].strip().lower()
    if spec.startswith("{") and spec.endswith("}"):
        spec = spec[1:-1]
    return all(re.fullmatch(r"""(?:accordion|expand)(?:=(true|false|"true"|"false"|'true'|'false'))?""", flag)
               for flag in spec.split())


def make_parser():
    md = MarkdownIt("commonmark").use(gfm_plugin)
    md.use(dollarmath_plugin, allow_blank_lines=False, double_inline=True)
    md.use(container_plugin, "shirone", validate=_container_header)
    install_html_rules(md)
    md.block.ruler.before("reference", "notes", _definition, {"alt": ["paragraph"]})
    md.block.ruler.before("html_block", "mdx", component_rule, {"alt": ["paragraph"]})
    md.block.ruler.before("paragraph", "embed", embed_rule, {"alt": ["paragraph"]})
    md.inline.ruler.at("emphasis", _cjk_delimiters(emphasis.tokenize))
    md.inline.ruler.at("strikethrough", _cjk_delimiters(strikethrough.tokenize))
    md.inline.ruler.before("emphasis", "directive", directive)
    md.inline.ruler.before("emphasis", "highlight", _emphasis)
    md.inline.ruler.before("emphasis", "mdx_expression", expression_rule)
    return md


def _field(spec, nodes, render):
    """在行内解析合并软换行前提取元数据，其他段落按普通 Markdown 处理。"""
    name = attributes(spec).get("name") or spec.split("{", 1)[0].strip("[] ")
    meta, body = {}, []
    for child in nodes:
        lines = child[0].content.splitlines() if child.type == "paragraph" else []
        tags = [_FIELD_TAG.fullmatch(line.strip()) for line in lines]
        if not tags or not all(tags):
            body.append(child)
            continue
        for tag in tags:
            key = tag[1].lower()
            meta[key] = (tag[2] or "").strip("`")
    status = next((tag for tag in ("required", "optional", "deprecated") if tag in meta), "")
    blocks = render(body)
    if meta.get("description"):
        blocks.insert(0, {"type": "paragraph", "spans": [{"text": meta["description"]}]})
    return {"type": "field", "name": meta.get("name") or name, "status": status,
            "value_type": meta.get("type", ""), "default": meta.get("default", ""), "blocks": blocks}


def _grid(attrs, images, warn):
    columns = attrs.get("columns", "")
    aspect = attrs.get("aspect", "")
    ratio = 16 / 10
    match = re.fullmatch(r"(\d{1,6}(?:\.\d{1,6})?)/(\d{1,6}(?:\.\d{1,6})?)", aspect)
    if match and float(match[2]) and .01 <= float(match[1]) / float(match[2]) <= 100:
        ratio = float(match[1]) / float(match[2])
    elif "aspect" in attrs:
        warn("MD_GRID_ASPECT", "图组比例无效，已采用默认比例。请使用 16/9 等宽高比。")
    if ("columns" in attrs and not re.fullmatch("[1-6]", columns)) or attrs.get("fit", "cover") not in ("cover", "contain"):
        warn("MD_GRID_OPTION", "无效的图组选项已恢复默认值。列数为 1 至 6，裁剪模式为 cover 或 contain。")
    return {"type": "grid", "images": images, "aspect": ratio,
            "fit": "contain" if attrs.get("fit") == "contain" else "cover",
            "columns": int(columns) if re.fullmatch("[1-6]", columns) else 3}


def _panels(items, spec, report):
    options = spec.lower()
    attrs = attributes(options)
    flags = set(re.split(r"[\s{}]+", options))

    def enabled(key):
        return key in flags or attrs.get(key) in ("", "true")

    accordion, expand = enabled("accordion"), enabled("expand")
    panels, markers = [], []
    for item in items:
        blocks = item["blocks"]
        if len(blocks) < 2 or blocks[0]["type"] != "paragraph":
            return None
        spans = [report.copy_span(span) for span in blocks[0]["spans"]]
        first = next((span for span in spans if "text" in span), {})
        marker = re.match(r"^:([+-])(?:[ \t]+|$)", first.get("text", ""))
        if marker:
            first["text"] = first["text"][marker.end():]
        title = "".join(span.get("text", "") for span in spans).strip()
        if not title:
            return None
        markers.append(marker[1] if marker else "")
        panels.append({"type": "admonition", "kind": "details", "blocks": blocks[1:], "title": title,
                       "spans": [span for span in spans if span.get("text") != ""]})
    selected = markers.index("+") if "+" in markers else 0 if expand else -1
    for index, panel in enumerate(panels):
        panel["open"] = (index == selected if accordion else
                         markers[index] == "+" or (expand and markers[index] != "-"))
    return [{"type": "collapse", "accordion": accordion, "items": panels}]


def _tab_label(spans, report):
    """只裁剪首尾文本中的控制标记，留下标题内部的行内样式。"""
    if any("text" not in span or span.get("id") for span in spans):
        return None
    label = [report.copy_span(span) for span in spans if span.get("text")]
    if not label or not (marker := re.match(r"@tab(:active)?[ \t]+", label[0]["text"])):
        return None
    label[0]["text"] = label[0]["text"][marker.end():]
    title = "".join(s["text"] for s in label)
    value = ""
    if suffix := re.search(r"(?<=\S)#([^#\n]+)$", title):
        length = len(suffix[0])
        if length <= len(label[-1]["text"]):
            value = suffix[1].strip()
            label[-1]["text"] = label[-1]["text"][:-length].rstrip()
            title = title[:-length]
    title = title.strip()
    return {"title": title, "spans": [s for s in label if s["text"]], "value": value or title,
            "open": bool(marker[1]), "blocks": []}


def _tabs(nodes, blocks, group, report):
    # 软换行进入普通段落后会变为空格，须先确认标记独占一段。
    for node in nodes:
        if node.type == "paragraph" and re.match(r"@tab\b", node[0].content) and "\n" in node[0].content:
            return None
    items, values = [], set()
    selected = False
    for block in blocks:
        tab = _tab_label(block["spans"], report) if block["type"] == "paragraph" else None
        if not tab and any(s.get("text", "").startswith("@tab") for s in block.get("spans", [])):
            return None
        if tab:
            if not tab["title"] or tab["value"] in values:
                return None
            values.add(tab["value"])
            tab["open"] = tab["open"] and not selected
            selected |= tab["open"]
            items.append(tab)
        elif not items:
            return None
        else:
            items[-1]["blocks"].append(block)
    if len(items) >= 2 and all(item["blocks"] for item in items):
        return {"type": "tabs", "id": group, "items": items}


def _file_items(items):
    """文件树每项只有一组文件名和可选子列表。拒绝会被目录转换器丢弃的内容。"""
    for item in items:
        blocks = item["blocks"]
        if not blocks or "checked" in item or blocks[0]["type"] != "paragraph":
            return False
        spans = blocks[0]["spans"]
        if any(span.keys() - {"text", "bold", "code"} for span in spans):
            return False
        if not "".join(s.get("text", "") for s in spans).strip(" /\\"):
            return False
        if any(child["type"] != "list" or not _file_items(child["items"]) for child in blocks[1:]):
            return False
    return True


def container(node, article):
    render = article.blocks
    kind = _CONTAINER.match(node.info)[1].lower()
    spec = node.info.strip()[len(kind):].strip()
    attrs = attributes(spec)
    capability = CONTAINERS.get(kind)
    if capability and attrs.keys() - set(EXTENSIONS[capability].attributes):
        article.warn("MD_CONTAINER_ATTRIBUTE", "已忽略未支持的容器属性，请核对扩展参数。")
    if kind == "field":
        return [_field(spec, node.children, render)]
    blocks = render(node.children)
    source = attrs.get("title") or spec.split("{", 1)[0].strip().removeprefix("[").removesuffix("]")
    title = visible_text(source)
    if kind == "grid":
        images = []
        for block in blocks:
            for item in block["spans"] if block["type"] == "paragraph" else [block]:
                if item.get("type") == "image" and not item.get("spoiler"):
                    images.append(item)
                elif item.keys() == {"text"} and not item["text"].strip():
                    continue
                else:
                    article.warn("MD_GRID_MIXED", "图组含其他内容，已按原顺序显示。请将说明移到图组外。")
                    return blocks
        if images:
            return [_grid(attrs, images, article.warn)]
        article.warn("MD_GRID_EMPTY", "空图组无法显示，请添加图片。")
    elif kind in ("steps", "collapse"):
        if len(blocks) == 1 and blocks[0]["type"] == "list":
            if kind == "steps" and blocks[0]["ordered"]:
                blocks[0].update(steps=True, title=title)
                if re.fullmatch(r"\d{1,9}", attrs.get("start", "")):
                    blocks[0]["start"] = int(attrs["start"])
                return blocks
            elif kind == "collapse" and not blocks[0]["ordered"]:
                if panels := _panels(blocks[0]["items"], spec, article.report):
                    return panels
    elif kind == "tabs":
        key = spec[1:] if spec.startswith("#") else attrs.get("sync", "").strip()
        if group := _tabs(node.children, blocks, key, article.report):
            return [group]
    elif kind == "file-tree":
        if len(blocks) == 1 and blocks[0]["type"] == "list" and _file_items(blocks[0]["items"]):
            return [file_tree(attrs, blocks[0]["items"])]
    elif kind == "code-tree":
        return article.code_tree(attrs, blocks)
    elif kind == "field-group" and blocks and all(b["type"] == "field" for b in blocks):
        return [{"type": "field-group", "blocks": blocks}]
    elif kind in ADMONITIONS:
        spans = article.title_spans(source) if source else []
        return [{"type": "admonition", "kind": kind, "title": "".join(s.get("text", "") for s in spans),
                 "spans": spans, "blocks": blocks}]
    if kind != "grid":
        article.warn("MD_CONTAINER_SHAPE" if capability else "MD_CONTAINER_UNKNOWN",
                     "容器结构不符合要求，已保留普通正文。" if capability else "未支持的容器已转为普通正文。")
    if title and kind not in ("tabs", "collapse"):
        return [{"type": "paragraph", "spans": [{"text": title, "bold": True}]}, *blocks]
    return blocks or [{"type": "paragraph", "spans": [{"text": "〔此处内容暂时无法显示〕"}]}]
