"""将 HTML 的可见内容转换成正文已有的块和行内样式，不下发标签或执行脚本。"""
from dataclasses import dataclass, field
from html.parser import HTMLParser
import re

from .article_links import link_style
from .code_blocks import code_block
from .directives import audio_span, html_video

_VOID = set("area base br col embed hr img input link meta param source track wbr".split())
_SKIP = {"script", "style", "template", "head"}
_STYLE = {"b": "bold", "strong": "bold", "i": "italic", "em": "italic",
          "s": "strike", "del": "strike", "code": "code", "kbd": "code"}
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
                elif tag == "a":
                    inner = {**style, **link_style(attrs, self.article.directory)}
                elif tag == "mark":
                    inner = {**style, "mark": "primary"}
                if not node.children and (label := attrs.get("label") or attrs.get("alt")):
                    yield {**inner, "text": label}
                yield from self.inline(node.children, inner)

    def parse(self, text):
        self.feed(text)
        self.close()
        if self.article.mdx:
            _collapse_expressions(self.root)
        yield from self.blocks(self.root.children)

    def blocks(self, children):
        pending = []
        for node in children:
            if not isinstance(node, Element) or node.tag not in _BLOCKS:
                pending.append(node)
                continue
            yield from self.article.paragraph_items(self.inline(pending, {}))
            pending.clear()
            yield from self.block(node)
        yield from self.article.paragraph_items(self.inline(pending, {}))

    def block(self, node):
        tag, attrs, children = node.tag, node.attrs, node.children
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
            yield {"type": "admonition", "kind": "details", "open": "open" in attrs,
                   "title": _text(summary.children).strip() if summary else "",
                   "blocks": list(self.blocks(body))}
        elif tag in ("ol", "ul"):
            start = attrs.get("start") or ""
            yield {"type": "list", "ordered": tag == "ol", "start": int(start) if re.fullmatch(r"\d{1,9}", start) else 1,
                   "items": [{"blocks": list(self.blocks(li.children))} for li in _elements(children, "li")]}
        elif tag == "table":
            for caption in _elements(children, "caption"):
                yield from self.blocks(caption.children)
            rows = []
            for group in _elements(children, "tr", "thead", "tbody", "tfoot"):
                for row in [group] if group.tag == "tr" else _elements(group.children, "tr"):
                    rows.append([self.article.text_spans(self.inline(cell.children, {}))
                                 for cell in _elements(row.children, "td", "th")])
            columns = max(map(len, rows), default=0)
            if columns:
                yield {"type": "table", "align": ["left"] * columns,
                       "rows": [row + [[]] * (columns - len(row)) for row in rows]}
        else:
            yield from self.blocks(children)


def _elements(children, *tags):
    return (e for e in children if isinstance(e, Element) and e.tag in tags)


def _text(children):
    return "".join(_text(e.children) if isinstance(e, Element) else e for e in children)


def _collapse_expressions(parent):
    """跨标签的 JSX 表达式只显示一次占位，保留其前后的静态兄弟节点。"""
    depth = 0
    result = []
    for child in parent.children:
        if isinstance(child, Element):
            if not depth:
                if child.tag not in ("code", "pre"):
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


def mdx_text(text):
    """只替换 MDX 正文中的动态表达式，保留示例代码和公式。"""
    return re.sub(r"\{[^{}\n]+}", "〔动态内容〕", text)
