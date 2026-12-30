"""将 HTML 的可见内容转换成正文已有的块和行内样式，不下发标签或执行脚本。"""
from dataclasses import dataclass, field
from html.parser import HTMLParser
import re

from markdown_it.tree import SyntaxTreeNode

from .article_links import link_style
from .code_blocks import code_block
from .directives import audio_span, html_video

_VOID = set("area base br col embed hr img input link meta param source track wbr".split())
_SKIP = {"script", "style", "template", "head"}
_STYLE = {"b": "bold", "strong": "bold", "i": "italic", "em": "italic",
          "s": "strike", "del": "strike", "strike": "strike", "u": "underline", "ins": "underline",
          "code": "code", "kbd": "code"}
_HEADINGS = {f"h{i}" for i in range(1, 7)}
_BLOCKS = _HEADINGS | set("address article aside blockquote details div dl dt dd figure figcaption footer header "
                          "hr li main ol p pre section summary table ul".split())


@dataclass
class Element:
    tag: str
    attrs: dict
    children: list = field(default_factory=list)


class HtmlContent(HTMLParser):
    def __init__(self, article):
        super().__init__()
        self.article = article
        self.root = Element("", {})
        self.stack = [self.root]

    def handle_starttag(self, tag, attrs):
        node = Element(tag, dict(attrs))
        if self.stack[-1].tag == "figure" or "data-no-enhance" in self.stack[-1].attrs:
            node.attrs["data-no-enhance"] = ""
        if tag not in _SKIP:
            self.stack[-1].children.append(node)
        if tag not in _VOID:
            self.stack.append(node)

    def handle_endtag(self, tag):
        for i in range(len(self.stack) - 1, 0, -1):
            if self.stack[i].tag == tag:
                del self.stack[i:]
                break

    def handle_data(self, data):
        self.stack[-1].children.append(data)

    def mixed(self, nodes, style):
        # markdown-it 会把开闭标签与其间的 Markdown 分成不同 token。
        for node in nodes:
            if node.type == "html_inline":
                self.feed(node.content)
            else:
                self.stack[-1].children.append(node)
        self.close()
        yield from self.inline(self.root.children, style)

    def inline(self, children, style):
        for node in children:
            if isinstance(node, str):
                text = re.sub(r"\s+", " ", node)
                yield {**style, "text": text}
                continue
            if not isinstance(node, Element):
                yield from self.article.inline([node], **style)
                continue
            tag, attrs = node.tag, node.attrs
            anchor = attrs.get("id") or (tag == "a" and attrs.get("name"))
            if anchor:
                yield {"text": "", "id": anchor}
            if tag == "br":
                yield {**style, "text": "\n"}
            elif tag == "img" and attrs.get("src"):
                yield {**style, **self.article.picture(attrs, attrs.get("alt") or "")}
            elif tag in ("video", "audio", "iframe", "embed"):
                src = attrs.get("src") or next((e.attrs.get("src") for e in node.children
                                                if isinstance(e, Element) and e.tag == "source"), None)
                if tag == "audio" and src:
                    yield {**style, **audio_span(attrs.get("title") or src, src)}
                elif src and (video := html_video(tag, src, attrs)):
                    yield video
                elif src and (link := link_style({"href": src})):
                    yield {**style, **link, "text": attrs.get("title") or src}
                yield from self.inline(node.children, style)
            else:
                inner = style
                if tag in _STYLE:
                    inner = {**style, _STYLE[tag]: True}
                elif tag == "abbr" and attrs.get("title"):
                    inner = {**style, "abbr": True, "tooltip": attrs["title"]}
                elif tag in ("sub", "sup"):
                    inner = {**style, "script": tag}
                elif tag == "a":
                    inner = {**style, **link_style(attrs, self.article.directory)}
                elif tag == "mark":
                    inner = {**style, "mark": "primary"}
                if not node.children and (label := attrs.get("label") or attrs.get("alt")):
                    yield {**inner, "text": label}
                yield from self.inline(node.children, inner)

    def parse(self, nodes):
        # 空行会切断 html_block，而不一定关闭 HTML 容器。保留同层开闭标签之间的 Markdown 子树。
        for node in nodes:
            if node.type == "html_block":
                self.feed(node.content)
                if len(self.stack) == 1:
                    yield from self.flush_blocks()
            elif len(self.stack) > 1:
                self.stack[-1].children.append(node)
            else:
                yield from self.article.block(node)
        self.close()
        yield from self.flush_blocks()

    def flush_blocks(self):
        if self.article.mdx:
            _collapse_expressions(self.root)
        yield from self.blocks(self.root.children)
        self.root.children.clear()

    def blocks(self, children):
        pending = []
        for node in children:
            if isinstance(node, str) or (isinstance(node, Element) and node.tag not in _BLOCKS):
                pending.append(node)
                continue
            yield from self.article.paragraph_items(self.inline(pending, {}))
            pending.clear()
            if isinstance(node, SyntaxTreeNode):
                yield from self.article.block(node)
            else:
                yield from self.block(node)
        yield from self.article.paragraph_items(self.inline(pending, {}))

    def block(self, node):
        tag, attrs, children = node.tag, node.attrs, node.children
        if tag not in _HEADINGS and attrs.get("id"):
            yield {"type": "anchor", "id": attrs["id"]}
        if tag in _HEADINGS:
            spans = self.article.text_spans(self.inline(children, {}))
            yield {"type": "heading", "level": int(tag[1]), "spans": spans,
                   "id": self.article.heading_id(spans, attrs.get("id"))}
        elif tag == "hr":
            yield {"type": "rule"}
        elif tag == "pre":
            yield code_block("", _text(children))
        elif tag == "blockquote":
            yield {"type": "quote", "blocks": list(self.blocks(children))}
        elif tag == "details":
            summary = next(_elements(children, "summary"), None)
            body = [child for child in children if child is not summary]
            spans = self.article.text_spans(self.inline(summary.children, {})) if summary else []
            yield {"type": "admonition", "kind": "details", "open": "open" in attrs,
                   "title": "".join(s.get("text", "") for s in spans).strip(), "spans": spans,
                   "blocks": list(self.blocks(body))}
        elif tag in ("ol", "ul"):
            start = attrs.get("start") or ""
            yield {"type": "list", "ordered": tag == "ol", "start": int(start) if re.fullmatch(r"\d{1,9}", start) else 1,
                   "items": [{"blocks": list(self.block(li))} for li in _elements(children, "li")]}
        elif tag == "table":
            for caption in _elements(children, "caption"):
                yield from self.blocks(caption.children)
            groups = []
            for element in _elements(children, "tr", "thead", "tbody", "tfoot"):
                if element.tag == "tr":
                    if not groups or groups[-1][0] != "tr":
                        groups.append(("tr", []))
                    groups[-1][1].append(element)
                else:
                    groups.append((element.tag, list(_elements(element.children, "tr"))))
            rows = [row for _, group in groups for row in self.table_rows(group)]
            width = max(map(len, rows), default=0)
            if width:
                yield {"type": "table", "align": ["left"] * width,
                       "rows": [row + [None] * (width - len(row)) for row in rows]}
        else:
            yield from self.blocks(children)

    def cell_spans(self, children):
        """保留平铺文本供摘要与锚点使用，将块边界与行内换行区分开。"""
        spans, anchors = [], []
        for row, layout in _cell_lines(self.blocks(children)):
            if layout is None:
                anchors.extend(row)
                continue
            if spans:
                spans.append({"text": "\n", "blockBreak": True})
            line = self.article.text_spans(row)
            line[0].update(layout)
            spans.extend(anchors)
            anchors.clear()
            spans.extend(line)
        return spans + anchors

    def table_rows(self, group):
        """合并格只在左上角保存内容，其余位置留空。rowspan=0 延伸到当前行组末尾。"""
        occupied = []
        for index, tr in enumerate(group):
            row, col = [], 0
            for cell in _elements(tr.children, "td", "th"):
                while col < len(occupied) and occupied[col] > index:
                    col += 1
                across = _span(cell.attrs.get("colspan"), 1, 1000)
                down = _span(cell.attrs.get("rowspan"), 0, len(group) - index) or len(group) - index
                align = (cell.attrs.get("align") or tr.attrs.get("align") or "").lower()
                css = re.search(r"(?:^|;)\s*text-align:\s*(left|right|center)\b", cell.attrs.get("style") or "", re.I)
                if css:
                    align = css[1].lower()
                spans = self.cell_spans(cell.children)
                for anchor in (cell.attrs.get("id"), tr.attrs.get("id") if not row else None):
                    if anchor:
                        spans.insert(0, {"text": "", "id": anchor})
                row.extend([None] * (col - len(row)))
                row.append({"spans": spans, "header": cell.tag == "th", "align": align,
                            "rowspan": down, "colspan": across})
                occupied[col:col + across] = [index + down] * across
                col += across
            yield row + [None] * (len(occupied) - len(row))


