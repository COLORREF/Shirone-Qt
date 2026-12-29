"""将 Markdown 转为与 UI 无关的块树，字体、布局与配色留给客户端。"""
from __future__ import annotations

import re
from html.parser import HTMLParser

from markdown_it.tree import SyntaxTreeNode

from .article_links import link_style
from .code_blocks import code_block
from .markdown_extensions import container, make_parser, media_link, snippet

_PARSER = make_parser()
_INLINES = {"strong": "bold", "em": "italic", "s": "strike"}
_WIDTH = re.compile(r"(?<!\S)w-(\d{1,3})%(?!\S)")


class _Images(HTMLParser):
    """仅提取 HTML 图片属性，不下发可执行 HTML。"""
    def __init__(self):
        super().__init__()
        self.images = []

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == "img" and attrs.get("src"):
            self.images.append(attrs)


def _plain(spans):
    return "".join(s.get("text", s.get("alt", "")) for s in spans)


class Article:
    def __init__(self, image, snippets, directory=""):
        self.directory = directory
        self.image = image
        self.snippets = snippets
        self.headings = set()

    def parse(self, body):
        env = {}
        root = SyntaxTreeNode(_PARSER.parse(body, env))
        self.footnotes = env.get("footnotes", {}).get("list", {})
        for key, note in self.footnotes.items():
            self.headings.add(f"fn-{key + 1}")
            for ref in range(note.get("count", 1)):
                self.headings.add(f"fnref-{key + 1}-{ref + 1}")
        self.notes = env.get("notes", {})
        self.note_pattern = None
        if self.notes:
            terms = [re.escape(t) if t.startswith("[+") else rf"(?<!\w){re.escape(t)}(?!\w)"
                     for t in sorted(self.notes, key=len, reverse=True)]
            self.note_pattern = re.compile("(" + "|".join(terms) + ")")
        return {"blocks": self.blocks(root.children)}

    def heading_id(self, spans):
        base = re.sub(r"[^\w -]", "", _plain(spans).lower()).replace(" ", "-") or "section"
        slug = base
        index = 0
        while slug in self.headings:
            index += 1
            slug = f"{base}-{index}"
        self.headings.add(slug)
        return slug

    def picture(self, attrs, alt):
        percent = 0
        for match in _WIDTH.finditer(alt):
            if 1 <= int(match[1]) <= 100:
                percent = int(match[1])
                alt = " ".join((alt[:match.start()] + alt[match.end():]).split())
                break
        return {"type": "image", **self.image(attrs["src"]), "alt": alt,
                "title": attrs.get("title") or "", "percent": percent}

    def html_images(self, text):
        parser = _Images()
        parser.feed(text)
        for attrs in parser.images:
            yield self.picture(attrs, attrs.get("alt") or "")

    def inline(self, nodes, **style):
        for node in nodes:
            kind = node.type
            if kind in _INLINES:
                yield from self.inline(node.children, **{**style, _INLINES[kind]: True})
            elif kind == "highlight":
                yield from self.inline(node.children, **{**style, **node.meta})
            elif kind == "link":
                yield from self.inline(node.children, **{**style, **link_style(node.attrs, self.directory)})
            elif kind == "image":
                yield {**style, **self.picture(node.attrs, _plain(self.inline(node.children)))}
            elif kind == "html_inline":
                if re.fullmatch(r"<br\s*/?>", node.content, re.I):
                    yield {"text": "\n"}
                else:
                    yield from self.html_images(node.content)
            elif kind == "footnote_ref":
                index = node.meta["id"] + 1
                ref = node.meta.get("subId", 0) + 1
                yield {**style, "text": f"[{index}]", "href": f"#fn-{index}", "id": f"fnref-{index}-{ref}"}
            elif kind == "math_inline":
                yield {**style, "text": node.content, "formula": True}
            elif kind == "code_inline":
                yield {**style, "text": node.content, "code": True}
            elif kind in ("softbreak", "hardbreak"):
                yield {**style, "text": " " if kind == "softbreak" else "\n"}
            elif node.content:
                if not self.note_pattern or "href" in style:
                    yield {**style, "text": node.content}
                    continue
                for part in self.note_pattern.split(node.content):
                    if part in self.notes:
                        yield {**style, "text": "ⓘ" if part.startswith("[+") else part,
                               "tooltip": self.notes[part]}
                    elif part:
                        yield {**style, "text": part}

    def spans(self, inline):
        # 表格单元格及标题只有行内内容，内嵌图片降级为替代文字。
        return [{"text": item["alt"], **link_style(item)} if "alt" in item else item for item in self.inline(inline.children)]

    def paragraph(self, inline):
        link = media_link(inline.content)
        if link:
            yield {"type": "paragraph", "spans": [link]}
            return
        spans = []
        for item in self.inline(inline.children):
            if item.get("type") == "image":
                if _plain(spans).strip():
                    yield {"type": "paragraph", "spans": spans}
                spans = []
                yield item
            else:
                spans.append(item)
        if _plain(spans).strip():
            yield {"type": "paragraph", "spans": spans}

    def blocks(self, nodes):
        return [block for node in nodes for block in self.block(node)]

    def block(self, node):
        kind = node.type
        if kind == "paragraph":
            yield from self.paragraph(node[0])
        elif kind == "heading":
            spans = self.spans(node[0])
            yield {"type": "heading", "level": int(node.tag[1]), "id": self.heading_id(spans), "spans": spans}
        elif kind == "hr":
            yield {"type": "rule"}
        elif kind in ("fence", "code_block"):
            if node.info.strip() == "mermaid":
                yield {"type": "diagram", "mermaid": node.content}
            else:
                yield code_block(node.info, node.content)
        elif kind == "math_block":
            yield {"type": "equation", "text": node.content.strip(), "formula": True}
        elif kind == "blockquote":
            yield {"type": "quote", "blocks": self.blocks(node.children)}
        elif kind == "alert":
            yield {"type": "admonition", "kind": node.meta["kind"].lower(), "title": "",
                   "blocks": self.blocks(node[1:])}
        elif kind == "container_shirone":
            yield from container(node.info, self.blocks(node.children))
        elif kind in ("bullet_list", "ordered_list"):
            items = []
            for item in node.children:
                entry = {"blocks": self.blocks(item.children)}
                if "checked" in item.meta:
                    entry["checked"] = item.meta["checked"]
                items.append(entry)
            yield {"type": "list", "items": items, "ordered": kind == "ordered_list",
                   "start": int(node.attrs.get("start", 1))}
        elif kind == "table":
            yield {"type": "table",
                   "align": [cell.attrs.get("style", "left").removeprefix("text-align:")
                             for cell in node[0][0].children],
                   "rows": [[self.spans(cell[0]) for cell in row.children]
                            for section in node.children for row in section.children]}
        elif kind == "footnote_block":
            yield {"type": "rule"}
            for note in node.children:
                index = note.meta["id"] + 1
                body = self.blocks(note.children)
                if not body or body[0]["type"] != "paragraph":
                    body.insert(0, {"type": "paragraph", "spans": []})
                body[0]["id"] = f"fn-{index}"
                body[0]["spans"].insert(0, {"text": f"[{index}] ", "bold": True})
                if body[-1]["type"] != "paragraph":
                    body.append({"type": "paragraph", "spans": []})
                count = self.footnotes[note.meta["id"]].get("count", 1)
                for ref in range(1, count + 1):
                    body[-1]["spans"].append({"text": "  ↩" + (str(ref) if count > 1 else ""),
                                              "href": f"#fnref-{index}-{ref}", "tooltip": f"返回引用 {ref}"})
                yield from body
        elif kind == "html_block":
            if self.snippets and (text := snippet(node.content, self.snippets)):
                # 片段不再递归包含文件，但标题仍需与当前文章共享锚点。
                child = Article(self.image, None, self.directory)
                child.headings = self.headings
                yield from child.parse(text)["blocks"]
            else:
                yield from self.html_images(node.content)
