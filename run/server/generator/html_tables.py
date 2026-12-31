"""HTML 表格的形状检查与 v1 单元格转换。保留块树到确认所有单元格都可平铺为止。"""
from dataclasses import dataclass
from itertools import chain
import re


# 与 Qt 解码入口一致。先限制矩形总面积，再分配合并格的空位。
MAX_COLUMNS = 128
MAX_ROWS = 2048
MAX_CELLS = 16384
MAX_LIST_DEPTH = 8


@dataclass
class _Cell:
    node: object
    across: int
    down: int
    align: str
    blocks: list


class _UnsupportedTable(Exception):
    """只切换输出形式，不重复解析原稿或登记资源。"""


def _elements(children, allowed):
    for child in children:
        if isinstance(child, str) and not child.strip():
            continue
        if getattr(child, "tag", None) not in allowed:
            raise _UnsupportedTable
        yield child


def _groups(children):
    """直接的 tr 自成行组，rowspan=0 不跨过行组。"""
    caption, groups = None, []
    for element in _elements(children, {"caption", "thead", "tbody", "tfoot", "tr"}):
        if element.tag == "caption":
            if caption or groups:
                raise _UnsupportedTable
            caption = element
        elif element.tag == "tr":
            if not groups or groups[-1][0] is not None:
                groups.append((None, []))  # None 表示没有显式行组
            groups[-1][1].append(element)
        else:
            rows = list(_elements(element.children, {"tr"}))
            if not rows:
                raise _UnsupportedTable
            groups.append((element, rows))
    return caption, groups


def _span(value, zero=False):
    if value is None:
        return 1
    if not re.fullmatch(r"\d{1,5}", value) or (not zero and not int(value)):
        raise _UnsupportedTable
    return int(value)


def _grid(groups):
    height = sum(len(group) for _, group in groups)
    if not 1 <= height <= MAX_ROWS:
        raise _UnsupportedTable
    limit = min(MAX_COLUMNS, MAX_CELLS // height)
    rows, width = [], 0
    for section, group in groups:
        occupied = [0] * limit
        for index, tr in enumerate(group):
            col, row = 0, []
            for td in _elements(tr.children, {"td", "th"}):
                while col < limit and occupied[col] > index:
                    col += 1
                across = _span(td.attrs.get("colspan"))
                down = _span(td.attrs.get("rowspan"), zero=True) or len(group) - index
                down = min(down, len(group) - index)
                end = col + across
                if end > limit or any(n > index for n in occupied[col:end]):
                    raise _UnsupportedTable
                # 行组和行锚点只附在首格。两种输出共用同一份原始块。
                owners = (td,) if row else (section if not index else None, tr, td)
                anchors = [{"type": "anchor", "id": e.attrs["id"]} for e in owners if e and e.attrs.get("id")]
                align = td.attrs.get("align") or tr.attrs.get("align") or ""
                row.extend([None] * (col - len(row)))
                row.append(_Cell(td, across, down, align, anchors))
                occupied[col:end] = [index + down] * across
                col = end
            if not row:
                raise _UnsupportedTable
            rows.append(row)
            width = max(width, col)
    return rows, width


def _cell_lines(blocks, article, line, depth=0):
    layout = {"listDepth": depth} if depth else {}
    for block in blocks:
        kind = block["type"]
        if kind == "anchor":
            yield [{"text": "", "id": block["id"]}], None
        elif kind == "code":
            yield [{"text": block["code"].removesuffix("\n"), "pre": True}], layout
        elif kind == "list" and depth < MAX_LIST_DEPTH:
            for number, item in enumerate(block["items"], block["start"]):
                if "checked" in item or block.get("steps") or block.get("annotations"):
                    raise _UnsupportedTable
                marker = {"number": number} if block["ordered"] else {"bullet": True}
                for row, child in _cell_lines(item["blocks"], article, line, depth + 1):
                    if marker and child and child["listDepth"] == depth + 1:
                        child = {**child, **marker}
                        marker = None
                    yield row, child
        elif kind == "paragraph":
            yield block["spans"], layout
        elif kind in ("image", "video"):
            yield [block], layout
        elif kind == "table":
            article.warn("MD_HTML_TABLE_NESTED", "单元格中的内表已按行列顺序转为文字。", line)
            for row in block["rows"]:
                for cell in row:
                    if cell:
                        yield cell if isinstance(cell, list) else cell["spans"], layout
        else:
            # 折叠正文、选项卡等必须保留交互和摘要可见性，不能只提取标题。
            raise _UnsupportedTable


def _serialize(cell, article):
    spans, anchors = [], []
    for row, layout in _cell_lines(cell.blocks, article, cell.node.line):
        if layout is None:
            anchors.extend(row)
            continue
        if not row:
            continue
        if spans:
            spans.append({"text": "\n", "blockBreak": True})
        if any(span.get("audio") or span.get("type") == "video" for span in row):
            article.warn("MD_HTML_TABLE_MEDIA", "单元格中的音视频已转换为静态链接。", cell.node.line)
        content = article.text_spans(article.report.copy_span(span) for span in row)
        for span in content:
            span.pop("audio", None)
        content[0].update(layout)
        spans.extend(anchors)
        anchors.clear()
        spans.extend(content)
    return {"spans": spans + anchors, "header": cell.node.tag == "th", "align": cell.align,
            "rowspan": cell.down, "colspan": cell.across}


def table_blocks(html, node):
    article = html.article
    try:
        caption, groups = _groups(node.children)
        rows, width = _grid(groups)
    except _UnsupportedTable:
        article.warn("MD_HTML_TABLE", "表格结构或合并范围不符合限制，已按原顺序保留普通内容。", node.line)
        yield from html.blocks(node.children)
        return

    if caption:
        yield from html.block(caption)
    for cell in chain.from_iterable(rows):
        if cell:
            cell.blocks.extend(html.blocks(cell.node.children))
    try:
        data = [[_serialize(cell, article) if cell else None for cell in row] + [None] * (width - len(row))
                for row in rows]
    except _UnsupportedTable:
        article.warn("MD_HTML_TABLE_FLOW", "单元格含无法平铺的内容，已按行保留各列原有正文和交互。", node.line)
        items = [{"blocks": [block for cell in row if cell for block in cell.blocks]} for row in rows]
        yield {"type": "list", "ordered": True, "start": 1, "items": items}
    else:
        yield {"type": "table", "align": ["left"] * width, "rows": data}
