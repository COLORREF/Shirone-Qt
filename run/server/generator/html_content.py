"""将 HTML 的可见内容转换成正文已有的块和行内样式，不下发标签或执行脚本。"""
from dataclasses import dataclass, field
from html.parser import HTMLParser
import re

from markdown_it.rules_block import heading, html_block, lheading, paragraph, table
from markdown_it.rules_inline import html_inline
from markdown_it.tree import SyntaxTreeNode

from .article_links import link_style
from .code_blocks import code_block
from .directives import audio_span, html_video
from .html_tables import table_blocks
from .mdx import _expression_end, extend_mdx_paragraph, fallback_label

_VOID = set("area base br col embed hr img input link meta param source track wbr".split())
_SKIP = {"script", "style", "template", "head"}
_STYLE = {"b": "bold", "strong": "bold", "i": "italic", "em": "italic",
          "s": "strike", "del": "strike", "strike": "strike", "u": "underline", "ins": "underline",
          "code": "code", "kbd": "code"}
_HEADINGS = {f"h{i}" for i in range(1, 7)}
_TABLE = set("table thead tbody tfoot caption tr td th".split())
_BLOCKS = _HEADINGS | _TABLE | set("article blockquote details div figure figcaption hr li ol p pre section summary ul".split())
_MEDIA = {"video", "audio", "iframe", "embed"}
_SUPPORTED = _BLOCKS | _STYLE.keys() | _MEDIA | set("a abbr br img mark source span sub sup".split())
_BREAK_WRAPPERS = set("address aside dl dt dd footer header main nav form".split())
_CELL = {"align", "rowspan", "colspan"}
_ATTRIBUTES = {
    "a": {"name", "href", "title"}, "abbr": {"title"},
    "img": {"src", "title", "alt", "width", "height", "data-no-enhance"},
    "video": {"src", "title", "preload"}, "source": {"src"},
    "audio": {"src", "title"}, "iframe": {"src", "title"}, "embed": {"src", "title"},
    "ol": {"start"}, "details": {"open"}, "tr": {"align"}, "td": _CELL, "th": _CELL,
}
_LABELS = {"label", "alt", "title"}
_ALIGN = re.compile(r"\s*text-align\s*:\s*(left|right|center)\s*;?\s*", re.I)
_MAX_DEPTH = 24
_MAX_RAW_LINES = 4096
_MAX_RAW_LENGTH = 512 * 1024
_ACTIVE_START = re.compile(r"<(?:script|style|head|template)\b", re.I)
_INLINE_LITERAL = re.compile(r"<(code|kbd|script|style)(?=[\s>])", re.I)


def install_html_rules(md):
    md.block.ruler.at("html_block", html_block_rule, {"alt": ["paragraph", "reference", "blockquote"]})
    md.block.ruler.at("paragraph", _protect_inline_blocks(paragraph))
    md.block.ruler.at("heading", _protect_inline_blocks(heading), {"alt": ["paragraph", "reference", "blockquote"]})
    md.block.ruler.at("lheading", _protect_inline_blocks(lheading))
    md.block.ruler.at("table", _protect_inline_blocks(table), {"alt": ["paragraph", "reference"]})
    md.inline.ruler.at("html_inline", html_inline_rule)


def html_inline_rule(state, silent):
    """让封闭的代码和脚本留在单个 HTML token 内，不再解释其中的 Markdown。"""
    start = state.pos
    if not html_inline(state, silent):
        return False
    match = _INLINE_LITERAL.match(state.src, start)
    if match and not state.src.startswith("/>", state.pos - 2):
        end = re.compile(r"</" + match[1] + r"\s*>", re.I).search(
            state.src, state.pos, min(state.posMax, state.pos + 65536))
        if end:
            state.pos = end.end()
            if not silent:
                state.tokens[-1].content = state.src[start:state.pos]
    return True


class _RawRegion(HTMLParser):
    """避免空行将预格式文本、脚本等切回 Markdown。"""

    # 不支持的 title/textarea 是普通包装，不应把内部脚本转成可见文字。
    RCDATA_CONTENT_ELEMENTS = ()

    def __init__(self):
        super().__init__()
        self.pending = []

    def handle_starttag(self, tag, attrs):
        if tag in _SKIP or tag in ("pre", "code"):
            self.pending.append(tag)

    def handle_endtag(self, tag):
        if self.pending and self.pending[-1] == tag:
            self.pending.pop()


