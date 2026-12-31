"""Shirone 15242f7 的作者扩展与 Qt 正文协议。详见 docs/markdown.md。"""
from dataclasses import dataclass

SCHEMA_VERSION = 1


@dataclass(frozen=True)
class Extension:
    position: str
    output: str
    fallback: str
    attributes: tuple[str, ...] = ()


def _video(*attributes):
    return Extension("独行", "video", "安全链接或原文", (*attributes, "title", "preload"))


EXTENSIONS = {
    "abbreviation": Extension("定义行和正文", "abbr", "普通文本"),
    "acfun": _video("acid"),
    "admonition": Extension("容器或引用", "admonition", "标题和正文", ("title",)),
    "artplayer": _video("src"),
    "audio-reader": Extension("行内", "audio", "原文或静态链接", ("src",)),
    "bilibili": _video("bvid", "p"),
    "code-tree": Extension("代码围栏组或目录引用", "code-tree", "普通代码或占位", ("title", "height", "entry", "icon", "dir")),
    "collapse-panels": Extension("单一无序列表", "collapse", "普通列表", ("accordion", "expand")),
    "content-annotation": Extension("行内及定义", "note", "普通文本"),
    "expressive-code": Extension("围栏", "code", "普通代码"),
    "fields": Extension("字段及字段组", "field", "普通正文", ("name",)),
    "file-tree": Extension("单一列表或围栏", "file-tree", "原列表或代码", ("title", "icon")),
    "github-card": Extension("独行", "github", "安全链接或文字", ("repo",)),
    "image-grid": Extension("仅含图片的容器", "grid", "有序图文", ("columns", "aspect", "fit")),
    "image-presentation": Extension("图片", "image", "替代文字"),
    "include": Extension("独行注释", "blocks", "占位"),
    "marker": Extension("行内", "mark", "原文"),
    "math": Extension("行内或整段", "formula", "LaTeX"),
    "mermaid": Extension("围栏", "diagram", "源码"),
    "option-groups": Extension("至少两项且选项标识唯一", "tabs", "普通正文", ("sync",)),
    "spoiler": Extension("行内", "spoiler", "未闭合时保留原文"),
    "steps": Extension("单一有序列表", "list", "标题和列表", ("title", "start")),
    "youtube": _video("id"),
}

ADMONITIONS = frozenset(("note", "info", "tip", "important", "warning", "caution", "details"))
CONTAINERS = {
    **dict.fromkeys(ADMONITIONS, "admonition"),
    "steps": "steps", "tabs": "option-groups", "grid": "image-grid", "collapse": "collapse-panels",
    "file-tree": "file-tree", "code-tree": "code-tree", "field-group": "fields", "field": "fields",
}
VIDEO_DIRECTIVES = {key: key for key, spec in EXTENSIONS.items() if spec.output == "video"}
DIRECTIVES = {"github": "github-card", "audio-reader": "audio-reader", "code-tree": "code-tree",
              **VIDEO_DIRECTIVES}

# 此处校验发布格式，不把解析器的临时字段或未完成排版的节点交给客户端。
_REQUIRED = {
    "paragraph": {"spans": list}, "heading": {"level": int, "id": str, "spans": list},
    "rule": {}, "anchor": {"id": str}, "quote": {"blocks": list}, "list": {"items": list},
    "table": {"rows": list, "align": list}, "code": {"lines": list},
    "equation": {"mask": str, "text": str}, "diagram": {"url": str, "fallback": dict},
    "grid": {"images": list}, "image": {"url": str}, "video": {"href": str, "provider": str, "src": str},
    "tabs": {"items": list}, "collapse": {"items": list}, "admonition": {"blocks": list, "kind": str},
    "github": {"repo": str}, "mdx": {"root": dict}, "field-group": {"blocks": list},
    "field": {"blocks": list}, "file-tree": {"items": list}, "code-tree": {"items": list, "files": list},
}


def validate_article(article):
    """发布前最后一道检查。结构损坏属于生成器错误，不能以空白正文替代。"""
    def check(value, block=False):
        if isinstance(value, list):
            if block and not all(isinstance(child, dict) for child in value):
                raise ValueError("文章块列表应由对象组成")
            for child in value:
                check(child, block)
        elif isinstance(value, dict):
            if block or "type" in value:
                kind = value.get("type")
                if (not isinstance(kind, str) or kind not in _REQUIRED
                        or any(type(value.get(k)) is not t for k, t in _REQUIRED[kind].items())):
                    raise ValueError(f"文章块不符合第 {SCHEMA_VERSION} 版协议，类型为 {kind}")
            if "formula" in value or "mermaid" in value:
                raise ValueError("发布正文中存在未转换的公式或图表")
            for key, child in value.items():
                check(child, key in ("blocks", "files", "fallback", "images"))
        elif block:
            raise ValueError("文章块缺少对象结构")

    if article.get("schemaVersion", SCHEMA_VERSION) != SCHEMA_VERSION or not isinstance(article.get("blocks"), list):
        raise ValueError("未支持的文章格式或正文结构")
    check(article)
