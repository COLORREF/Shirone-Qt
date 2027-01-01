"""发布前检查正文协议。解析器和可选排版器负责处理可恢复的作者输入。"""
from base64 import b64decode
from struct import unpack_from

from .article_links import article_url, valid_image_url
from .directives import html_video, repository_name
from .extensions import ADMONITIONS
from .html_tables import MAX_CELLS, MAX_COLUMNS, MAX_LIST_DEPTH, MAX_ROWS
from .mdx_props import ATOMS, LAYOUT_TOKENS, normalized

SCHEMA_VERSION = 1


def _require(valid, path, message):
    if not valid:
        raise ValueError(f"正文协议 v{SCHEMA_VERSION} {path} {message}")


def _object(value, path):
    _require(isinstance(value, dict), path, "应为对象")
    _require("formula" not in value and "mermaid" not in value, path, "仍是未完成排版的节点")
    return value


def _records(values, path, *, nonempty=False):
    _require(isinstance(values, list) and (values or not nonempty), path, "数组缺失、为空或类型无效")
    for i, item in enumerate(values):
        here = f"{path}[{i}]"
        yield _object(item, here), here


def _integer(value, path, lo, hi):
    _require(type(value) is int and lo <= value <= hi, path, f"应为 {lo} 到 {hi} 的整数")


