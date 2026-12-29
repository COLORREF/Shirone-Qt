"""把 Shirone 示例中的 JSX 转为原生组件数据。不加载模块，不执行作者脚本。"""
from ast import literal_eval
from html import unescape
from math import isfinite
import re

from tree_sitter import Language, Parser
import tree_sitter_typescript

from .article_links import link_style
from .markdown_text import strip_mdx_preamble

_LANGUAGE = Language(tree_sitter_typescript.language_tsx())
_ATOMS = {
    f"@components/atoms/{path}.svelte": (path.split("/")[-1], props.split())
    for path, props in {
        "action/Button": "variant label href disabled full",
        "action/Chips": "items value multiple values disabled",
        "display/Card": "variant",
        "display/AccentBar": "size",
        "display/Badge": "content",
        "display/Divider": "",
        "display/Skeleton": "variant width height radius",
        "feedback/LoadingIndicator": "progress label size contained",
        "feedback/ProgressIndicator": "progress label strokeCap gapSize showStop indeterminate",
        "input/TextField": "variant value label hideLabel placeholder disabled",
        "selection/Switch": "checked label disabled icons",
        "selection/Checkbox": "checked label disabled triState",
        "selection/SegmentedButton": "options value multiple checkedValues disabled",
        "selection/Slider": "min max step value label disabled",
    }.items()
}
_JSX = {"jsx_element", "jsx_self_closing_element"}
_LAYOUT = {"div", "span", "p"}
_START = re.compile(r"<([A-Za-z_$][\w$]*)(?=[\s/>])")
_UNKNOWN = object()
_PLACEHOLDER = "〔动态内容〕"


def _text(node):
    return node.text.decode() if node else ""


def _expression(parser, source):
    tree = parser.parse(source.encode()).root_node
    if not tree.has_error and tree.named_child_count == 1 and tree.named_child(0).type == "expression_statement":
        return tree.named_child(0).named_child(0)


def _value(node, scope):
    """仅允许可静态求值的字面量、常量属性和索引加法。"""
    if node is None or node.has_error:
        return _UNKNOWN
    kind = node.type
    if kind in ("jsx_expression", "parenthesized_expression"):
        return _value(node.named_child(0), scope) if node.named_child_count else _UNKNOWN
    if kind == "identifier":
        return scope.get(_text(node), _UNKNOWN)
    if kind in ("string", "number"):
        try:
            value = literal_eval(_text(node))
            return _UNKNOWN if isinstance(value, float) and not isfinite(value) else value
        except (ValueError, SyntaxError):
            return _UNKNOWN
    if kind in ("true", "false", "null"):
        return {"true": True, "false": False, "null": None}[kind]
    if kind == "array":
        values = [_value(child, scope) for child in node.named_children if child.type != "comment"]
        return values if _UNKNOWN not in values else _UNKNOWN
    if kind == "object":
        result = {}
        for pair in node.named_children:
            if pair.type == "comment":
                continue
            key = pair.child_by_field_name("key")
            value = _value(pair.child_by_field_name("value"), scope)
            if value is _UNKNOWN or not key or key.type not in ("property_identifier", "string"):
                return _UNKNOWN
            result[_text(key).strip("\"'")] = value
        return result
    if kind == "member_expression":
        obj = _value(node.child_by_field_name("object"), scope)
        if isinstance(obj, dict):
            return obj.get(_text(node.child_by_field_name("property")), _UNKNOWN)
    if kind == "binary_expression" and _text(node.child_by_field_name("operator")) == "+":
        left, right = (_value(node.child_by_field_name(key), scope) for key in ("left", "right"))
        if type(left) is type(right) and type(left) in (str, int):
            return left + right
    return _UNKNOWN


def _display(value):
    if value is _UNKNOWN or isinstance(value, (dict, list)):
        return _PLACEHOLDER
    return "" if value is None or isinstance(value, bool) else str(value)


def _attributes(opening, scope, allowed, directory):
    """只保留组件的展示数据，忽略事件、展开属性、客户端指令和对象中的其他字段。"""
    for attr in opening.children_by_field_name("attribute"):
        key = _text(attr.named_child(0))
        if key not in allowed and key not in ("class", "className"):
            continue
        value = _value(attr.named_child(1), scope) if attr.named_child_count > 1 else True
        if key == "href":
            if isinstance(value, str):
                yield from link_style({"href": value}, directory).items()
        elif key in ("items", "options") and isinstance(value, list):
            yield key, [{name: item[name] for name in ("label", "value", "disabled")
                         if isinstance(item.get(name), (str, float, int))} for item in value if isinstance(item, dict)]
        elif key in ("values", "checkedValues") and isinstance(value, list):
            yield key, [item for item in value if isinstance(item, (str, float, int))]
        elif value is None or isinstance(value, (str, float, int)):
            yield key, value