def html_block_rule(state, start, end, silent):
    """保留 markdown-it 的块判定、缩进及源行号，只延长未闭合的原文区。"""
    if not html_block(state, start, end, silent):
        return False
    if silent or state.line == end:
        return True
    token = state.tokens[-1]
    region = _RawRegion()
    region.feed(token.content)
    line = _extend_raw(state, end, region)
    if line > state.line:
        state.line = token.map[1] = line
        token.content = state.getLines(start, line, state.blkIndent, True)
    return True


def _protect_inline_blocks(rule):
    """标题、段落和管道表格都可能开始一段跨行脚本。保留原生分块和代码转义。"""
    def protected(state, start, end, silent):
        offset = len(state.tokens)
        if not rule(state, start, end, silent):
            return False
        if silent:
            return True
        if rule == paragraph and state.line < end and state.env.get("mdx"):
            token = state.tokens[-2]
            if "{" in token.content:
                extend_mdx_paragraph(state, start, end, token)
        if not _ACTIVE_START.search(state.src, state.bMarks[start], state.eMarks[state.line - 1]):
            return True
        hidden = []
        for token in state.tokens[offset:]:
            if token.type != "inline":
                continue
            if hidden:
                # 表格各单元格会独立转换，延续前一格未闭合的隐藏区域。
                token.content = "".join(f"<{tag}>" for tag in hidden) + token.content
            if not _ACTIVE_START.search(token.content):
                continue
            region = _RawRegion()
            tokens = []
            state.md.inline.parse(token.content, state.md, {}, tokens)
            for part in tokens:
                if part.type == "html_inline":
                    region.feed(part.content)
            hidden = [tag for tag in region.pending if tag in _SKIP]
        if hidden and state.line < end:
            line = _extend_raw(state, end, region)
            token = next(t for t in reversed(state.tokens) if t.type == "inline")
            token.content += "\n" + state.getLines(state.line, line, state.blkIndent, False)
            state.line = token.map[1] = state.tokens[offset].map[1] = line
        return True
    return protected


def _extend_raw(state, end, region):
    line = state.line
    first = line
    while region.pending and line < end:
        if state.sCount[line] < state.blkIndent and not state.isEmpty(line):
            break
        if (line - state.line >= _MAX_RAW_LINES or
                state.eMarks[line] - state.bMarks[state.line] > _MAX_RAW_LENGTH):
            # 超限的原文区不再向前探测。活动内容的边界不明时不能暴露其后半段。
            return end if any(tag in _SKIP for tag in region.pending) else state.line
        line += 1
        if "</" in state.src[state.bMarks[line - 1]:state.eMarks[line - 1]]:
            region.feed(state.getLines(first, line, state.blkIndent, True))
            first = line
    # 未闭合的代码区不能吞掉后续段落。活动内容必须继续遮蔽到明确的结束标签。
    return line if not region.pending or any(tag in _SKIP for tag in region.pending) else state.line


@dataclass
class Element:
    tag: str
    attrs: dict
    line: int | None = None
    children: list = field(default_factory=list)


def _is_block(child):
    if isinstance(child, SyntaxTreeNode):
        return child.block
    return isinstance(child, Element) and (child.tag in _BLOCKS or child.tag in _BREAK_WRAPPERS
                                           or any(_is_block(c) for c in child.children))