def _cell_lines(blocks, depth=0):
    layout = {"listDepth": depth} if depth else {}
    for block in blocks:
        kind = block["type"]
        if kind == "anchor":
            yield [{"text": "", "id": block["id"]}], None
        elif kind == "code":
            yield [{"text": block["code"].removesuffix("\n"), "pre": True}], layout
        elif kind == "list":
            for number, item in enumerate(block["items"], block["start"]):
                marker = {"number": number} if block["ordered"] else {"bullet": True}
                for row, child in _cell_lines(item["blocks"], depth + 1):
                    # 嵌套列表有自己的标记，锚点与同一项的后续段落不占用编号。
                    if marker and child and child["listDepth"] == depth + 1:
                        child = {**child, **marker}
                        marker = None
                    yield row, child
        elif block.get("spans"):
            yield block["spans"], layout
        elif "blocks" in block:
            yield from _cell_lines(block["blocks"], depth)
        elif kind in ("image", "video", "equation"):
            yield [block], layout


def _span(value, minimum, maximum):
    if not value or not re.fullmatch(r"\d{1,5}", value):
        return 1
    return min(maximum, max(minimum, int(value)))


def _elements(children, *tags):
    return (e for e in children if isinstance(e, Element) and e.tag in tags)


def _text(children):
    return "".join(_text(e.children) if isinstance(e, Element) else e for e in children)


def _collapse_expressions(parent):
    """跨标签的 JSX 表达式只显示一次占位，保留其前后的静态兄弟节点。"""
    depth = 0
    result = []
    for child in parent.children:
        if not isinstance(child, str):
            if not depth:
                if isinstance(child, Element) and child.tag not in ("code", "pre"):
                    _collapse_expressions(child)
                result.append(child)
            continue
        for part in re.split(r"([{}])", child):
            if part == "{":
                if not depth:
                    result.append("〔动态内容〕")
                depth += 1
            elif depth and part == "}":
                depth -= 1
            elif part and not depth:
                result.append(part)
    parent.children = result