class Mdx:
    def __init__(self, source, directory):
        self.parser = Parser(_LANGUAGE)
        self.directory = directory
        self.body = strip_mdx_preamble(source)
        self.components, self.constants = {}, {}
        module = self.parser.parse(source.removesuffix(self.body).encode()).root_node
        for statement in module.named_children:
            if statement.has_error:
                continue
            if statement.type == "import_statement":
                path = _text(statement.child_by_field_name("source"))[1:-1]
                clause = statement.named_child(0)
                if path in _ATOMS and clause.type == "import_clause" and clause.named_child(0).type == "identifier":
                    self.components[_text(clause.named_child(0))] = _ATOMS[path]
            elif statement.type == "export_statement":
                declaration = statement.child_by_field_name("declaration")
                if declaration and _text(declaration.child_by_field_name("kind")) == "const":
                    for item in declaration.named_children:
                        key = item.child_by_field_name("name")
                        if key and key.type == "identifier":
                            self.constants[_text(key)] = _value(item.child_by_field_name("value"), self.constants)

    def text(self, source):
        def expression(match):
            return _display(_value(_expression(self.parser, match[1]), self.constants))

        return re.sub(r"\{([^{}\n]+)}", expression, source)

    def _map(self, call, scope):
        """只展开静态数组上的 map((item, index) => <…/>)，不调用用户函数。"""
        member = call.child_by_field_name("function")
        args = call.child_by_field_name("arguments")
        if member.type != "member_expression" or _text(member.child_by_field_name("property")) != "map":
            return
        if args.type != "arguments" or args.named_child_count != 1:
            return
        items = _value(member.child_by_field_name("object"), scope)
        arrow = args.named_child(0)
        if not isinstance(items, list) or arrow.type != "arrow_function":
            return
        params = arrow.child_by_field_name("parameters")
        names = [_text(p) for p in params.named_children] if params else [_text(arrow.child_by_field_name("parameter"))]
        template = arrow.child_by_field_name("body")
        if template.type == "parenthesized_expression":
            template = template.named_child(0)
        if template.type in _JSX:
            return [self._element(template, {**scope, **dict(zip(names, (item, index)))})
                    for index, item in enumerate(items)]

    def _children(self, node, scope):
        for child in node.named_children[1:-1]:
            if child.type in _JSX:
                opening = child.child_by_field_name("open_tag") or child
                if _text(opening.child_by_field_name("name")) not in ("script", "style", "template", "head"):
                    yield self._element(child, scope)
            elif child.type == "jsx_expression":
                if not child.named_child_count or child.named_child(0).type == "comment":
                    continue
                value = child.named_child(0)
                if value.type == "call_expression" and (items := self._map(value, scope)) is not None:
                    yield from items
                else:
                    yield _display(_value(value, scope))
            else:
                yield unescape(_text(child))

    def _element(self, node, scope):
        opening = node.child_by_field_name("open_tag") or node
        name = _text(opening.child_by_field_name("name"))
        kind, allowed = self.components.get(name, (name if name in _LAYOUT else "span", ("label", "alt")))
        result = {"kind": kind}
        props = dict(_attributes(opening, scope, allowed, self.directory))
        classes = props.pop("class", props.pop("className", None))
        if isinstance(classes, str):
            result["class"] = classes
        if props and name in self.components:
            result["props"] = props
        parts = list(self._children(node, scope)) if node.type == "jsx_element" else []
        if all(isinstance(part, str) for part in parts):
            text = " ".join("".join(parts).split())
            if not text and name not in self.components and name not in _LAYOUT:
                text = _display(props.get("label") or props.get("alt")) or _PLACEHOLDER
            if text:
                result["text"] = text
        else:
            result["children"] = [item if isinstance(item, dict) else {"kind": "span", "text": item.strip()}
                                  for item in parts if isinstance(item, dict) or item.strip()]
        return result

    def block(self, source):
        node = _expression(self.parser, source)
        if node and node.type in _JSX:
            root = self._element(node, self.constants)
            return {"type": "mdx", "root": root}


def component_rule(state, start, end, silent):
    """优先读取完整 JSX，避免空行把含多个卡片的容器拆成 HTML 片段。"""
    mdx = state.env.get("mdx")
    if not mdx or state.is_code_block(start):
        return False
    match = _START.match(state.src, state.bMarks[start] + state.tShift[start])
    if not match:
        return False
    name = match[1]
    unknown = name not in _LAYOUT and name not in mdx.components
    if unknown and not name[0].isupper():
        return False
    close = f"</{name}>"
    for line in range(start, end):
        tail = state.src[state.bMarks[line]:state.eMarks[line]].rstrip()
        if not tail.endswith((close, "/>")):
            continue
        if unknown and tail.endswith(close):
            return False  # 有正文的第三方组件继续按 HTML 解析，保留链接和行内样式。
        source = state.getLines(start, line + 1, state.blkIndent, False)
        if not (block := mdx.block(source)):
            continue
        if unknown:
            block = {"type": "paragraph", "spans": [{"text": block["root"]["text"]}]}
        if name in _LAYOUT and "{" not in source and not any(f"<{k}" in source for k in mdx.components):
            return False  # 普通 HTML 沿用原有链接、图片和行内样式的解析。
        if not silent:
            token = state.push("embed", "", 0)
            token.meta = block
            token.map = [start, line + 1]
            state.line = line + 1
        return True
    return False