class HtmlContent(HTMLParser):
    RCDATA_CONTENT_ELEMENTS = ()

    def __init__(self, article):
        super().__init__()
        self.article = article
        self.root = Element("", {})
        self.stack = [self.root]
        self.hidden = []
        self.overflow = 0
        self.line_offset = None

    def attributes(self, tag, source, line):
        # 只物化允许的属性。任何样式、事件及未求值的 JSX 表达式都不会进入正文。
        allowed = _ATTRIBUTES.get(tag, () if tag in _SUPPORTED else _LABELS)
        attrs = {}
        for key, value in source:
            value = value or ""
            if self.article.mdx and "{" in value:
                self.article.warn("MD_MDX_DYNAMIC", "HTML 属性含动态表达式，已忽略该属性。", line)
            elif key == "style" and tag in ("td", "th") and (match := _ALIGN.fullmatch(value)):
                attrs["align"] = match[1].lower()
            elif key == "align" and key in allowed and value.lower() in ("left", "right", "center"):
                attrs[key] = value.lower()
            elif key == "id" or (key in allowed and key != "align"):
                attrs[key] = value
            else:
                self.article.warn("MD_HTML_ATTRIBUTE", "已忽略不支持的 HTML 属性、样式或事件。", line)
        return attrs

    def handle_starttag(self, tag, attrs):
        line = self.line_offset + self.getpos()[0] if self.line_offset is not None else None
        if tag in _SKIP:
            if not self.hidden:
                self.article.warn("MD_HTML_HIDDEN", "已移除脚本、样式、模板或文档头，示例请写在代码围栏内。", line)
            self.hidden.append(tag)
            return
        if self.hidden:
            return
        if len(self.stack) > _MAX_DEPTH:
            if not self.overflow:
                self.article.warn("MD_HTML_LIMIT", "HTML 嵌套过深，已将更深的标签简化为文字。", line)
            self.overflow += int(tag not in _VOID)
            return
        if tag not in _SUPPORTED:
            if self.article.mdx and self.get_starttag_text()[1:2].isupper():
                self.article.warn("MD_MDX_UNKNOWN", "未支持的组件已改为静态内容或占位。", line)
            else:
                self.article.warn("MD_HTML_TAG", "未支持的标签已改为普通内容或替代文字。", line)
        node = Element(tag, self.attributes(tag, attrs, line), line)
        if self.stack[-1].tag == "figure" or "data-no-enhance" in self.stack[-1].attrs:
            node.attrs["data-no-enhance"] = ""
        self.stack[-1].children.append(node)
        if tag not in _VOID:
            self.stack.append(node)

    def handle_endtag(self, tag):
        if self.hidden:
            if tag == self.hidden[-1]:
                self.hidden.pop()
            return
        if tag in _VOID:
            return
        if self.overflow:
            self.overflow -= 1
            return
        for i in range(len(self.stack) - 1, 0, -1):
            if self.stack[i].tag == tag:
                if i != len(self.stack) - 1:
                    self.article.warn("MD_HTML_MALFORMED", "HTML 结束标签错位，已保留能识别的内容。")
                del self.stack[i:]
                return
        self.article.warn("MD_HTML_MALFORMED", "已忽略没有对应起始标签的 HTML 结束标签。")

    def handle_data(self, data):
        if not self.hidden:
            self.stack[-1].children.append(data)

    def finish(self):
        self.close()
        if self.hidden or len(self.stack) > 1:
            line = self.stack[1].line if len(self.stack) > 1 else None
            self.article.warn("MD_HTML_MALFORMED", "HTML 标签未闭合，已仅保留可确认的正文。", line)

    def mixed(self, nodes, style):
        # markdown-it 会把开闭标签与其间的 Markdown 分成不同 token。
        for node in nodes:
            if node.type == "html_inline":
                self.feed(node.content)
            else:
                self.handle_data(node)
        self.finish()
        yield from self.inline(self.root.children, style)

    def plain_text(self, nodes):
        """图片描述只收集可见文字，复用相同的隐藏标签处理，不触发链接、图片和注解。"""
        for node in nodes:
            if node.type == "html_inline":
                self.feed(node.content)
            elif not self.hidden:
                mdx = self.article.mdx
                self.handle_data(mdx.text(node.content) if mdx and node.type == "text" else node.content)
        self.finish()
        return "".join(_text(self.root.children))

    def media(self, node, style):
        tag, attrs = node.tag, node.attrs
        src = attrs.get("src") or next((e.attrs["src"] for e in _elements(node.children, "source")
                                        if e.attrs.get("src")), "")
        title = attrs.get("title")
        if tag == "audio" and src and (audio := audio_span(title or src, src)).get("audio"):
            yield {**style, **audio}
        elif tag in ("video", "iframe") and src and (video := html_video(tag, src, attrs)):
            yield video
        else:
            self.article.warn("MD_HTML_MEDIA", "无法嵌入此媒体，已保留安全链接或替代文字。", node.line)
            link = link_style({"href": src})
            if link:
                yield {**style, **link, "text": title or src}
            elif title or not any(_visible(n) for n in node.children):
                yield {**style, "text": title or "〔媒体不可用〕"}
        yield from self.inline(node.children, style)

    def inline(self, children, style):
        for node in children:
            if isinstance(node, str):
                yield {**style, "text": re.sub(r"\s+", " ", node)}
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
            elif tag == "img":
                if attrs.get("src"):
                    yield {**style, **self.article.picture(attrs, attrs.get("alt") or "")}
                else:
                    self.article.warn("MD_HTML_IMAGE", "图片缺少可用地址，已保留替代文字。", node.line)
                    yield {**style, "text": attrs.get("alt") or attrs.get("title") or "〔图片不可用〕"}
            elif tag in _MEDIA:
                yield from self.media(node, style)
            else:
                inner = style
                if tag in _STYLE:
                    inner = {**style, _STYLE[tag]: True}
                elif tag == "abbr" and attrs.get("title"):
                    inner = {**style, "abbr": True, "tooltip": attrs["title"]}
                elif tag in ("sub", "sup"):
                    inner = {**style, "script": tag}
                elif tag == "a":
                    link = link_style(attrs, self.article.directory)
                    if attrs.get("href") and not link:
                        self.article.warn("MD_HTML_LINK", "链接地址无效，已仅保留可见文字。", node.line)
                    inner = {**style, **link}
                elif tag == "mark":
                    inner = {**style, "mark": "primary"}
                if tag not in _SUPPORTED and not any(_visible(c) for c in node.children):
                    if tag not in ("meta", "link", "base", "wbr", "col", "track"):
                        yield {**inner, "text": fallback_label(attrs)}
                elif tag == "a" and not node.children and attrs.get("href"):
                    yield {**inner, "text": attrs.get("title") or inner.get("href") or "〔链接不可用〕"}
                else:
                    yield from self.inline(node.children, inner)

    def parse(self, nodes):
        # 空行可切断 html_block。普通 HTML 容器中的 Markdown 保持为同层子树。
        for node in nodes:
            if node.type == "html_block":
                with self.article.at(node):
                    self.line_offset = node.map[0] + 1 - self.getpos()[0] if node.map else None
                    self.feed(_mask_expressions(node.content, self.article, node.map[0] + 1 if node.map else 1))
                    # 完整的 pre/code 已由块规则保护。破损的代码区在本片段结束，
                    # 不把后续 Markdown 节点或未确认可见性的原稿并入代码。
                    for i, entry in enumerate(self.stack):
                        if entry.tag in ("pre", "code"):
                            self.article.warn("MD_HTML_MALFORMED", "代码标签未闭合，已在当前片段结束。", entry.line)
                            del self.stack[i:]
                            break
                    if len(self.stack) == 1 and not self.hidden:
                        yield from self.flush_blocks()
            elif self.hidden:
                continue
            elif len(self.stack) > 1:
                # 空行后若正文以“文字</details>”结尾，结束标签属于段落的
                # 行内 token。只将确定匹配外层的后缀还给外层，避免收起后文。
                if node.type == "paragraph":
                    parts = node[0].children
                    opened = self.stack[-1]
                    for count in range(min(len(self.stack) - 1, len(parts)), 0, -1):
                        if all(token.type == "html_inline" and token.content.lower() == f"</{element.tag}>"
                               for token, element in zip(parts[-count:], reversed(self.stack[-count:]))):
                            del self.stack[-count:]
                            del parts[-count:]
                            break
                    if parts:
                        opened.children.append(node)
                    if len(self.stack) == 1:
                        yield from self.flush_blocks()
                else:
                    self.handle_data(node)
            else:
                yield from self.article.block(node)
        self.finish()
        yield from self.flush_blocks()

    def flush_blocks(self):
        yield from self.blocks(self.root.children)
        self.root.children.clear()

    def blocks(self, children):
        pending = []
        for node in children:
            if not _is_block(node):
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
        if tag in _HEADINGS and not any(_is_block(c) for c in children):
            spans = self.article.text_spans(self.inline(children, {}))
            yield {"type": "heading", "level": int(tag[1]), "spans": spans,
                   "id": self.article.heading_id(spans, attrs.get("id"))}
        elif tag == "hr":
            yield {"type": "rule"}
        elif tag == "pre":
            where = self.article.locate(node.line) if node.line else self.article.location
            yield self.article.report.track(code_block("", "".join(_text(children))), where)
        elif tag in _MEDIA:
            # 标签中有块级备用正文时，播放器与正文各输出一次。
            sources = list(_elements(children, "source"))
            yield from self.article.paragraph_items(self.media(Element(tag, attrs, node.line, sources), {}))
            yield from self.blocks(c for c in children if c not in sources)
        elif tag == "blockquote":
            yield {"type": "quote", "blocks": list(self.blocks(children))}
        elif tag == "details":
            summary = next(_elements(children, "summary"), None)
            if summary and any(_is_block(c) for c in summary.children):
                self.article.warn("MD_HTML_DETAILS", "折叠标题含块级内容，已将原标题移入折叠正文。", node.line)
                summary = None
            body = [child for child in children if child is not summary]
            spans = self.article.text_spans(self.inline(summary.children, {})) if summary else []
            yield {"type": "admonition", "kind": "details", "open": "open" in attrs,
                   "title": "".join(s.get("text", "") for s in spans).strip(), "spans": spans,
                   "blocks": list(self.blocks(body))}
        elif tag in ("ol", "ul"):
            items = [child for child in children if not isinstance(child, str) or child.strip()]
            if not items or not all(isinstance(item, Element) and item.tag == "li" for item in items):
                self.article.warn("MD_HTML_LIST", "列表含非列表项，已按原顺序显示普通内容。", node.line)
                yield from self.blocks(children)
                return
            start = attrs.get("start", "1")
            if not re.fullmatch(r"\d{1,9}", start):
                self.article.warn("MD_HTML_LIST", "列表起始编号无效，已从 1 开始。", node.line)
                start = "1"
            yield {"type": "list", "ordered": tag == "ol", "start": int(start),
                   "items": [{"blocks": list(self.block(item))} for item in items]}
        elif tag == "table":
            yield from table_blocks(self, node)
        else:
            if tag in _HEADINGS or tag not in _BLOCKS and tag in _SUPPORTED:
                self.article.warn("MD_HTML_FLOW", "行内标签或标题含块级内容，已保留普通正文。", node.line)
                if tag in _HEADINGS and attrs.get("id"):
                    yield {"type": "anchor", "id": attrs["id"]}
            yield from self.blocks(children)