def valid_mask(value):
    """检查 PNG 头和像素上限，实际解码仍由阅读器完成。"""
    if not isinstance(value, str):
        return False
    try:
        png = b64decode(value, validate=True)
    except ValueError:
        return False
    if len(png) < 57 or not png.startswith(b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR") or png[-8:-4] != b"IEND":
        return False
    width, height = unpack_from(">II", png, 16)
    return 0 < width * height <= 4 * 1024 * 1024


def _code(block, path):
    _require(block.get("type") == "code", f"{path}.type", "应为代码块")
    _integer(block.get("start", 1), f"{path}.start", 0, 1_000_000_000)
    lines, ranges = block.get("lines"), block.get("collapse", [])
    for line, here in _records(lines, f"{path}.lines", nonempty=True):
        for span, part in _records(line.get("spans"), f"{here}.spans"):
            _require(isinstance(span.get("text"), str), f"{part}.text", "应为代码文字")
    _require(isinstance(ranges, list), f"{path}.collapse", "应为数组")
    for i, pair in enumerate(ranges):
        here = f"{path}.collapse[{i}]"
        _require(isinstance(pair, list) and len(pair) == 2, here, "应为起止行号")
        _integer(pair[0], f"{here}[0]", 1, len(lines))
        _integer(pair[1], f"{here}[1]", pair[0], len(lines))


def valid_code(block):
    """供高亮器在单个结果错误时改用普通代码。"""
    try:
        _code(_object(block, "$"), "$")
    except ValueError:
        return False
    return True


def _label(value, path):
    _require(isinstance(value, str) and value, path, "应为非空文字")


def _extent(value, path, limit):
    _require(type(value) in (int, float) and 0 < value <= limit, path, f"尺寸应大于零且不超过 {limit}")


def _link(node, path):
    href, audio = node.get("href"), node.get("audio", False)
    _require(isinstance(audio, bool), f"{path}.audio", "应为布尔值")
    if audio or "href" in node:
        _require(isinstance(href, str) and article_url(href, media=audio), f"{path}.href", "链接或音频地址无效")


def _image(node, path):
    _require(node.get("type", "image") == "image", f"{path}.type", "应为图片")
    for key in ("columns", "aspect", "note"):
        _require(key not in node, f"{path}.{key}", "图片不支持此字段")
    _require(valid_image_url(node.get("url")), f"{path}.url", "图片地址无效")
    if "darkUrl" in node:
        _require(valid_image_url(node["darkUrl"]), f"{path}.darkUrl", "深色图片地址无效")
    _link(node, path)
    for key in ("width", "height", "display_width", "display_height", "percent"):
        if key in node:
            _integer(node[key], f"{path}.{key}", 0, 100 if key == "percent" else 32768)


def _masks(node, path):
    _require(valid_mask(node.get("mask")), f"{path}.mask", "公式蒙版无效")
    if "whiteInk" in node:
        _require(valid_mask(node["whiteInk"]), f"{path}.whiteInk", "公式蒙版无效")


def _spans(values, path, *, nonempty=False):
    for span, here in _records(values, path, nonempty=nonempty):
        if span.get("type") == "image":
            _image(span, here)
            continue
        _require("type" not in span or span["type"] == "equation", f"{here}.type", "行内类型无效")
        _link(span, here)
        if "note" in span:
            note = _object(span["note"], f"{here}.note")
            _blocks(note.get("blocks"), f"{here}.note.blocks", nonempty=True)
        if "note" not in span or "text" in span:
            _require(isinstance(span.get("text"), str), f"{here}.text", "应为文字")
        if "mask" in span or "whiteInk" in span or "type" in span:
            _masks(span, here)
        if "listDepth" in span:
            _integer(span["listDepth"], f"{here}.listDepth", 0, MAX_LIST_DEPTH)


def _table(block, path):
    rows, align = block.get("rows"), block.get("align")
    allowed = ("left", "right", "center")
    _require(isinstance(align, list) and align and all(a in allowed for a in align), f"{path}.align", "列对齐无效")
    width = len(align)
    _require(isinstance(rows, list) and 1 <= len(rows) <= MAX_ROWS and width <= MAX_COLUMNS
             and width * len(rows) <= MAX_CELLS, f"{path}.rows", "表格尺寸无效")
    # 合并格和不足列的行都用 null 补齐。真实单元格不能覆盖前面已经占据的位置。
    occupied = [0] * width
    for r, row in enumerate(rows):
        line = f"{path}.rows[{r}]"
        _require(isinstance(row, list) and len(row) == width, line, "列数不匹配")
        for c, cell in enumerate(row):
            if cell is None:
                continue
            here = f"{line}[{c}]"
            down = across = 1
            if isinstance(cell, dict):
                _object(cell, here)
                down, across = cell.get("rowspan", 1), cell.get("colspan", 1)
                _integer(down, f"{here}.rowspan", 1, len(rows) - r)
                _integer(across, f"{here}.colspan", 1, width - c)
                _require(cell.get("align", "") in ("", *allowed), f"{here}.align", "对齐方式无效")
                _spans(cell.get("spans"), f"{here}.spans")
            else:
                _spans(cell, here)
            _require(all(end <= r for end in occupied[c:c + across]), here, "合并范围重叠")
            occupied[c:c + across] = [r + down] * across


def _tree(block, path):
    files = block.get("files", [])
    for file, here in _records(files, f"{path}.files", nonempty=block["type"] == "code-tree"):
        _require(block["type"] == "code-tree", here, "文件树不应携带代码")
        _code(file, here)
    if "selected" in block:
        _integer(block["selected"], f"{path}.selected", 0, len(files) - 1)
    if "height" in block:
        _extent(block["height"], f"{path}.height", 10000)

    def visit(items, key, root=False):
        for item, here in _records(items, key, nonempty=root):
            _label(item.get("name"), f"{here}.name")
            if "items" in item:
                _require("file" not in item, f"{here}.file", "目录不能同时指向文件")
                visit(item["items"], f"{here}.items")
            elif files or "file" in item:
                _integer(item.get("file"), f"{here}.file", 0, len(files) - 1)

    visit(block.get("items"), f"{path}.items", True)


_PROPS = dict(ATOMS.values())


def _atom(node, path):
    kind = node.get("kind")
    layout = kind in ("div", "span", "p")
    _require(isinstance(kind, str) and (layout or kind in _PROPS), f"{path}.kind", "未知组件")
    classes = node.get("class", "")
    _require(isinstance(classes, str) and LAYOUT_TOKENS.issuperset(classes.split()), f"{path}.class", "布局令牌无效")
    text = node.get("text", "")
    _require(isinstance(text, str), f"{path}.text", "应为文字")
    props = _object(node.get("props", {}), f"{path}.props")
    for key, value in props.items():
        _require(key in _PROPS.get(kind, ()) and normalized(kind, key, value, "") == {key: value},
                 f"{path}.props.{key}", "组件属性无效")
    for child, here in _records(node.get("children", []), f"{path}.children", nonempty=kind == "Card" and not text.strip()):
        _require(layout or kind == "Card", here, "叶控件不能包含子组件")
        _atom(child, here)
    if kind == "Button":
        _require(text.strip() or props.get("label", "").strip(), path, "按钮缺少标签")
    elif kind in ("Chips", "SegmentedButton"):
        key = "items" if kind == "Chips" else "options"
        _require(1 <= len(props.get(key, [])) <= 256, f"{path}.props.{key}", "选项数量无效")
    elif kind == "Slider":
        _require(props.get("min", 0) < props.get("max", 100), f"{path}.props", "滑块范围无效")


def _items(block, path):
    kind = block["type"]
    _integer(block.get("start", 1), f"{path}.start", 0, 1_000_000_000)
    values = set()
    for item, here in _records(block.get("items"), f"{path}.items", nonempty=True):
        _require("type" not in item or kind == "collapse" and item["type"] == "admonition",
                 f"{here}.type", "列表项不能作为独立块")
        _require("level" not in item, f"{here}.level", "列表项不能指定标题级别")
        if "spans" in item:
            _spans(item["spans"], f"{here}.spans")
        if kind != "list":
            title = item.get("title")
            _require(isinstance(title, str) and title.strip(), f"{here}.title", "缺少可读标题")
        if kind == "tabs":
            value = item.get("value", item["title"])
            _label(value, f"{here}.value")
            _require(value not in values, f"{here}.value", "选项标识重复")
            values.add(value)
        _blocks(item.get("blocks"), f"{here}.blocks", nonempty=kind != "list")
    if kind == "tabs":
        _require(len(values) >= 2, f"{path}.items", "选项卡至少需要两项")


def _media(block, path):
    if block["type"] == "github":
        _require(isinstance(block.get("repo"), str) and repository_name(block), f"{path}.repo", "仓库名无效")
        return
    if "logo_url" in block:
        _require(valid_image_url(block["logo_url"]), f"{path}.logo_url", "图标地址无效")
    tag = "video" if block.get("provider") == "artplayer" else "iframe"
    if "poster" in block:
        _require(tag == "video" and valid_image_url(block["poster"]), f"{path}.poster", "原生视频封面地址无效")
    if "duration_seconds" in block:
        _require(tag == "video", f"{path}.duration_seconds", "只有直链视频可以标注时长")
        _integer(block["duration_seconds"], f"{path}.duration_seconds", 1, 2_147_483_647)
    src = block.get("src")
    expected = isinstance(src, str) and html_video(tag, src, {})
    for key in ("src", "provider", "href"):
        _require(expected and block.get(key) == expected[key], f"{path}.{key}", "视频平台与地址不匹配")


def _blocks(values, path, *, nonempty=False):
    for block, here in _records(values, path, nonempty=nonempty):
        kind = block.get("type")
        text = kind in ("paragraph", "heading")
        nested = kind in ("quote", "admonition", "field", "field-group")
        _require("level" not in block or kind == "heading", f"{here}.level", "只有标题能指定级别")
        _require("spans" not in block or text or kind == "admonition", f"{here}.spans", "此块不接受行内内容")
        _require("blocks" not in block or nested, f"{here}.blocks", "此块不接受嵌套正文")
        if kind in ("heading", "anchor"):
            _label(block.get("id"), f"{here}.id")
        if kind == "heading":
            _integer(block.get("level"), f"{here}.level", 1, 6)
        if kind == "admonition":
            name = block.get("kind")
            _require(isinstance(name, str) and name in ADMONITIONS, f"{here}.kind", "提示类型无效")
        if text or kind == "admonition" and "spans" in block:
            _spans(block.get("spans"), f"{here}.spans", nonempty=text)
        if nested:
            _blocks(block.get("blocks"), f"{here}.blocks")
        elif kind in ("list", "tabs", "collapse"):
            _items(block, here)
        elif kind == "grid":
            _integer(block.get("columns"), f"{here}.columns", 1, 6)
            aspect = block.get("aspect", 1.6)
            _require(type(aspect) in (int, float) and .01 <= aspect <= 100, f"{here}.aspect", "图组比例无效")
            _require(block.get("fit", "cover") in ("contain", "cover"), f"{here}.fit", "裁剪方式无效")
            for image, key in _records(block.get("images"), f"{here}.images", nonempty=True):
                _image(image, key)
        elif kind == "image":
            _image(block, here)
        elif kind == "equation":
            _require(isinstance(block.get("text"), str), f"{here}.text", "缺少公式原文")
            _masks(block, here)
        elif kind == "diagram":
            _require(valid_image_url(block.get("url"), local=True), f"{here}.url", "图表地址无效")
            for key in ("width", "height"):
                _extent(block.get(key), f"{here}.{key}", 32768)
            _code(_object(block.get("fallback"), f"{here}.fallback"), f"{here}.fallback")
        elif kind == "code":
            _code(block, here)
        elif kind in ("file-tree", "code-tree"):
            _tree(block, here)
        elif kind == "table":
            _table(block, here)
        elif kind == "mdx":
            _atom(_object(block.get("root"), f"{here}.root"), f"{here}.root")
        elif kind in ("github", "video"):
            _media(block, here)
        else:
            _require(text or kind in ("anchor", "rule"), f"{here}.type", "未知正文块")


def validate_article(article):
    """发布前校验完整正文，错误路径指向生成产物，不回显原稿。"""
    _object(article, "$")
    version = article.get("schemaVersion", SCHEMA_VERSION)
    _require(type(version) is int and version == SCHEMA_VERSION, "$.schemaVersion", "不支持的版本")
    if "cover" in article:
        _object(article["cover"], "$.cover")
        _image(article["cover"], "$.cover")
    _blocks(article.get("blocks"), "$.blocks")
