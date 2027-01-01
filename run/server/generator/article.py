"""将 Markdown 转为与 UI 无关的块树，字体、布局与配色留给客户端。"""
from __future__ import annotations

import re
from contextlib import contextmanager
from urllib.parse import unquote, urlsplit

from markdown_it.tree import SyntaxTreeNode

from .article_links import article_url, link_style, valid_image_url
from .html_content import HtmlContent
from .mdx import Mdx
from .code_blocks import code_block
from .diagnostics import Report, Source
from .html_tables import MAX_CELLS, MAX_COLUMNS, MAX_ROWS
from .trees import code_tree, terminal_tree
from .includes import expand_includes
from .markdown_extensions import container, make_parser

_PARSER = make_parser()
_CONTENT_ERRORS = (ValueError, TypeError, LookupError, AttributeError, RecursionError, ArithmeticError, AssertionError)
_INLINES = {"strong": "bold", "em": "italic", "s": "strike"}
_WIDTH = re.compile(r"(?<!\S)w-(\d{1,3})%(?!\S)")


class Article:
    def __init__(self, image, snippets, directory="", *, tree_root=None,
                 report=None, path="正文", first_line=1):
        self.directory = directory
        self.tree_root = tree_root
        self.image = image
        self.snippets = snippets
        self.headings = set()
        self.spoiler = 0
        self.report = report or Report()
        self.diagnostics = self.report.entries
        self.origin = Source(path, first_line)
        self.location = self.origin
        self.lines = []

    def locate(self, line):
        if 1 <= line <= len(self.lines):
            return self.lines[line - 1]
        return Source(self.origin.path, self.origin.line + line - 1, self.origin.chain)

    @contextmanager
    def at(self, node):
        previous = self.location
        if node.map:
            self.location = self.locate(node.map[0] + 1)
        try:
            yield
        finally:
            self.location = previous

    def warn(self, code, message, line=None):
        self.report.warn(self.locate(line) if line else self.location, code, message)

    def parse(self, body, *, mdx=False):
        self.lines.clear()
        self.headings.clear()
        self.spoiler = 0
        try:
            return self._parse(body, mdx)
        except _CONTENT_ERRORS as error:
            # 只隔离正文解析。配置、发布资格、资源写入等错误仍由构建流程处理。
            return {"blocks": [self.failure(error)]}

    def failure(self, error):
        self.warn("MD_INTERNAL", f"正文解析异常（{type(error).__name__}），已显示占位。请检查原文及解析器。")
        return {"type": "paragraph", "spans": [{"text": "〔此处内容暂时无法显示〕"}]}

    def _parse(self, body, mdx):
        if "@include:" in body:
            body = expand_includes(body, self.snippets, self.directory, origin=self.origin,
                                   locations=self.lines, report=self.report)
        # 子文章（如富文本注解）复用外层声明，不再剥离正文里的示例代码。
        if mdx is True:
            mdx = Mdx(body, self.directory, warn=self.warn)
            body = mdx.body
        self.source = body
        self.mdx = mdx
        env = {"mdx": mdx, "warn": self.warn}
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

    def annotation(self, key):
        # 注解与正文共用块格式，单独的解析环境避免定义引用自身。
        items = [Article(self.image, None, self.directory, tree_root=self.tree_root, report=self.report,
                         path=self.location.path, first_line=self.location.line).parse(text, mdx=self.mdx)
                 for text in self.notes[key]]
        blocks = items[0]["blocks"] if len(items) == 1 else [
            {"type": "list", "annotations": True, "ordered": True, "items": items}
        ]
        if not blocks:
            self.warn("MD_NOTE_EMPTY", "注解没有可显示的内容，已保留占位。")
            blocks = [{"type": "paragraph", "spans": [{"text": "〔此处内容暂时无法显示〕"}]}]
        return {"label": key[2:-1], "blocks": blocks}

    def heading_id(self, spans, preferred=None):
        text = "".join(s.get("text", "") for s in spans)
        base = preferred or re.sub(r"[^\w -]", "", text.lower()).replace(" ", "-") or "section"
        slug = base
        index = 0
        while slug in self.headings:
            index += 1
            slug = f"{base}-{index}"
        self.headings.add(slug)
        if not spans:
            self.warn("MD_HEADING_EMPTY", "标题为空，已保留章节锚点。")
        return slug

    def video(self, block, line=None):
        if block.get("provider") != "artplayer":
            return block
        location = self.locate(line) if line else self.location
        if poster := block.pop("poster", None):
            url = ""
            if valid_image_url(poster):
                # 不能把视频本身交给图片加载器，否则阅读时就会下载整段视频。
                source, preview = urlsplit(block["src"]), urlsplit(poster)
                same = source.netloc == preview.netloc and (
                    unquote(source.path).lstrip("/") == unquote(preview.path).lstrip("/"))
                try:
                    if not same:
                        url = self.image(poster).get("url") if self.image else poster
                except (OSError, ValueError, KeyError):
                    pass
            if valid_image_url(url):
                block["poster"] = url
            else:
                self.report.warn(location, "MD_VIDEO_POSTER", "指定的视频封面不存在或地址无效，已忽略。")
        return self.report.track(block, location)

    def picture(self, attrs, alt):
        width = attrs.get("width") or ""
        percent = int(width[:-1]) if re.fullmatch(r"(?:[1-9]\d?|100)%", width) else 0
        enhance = "data-no-enhance" not in attrs
        for match in _WIDTH.finditer(alt) if enhance else ():
            if 1 <= int(match[1]) <= 100:
                percent = int(match[1])
                alt = " ".join((alt[:match.start()] + alt[match.end():]).split())
                break
        try:
            src = attrs.get("src")
            if not article_url(src, image=True):
                raise ValueError("无效的图片地址")
            resource = self.image(src) if self.image else {"url": src}
        except (OSError, ValueError, KeyError):
            resource = {"url": ""}
        if not valid_image_url(resource.get("url")):
            self.warn("MD_IMAGE", "图片不存在或地址无效，已改用替代文字。请检查图片路径。")
            return {"text": alt or attrs.get("title") or "〔图片不可用〕"}
        image = {"type": "image", **resource, "alt": alt,
                 "title": attrs.get("title") or "", "percent": percent}
        if not enhance and image["title"]:
            image["tooltip"], image["title"] = image["title"], ""
        for dimension in ("width", "height"):
            value = attrs.get(dimension) or ""
            if re.fullmatch(r"[1-9]\d{0,4}", value):
                if int(value) <= 32768:
                    image["display_" + dimension] = int(value)
                else:
                    self.warn("MD_IMAGE_SIZE", "指定的图片尺寸过大，已使用默认尺寸。")
        return image

    def inline(self, nodes, **style):
        if any(node.type == "html_inline" for node in nodes):
            yield from HtmlContent(self).mixed(nodes, style)
            return
        for node in nodes:
            kind = node.type
            if kind in _INLINES:
                yield from self.inline(node.children, **{**style, _INLINES[kind]: True})
            elif kind == "highlight":
                group = {**style, **node.meta}
                if node.meta.get("spoiler"):
                    self.spoiler += 1
                    group["spoilerId"] = style.get("spoilerId", self.spoiler)
                yield from self.inline(node.children, **group)
            elif kind == "link":
                link = link_style(node.attrs, self.directory)
                if not link:
                    self.warn("MD_LINK", "链接地址不可用，已保留链接文字。")
                yield from self.inline(node.children, **{**style, **link})
            elif kind == "image":
                leaves = (child for child in node.walk(include_self=False) if not child.children)
                alt = HtmlContent(self).plain_text(leaves)
                yield {**style, **self.picture(node.attrs, alt)}
            elif kind == "directive":
                if node.info:
                    self.warn(node.info, "指令未登记或参数无效，已显示静态内容。请检查名称、地址和必填项。")
                yield {**style, **node.meta}
            elif kind == "footnote_ref":
                index = node.meta["id"] + 1
                ref = node.meta.get("subId", 0) + 1
                yield {**style, "text": f"[{index}]", "href": f"#fn-{index}", "id": f"fnref-{index}-{ref}"}
            elif kind in ("math_inline", "math_inline_double"):
                yield self.report.track({**style, "text": node.content, "formula": True}, self.location)
            elif kind == "code_inline":
                yield {**style, "text": node.content, "code": True}
            elif kind in ("softbreak", "hardbreak"):
                yield {**style, "break": True, "text": " " if kind == "softbreak" else "\n"}
            elif node.content:
                text = self.mdx.text(node.content) if self.mdx and not style.get("code") else node.content
                if not self.note_pattern or "href" in style or style.get("code"):
                    yield {**style, "text": text}
                    continue
                for part in self.note_pattern.split(text):
                    if part in self.notes and part.startswith("[+"):
                        yield {**style, "text": "+", "note": self.annotation(part)}
                    elif part in self.notes:
                        yield {**style, "text": part, "tooltip": self.notes[part], "abbr": True}
                    elif part:
                        yield {**style, "text": part}

    def title_spans(self, source):
        root = SyntaxTreeNode(_PARSER.parseInline(source, {"mdx": self.mdx}))
        return self.spans(root[0])

    def spans(self, inline):
        return self.text_spans(self.inline(inline.children))

    @staticmethod
    def text_spans(items):
        spans = []
        for item in items:
            item.pop("break", None)
            if item.get("type") == "video":
                item = {"text": item.get("alt") or item["title"], **link_style(item)}
            spans.append(item)
        return spans

    @staticmethod
    def paragraph_items(items):
        # 软换行合并为空格之前，先识别独行图片。同一行的多张图片仍按行内对象排版。
        spans, line = [], []
        separator = None

        def flush_line():
            images = [s for s in line if s.get("type") == "image"]
            text = any(s.get("text", "").strip() or s.get("spoiler") for s in line)
            if text or len(images) > 1:
                if spans and separator:
                    spans.append(separator)
                spans.extend(line)
                return
            if spans:
                yield {"type": "paragraph", "spans": spans.copy()}
                spans.clear()
            for span in line:
                if span.get("type") == "image":
                    yield span
                elif span.get("id"):
                    yield {"type": "anchor", "id": span["id"]}

        for item in items:
            if item.pop("break", False):
                yield from flush_line()
                line.clear()
                separator = item
            elif item.get("type") == "video":
                yield from flush_line()
                line.clear()
                if spans:
                    yield {"type": "paragraph", "spans": spans}
                    spans = []
                yield item
                separator = None
            else:
                line.append(item)
        yield from flush_line()
        if spans:
            yield {"type": "paragraph", "spans": spans}

    def blocks(self, nodes):
        if any(node.type == "html_block" for node in nodes):
            return list(HtmlContent(self).parse(nodes))
        return [block for node in nodes for block in self.block(node)]

    def code_tree(self, attrs, blocks):
        try:
            result = code_tree(attrs, blocks, self.tree_root)
            if result and result is not blocks:
                if not blocks:
                    for file in result[0]["files"]:
                        self.report.track(file, self.location)
                return result
            if blocks:
                self.warn("MD_TREE_MIXED", "代码树含非代码内容，已按原顺序显示普通正文。")
                return blocks
            reason, message = "EMPTY", "代码树没有可展示的文件"
        except (OSError, RuntimeError):
            reason, message = "MISSING", "代码树目录不存在或不可读"
        except ValueError:
            reason, message = "DENIED", "代码树路径不允许公开"
        except OverflowError:
            reason, message = "LIMIT", "代码树超过文件数量或总大小上限"
        self.warn("MD_TREE_" + reason, message + "，已显示占位提示。请检查目录和引用范围。")
        return [{"type": "paragraph", "spans": [{"text": "〔代码目录不可用〕"}]}]

    def block(self, node):
        with self.at(node):
            try:
                yield from self._block(node)
            except _CONTENT_ERRORS as error:
                yield self.failure(error)

    def _block(self, node):
        kind = node.type
        if kind == "paragraph":
            yield from self.paragraph_items(self.inline(node[0].children))
        elif kind == "embed":
            if node.meta["type"] == "code-tree":
                yield from self.code_tree(node.meta["attrs"], [])
            elif node.meta["type"] == "video":
                yield self.video(node.meta)
            else:
                yield node.meta
        elif kind == "heading":
            spans = self.spans(node[0])
            slug = self.heading_id(spans)
            yield ({"type": "heading", "level": int(node.tag[1]), "id": slug, "spans": spans}
                   if spans else {"type": "anchor", "id": slug})
        elif kind == "hr":
            yield {"type": "rule"}
        elif kind in ("fence", "code_block"):
            if (fields := node.info.split(maxsplit=1)) and fields[0].casefold() == "mermaid":
                yield self.report.track({"type": "diagram", "mermaid": node.content}, self.location)
            else:
                block = self.report.track(code_block(node.info, node.content), self.location)
                yield terminal_tree(block) if block["language"] == "file-tree" else block
        elif kind == "math_block":
            yield self.report.track({"type": "equation", "text": node.content.strip(), "formula": True}, self.location)
        elif kind == "blockquote":
            yield {"type": "quote", "blocks": self.blocks(node.children)}
        elif kind == "alert":
            yield {"type": "admonition", "kind": node.meta["kind"].lower(), "title": "",
                   "blocks": self.blocks(node[1:])}
        elif kind == "container_shirone":
            yield from container(node, self)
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
            width = len(node[0][0].children)
            height = sum(len(section.children) for section in node.children)
            if width > MAX_COLUMNS or height > MAX_ROWS or width * height > MAX_CELLS:
                self.warn("MD_TABLE_LIMIT", "表格超出阅读器限制，已按行显示文字。请拆分表格。")
                for section in node.children:
                    for row in section.children:
                        spans = []
                        for i, cell in enumerate(row.children):
                            if i:
                                spans.append({"text": " | "})
                            spans.extend(self.spans(cell[0]))
                        if spans:
                            yield {"type": "paragraph", "spans": spans}
                return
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
        elif kind != "footnote_anchor":  # 脚注回链由上面的脚注组统一创建
            self.warn("MD_BLOCK_UNKNOWN", "未登记的正文块已改为普通内容，请检查语法。")
            children = self.blocks(node.children) if node.children else []
            yield from children or [{"type": "paragraph", "spans": [{"text": "〔此处内容暂时无法显示〕"}]}]