def _elements(children, *tags):
    return (e for e in children if isinstance(e, Element) and e.tag in tags)


def _visible(child):
    return bool(child.strip()) if isinstance(child, str) else not isinstance(child, Element) or child.tag != "source"


def _text(children):
    for child in children:
        if isinstance(child, Element):
            yield from _text(child.children)
        elif isinstance(child, str):
            yield child


def _mask_expressions(source, article, line):
    """在 HTML 分词前遮住 JSX。箭头和字符串中的 >、} 不能截断属性或泄露表达式。"""
    if not article.mdx or "{" not in source:
        return source
    region = _RawRegion()
    parts = []
    pos = 0
    while (start := source.find("{", pos)) != -1:
        prefix = source[pos:start]
        region.feed(prefix)
        parts.append(prefix)
        line += prefix.count("\n")
        if region.pending or region.rawdata.startswith("<!--"):
            # pre/code 内的字面量、注释和本来就会被移除的脚本不进入 MDX 处理。
            boundary = "-->" if region.rawdata.startswith("<!--") else "</"
            pos = source.find(boundary, start)
            if pos == -1:
                return "".join(parts) + source[start:]
            literal = source[start:pos]
            parts.append(literal)
            region.feed(literal)
            line += literal.count("\n")
            continue
        end = _expression_end(source, start, len(source)) or len(source)
        article.warn("MD_MDX_DYNAMIC", "HTML 内的动态表达式已忽略或改为占位。", line)
        # 不完整标签由 HTMLParser 暂存。保留属性位置的花括号，让白名单拒收该值。
        replacement = "〔动态内容〕"
        if region.rawdata.startswith("<"):
            replacement = '"{}"' if region.rawdata.rstrip().endswith("=") else "{}"
        lines = source.count("\n", start, end)
        replacement += "\n" * lines
        parts.append(replacement)
        region.feed(replacement)
        line += lines
        pos = end
    parts.append(source[pos:])
    return "".join(parts)
