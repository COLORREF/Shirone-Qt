"""把 Shirone 示例中的 JSX 转为原生组件数据。不加载模块，不执行作者脚本。"""
from ast import literal_eval
from html import unescape
import json
from math import isfinite
import re

from tree_sitter import Language, Parser
import tree_sitter_typescript

from .mdx_props import ATOMS, LAYOUT_TOKENS, normalized

_LANGUAGE = Language(tree_sitter_typescript.language_tsx())
_JSX = {"jsx_element", "jsx_self_closing_element"}
_LAYOUT = {"div", "span", "p"}
_HIDDEN = {"script", "style", "template", "head"}
_START = re.compile(r"<([A-Za-z_$][\w$]*)(?=[\s/>])")
_MODULE = re.compile(r"(?:import|export)\b|(?:const|let|var)\s+(?:[\w$]+\s*[:=]|[\[{])"
                     r"|(?:async\s+)?function\s+[\w$]+\s*\(|class\s+[\w$]+\s*(?:extends\b|\{)")
_DECLARATIONS = frozenset(("import_statement", "export_statement", "comment",
                           "lexical_declaration", "variable_declaration", "function_declaration", "class_declaration"))
_RESUME = re.compile(r"\n[ \t]*\r?\n(?= {0,3}#{1,6}[ \t]+\S)")
_UNKNOWN = object()
_PLACEHOLDER = "〔动态内容〕"
_MAX_SOURCE = 65536
_MAX_STRING = 4096
_MAX_DEPTH = 24
_MAX_ITEMS = 128


class _ExpansionLimit(Exception):
    """只终止当前组件或模板，后续普通正文继续解析。"""


def fallback_label(attrs):
    """未知组件与 HTML 包装共用可公开的静态替代文字。"""
    for key in ("label", "alt", "title"):
        value = attrs.get(key)
        if isinstance(value, str) and value.strip() and "{" not in value:
            return value.strip()
    return _PLACEHOLDER


def _expression_end(source, start, limit):
    """花括号中的 Markdown 标记不应变成图片、链接或强调。"""
    depth = 0
    quote = None
    pos = start
    while pos < limit:
        char = source[pos]
        pos += 1
        if quote:
            if char == "\\":
                pos += 1
            elif char == quote:
                quote = None
        elif char == "/" and pos < limit and source[pos] in "*/":
            marker = "*/" if source[pos] == "*" else "\n"
            end = source.find(marker, pos + 1, limit)
            if end == -1:
                return None
            pos = end + len(marker)
        elif char in "'\"`":
            quote = char
        elif char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if not depth:
                return pos
    return None


def expression_rule(state, silent):
    if not state.env.get("mdx") or state.src[state.pos] != "{":
        return False
    end = _expression_end(state.src, state.pos, state.posMax)
    if end is None:
        if not silent and state.env.get("mdx_probe"):
            state.env["mdx_unclosed"] = state.pos
        end = state.posMax
    if not silent:
        state.append_pending(state.src[state.pos:end])
    state.pos = end
    return True


def extend_mdx_paragraph(state, start, end, token):
    """避免空行把表达式内部的文字拆成可发布的独立块。行内规则会跳过代码、公式和转义。"""
    probe = {"mdx": True, "mdx_probe": True}
    state.md.inline.parse(token.content, state.md, probe, [])
    if "mdx_unclosed" not in probe:
        return
    limit = state.line
    while limit < min(end, start + 512) and state.eMarks[limit] - state.bMarks[start] <= _MAX_SOURCE:
        if state.sCount[limit] < state.blkIndent and not state.isEmpty(limit):
            break
        limit += 1
    source = token.content + "\n" + state.getLines(state.line, limit, state.blkIndent, False)
    close = _expression_end(source, probe["mdx_unclosed"], len(source))
    if close is not None:
        line = state.line + source.count("\n", len(token.content), close)
        token.content += "\n" + state.getLines(state.line, line, state.blkIndent, False)
        state.line = token.map[1] = state.tokens[-3].map[1] = line


def _text(node):
    return node.text.decode() if node else ""


def _expression(parser, source):
    tree = parser.parse(source.encode()).root_node
    if not tree.has_error and tree.named_child_count == 1 and tree.named_child(0).type == "expression_statement":
        return tree.named_child(0).named_child(0)


def _value(node, scope, depth=0):
    """仅允许可静态求值的字面量、常量属性和索引加法。"""
    if node is None or node.has_error or depth > _MAX_DEPTH or node.named_child_count > _MAX_ITEMS:
        return _UNKNOWN

    def evaluate(child):
        return _value(child, scope, depth + 1)

    kind = node.type
    if kind in ("jsx_expression", "parenthesized_expression"):
        return evaluate(node.named_child(0)) if node.named_child_count == 1 else _UNKNOWN
    if kind == "identifier":
        return scope.get(_text(node), _UNKNOWN)
    if kind in ("string", "number"):
        if node.end_byte - node.start_byte > 4 * _MAX_STRING:
            return _UNKNOWN
        try:
            value = literal_eval(_text(node))
            if isinstance(value, str):
                return value if len(value) <= _MAX_STRING and not re.search(r"[\ud800-\udfff]", value) else _UNKNOWN
            if type(value) is int and value.bit_length() <= 53 or isinstance(value, float) and isfinite(value):
                return value
        except (ValueError, SyntaxError):
            pass
        return _UNKNOWN
    if kind in ("true", "false", "null"):
        return {"true": True, "false": False, "null": None}[kind]
    if kind == "array":
        values = [evaluate(child) for child in node.named_children if child.type != "comment"]
        return values if _UNKNOWN not in values else _UNKNOWN
    if kind == "object":
        result = {}
        for pair in node.named_children:
            if pair.type == "comment":
                continue
            key = pair.child_by_field_name("key")
            value = evaluate(pair.child_by_field_name("value"))
            if value is _UNKNOWN or not key or key.type not in ("property_identifier", "string"):
                return _UNKNOWN
            result[_text(key).strip("\"'")] = value
        return result
    if kind == "member_expression":
        obj = evaluate(node.child_by_field_name("object"))
        if isinstance(obj, dict):
            return obj.get(_text(node.child_by_field_name("property")), _UNKNOWN)
    if kind == "binary_expression" and _text(node.child_by_field_name("operator")) == "+":
        left, right = (evaluate(node.child_by_field_name(key)) for key in ("left", "right"))
        if isinstance(left, str) and isinstance(right, str) and len(left) + len(right) <= _MAX_STRING:
            return left + right
        if type(left) is type(right) is int and (left + right).bit_length() <= 53:
            return left + right
    return _UNKNOWN


def _caption(item):
    """只读已经归一化的可见子项，不把事件、常量对象或原始属性序列化为标题。"""
    if isinstance(item, str):
        return item
    props = item.get("props", {})
    if children := item.get("children"):
        return " ".join(_caption(child) for child in children)
    if options := props.get("items") or props.get("options"):
        return " ".join(item["label"] for item in options)
    return item.get("text") or props.get("label") or props.get("content") or _PLACEHOLDER


def _text_slot(item):
    return isinstance(item, str) or (item["kind"] == "span" and all(map(_text_slot, item.get("children", ()))))


class Mdx:
    def __init__(self, source, directory, warn=None):
        self.parser = Parser(_LANGUAGE)
        self.directory = directory
        self.warn = warn or (lambda *args: None)
        self.components, self.constants = {}, {}
        # 嵌套 map 共享总预算，不能只对单个数组限长。
        self.map_items = 256
        self.nodes = 2048
        self.remaining_text = 262144
        self.body = self._preamble(source)

    def _preamble(self, source):
        """只提交完整的模块声明。语法错误时隔离可疑区域，按空行后的标题恢复。"""
        first = re.match(r"(?:[ \t]*\r?\n)* {0,3}(?=(?:import|export)\b)", source)
        if not first:
            return source
        start = first.end()
        end, error = self._declarations(source, start, register=True)
        if error is not None:
            self.warn("MD_MDX_DECLARATION", "模块声明不完整，已隐藏不确定的内容。请检查声明和正文分隔。",
                      source.count("\n", 0, error) + 1)
            return ("\n" * source.count("\n", 0, error) + _PLACEHOLDER
                    + "\n" * source.count("\n", error, end) + source[end:])
        return "\n" * source.count("\n", 0, end) + source[end:]

    def _declarations(self, source, start, register):
        data = source[start:start + _MAX_SOURCE].encode()
        module = self.parser.parse(data).root_node
        first_line = source.count("\n", 0, start) + 1 if register else 0
        offset = 0
        for node in module.named_children:
            if node.has_error or node.type not in _DECLARATIONS:
                break
            if node.end_byte == len(data) and start + _MAX_SOURCE < len(source):
                break
            if register and node.type != "comment":
                self._declare(node, first_line + node.start_point.row)
            offset = node.end_byte

        end = start + len(data[:offset].decode())
        rest = re.compile(r"\s*").match(source, end).end()
        # 同行尾随语句不属于正文。不能把不完整声明的剩余部分当作普通段落公开。
        if _MODULE.match(source, rest) or rest < len(source) and "\n" not in source[end:rest]:
            resume = _RESUME.search(source, rest)
            return resume.end() if resume else len(source), rest
        return end, None

    def _declare(self, statement, line):
        if statement.type == "import_statement":
            path = _text(statement.child_by_field_name("source"))[1:-1]
            clause = statement.named_child(0)
            if (path in ATOMS and clause.type == "import_clause" and clause.named_child_count == 1
                    and clause.named_child(0).type == "identifier"):
                self.components[_text(clause.named_child(0))] = ATOMS[path]
                return
        elif statement.type == "export_statement":
            declaration = statement.child_by_field_name("declaration")
            if declaration and _text(declaration.child_by_field_name("kind")) == "const":
                for item in declaration.named_children:
                    if item.type == "comment":
                        continue
                    key = item.child_by_field_name("name")
                    if key and key.type == "identifier":
                        value = _value(item.child_by_field_name("value"), self.constants)
                        self.constants[_text(key)] = value
                        if value is not _UNKNOWN:
                            continue
                    self.warn("MD_MDX_DYNAMIC", "常量超出静态求值范围，引用处将显示替代文字。", line)
                return
        self.warn("MD_MDX_MODULE", "已忽略未登记的模块声明。请仅导入支持的组件或定义静态常量。", line)

    def _display(self, value, line):
        if value is None or isinstance(value, bool):
            return ""
        if type(value) in (str, float, int):
            text = str(value)
            if self.remaining_text >= len(text):
                self.remaining_text -= len(text)
                return text
        self.warn("MD_MDX_DYNAMIC", "表达式无法静态求值或超限，已显示占位。请提供静态文字。", line)
        return _PLACEHOLDER

    def text(self, source, line=None):
        result = []
        pos = 0
        while (start := source.find("{", pos)) != -1:
            result.append(source[pos:start])
            end = _expression_end(source, start, len(source))
            pos = end or len(source)
            value = _UNKNOWN
            if end is not None and pos - start <= _MAX_STRING:
                node = _expression(self.parser, source[start + 1:pos - 1])
                value = _value(node, self.constants)
            result.append(self._display(value, line))
        return "".join(result) + source[pos:]

    def _map(self, call, scope, line, depth):
        """冻结示例中静态数组的 map 模板。函数体只允许单个 JSX 元素。"""
        member = call.child_by_field_name("function")
        args = call.child_by_field_name("arguments")
        if not member or member.type != "member_expression" or _text(member.child_by_field_name("property")) != "map":
            return
        if not args or args.type != "arguments" or args.named_child_count != 1:
            return
        items = _value(member.child_by_field_name("object"), scope)
        arrow = args.named_child(0)
        if not isinstance(items, list) or arrow.type != "arrow_function" or len(items) > self.map_items:
            return
        params = arrow.child_by_field_name("parameters")
        names = [_text(p) for p in params.named_children] if params else [_text(arrow.child_by_field_name("parameter"))]
        if not 1 <= len(names) <= 2 or any(not re.fullmatch(r"[\w$]+", name) for name in names):
            return
        template = arrow.child_by_field_name("body")
        if template.type == "parenthesized_expression":
            template = template.named_child(0)
        if template.type in _JSX:
            self.map_items -= len(items)
            try:
                return [self._element(template, {**scope, **dict(zip(names, (item, index)))}, line, depth)
                        for index, item in enumerate(items)]
            except _ExpansionLimit:
                return None

    def _children(self, node, scope, line, depth):
        for child in node.named_children[1:-1]:
            if child.type in _JSX:
                opening = child.child_by_field_name("open_tag") or child
                if _text(opening.child_by_field_name("name")).lower() in _HIDDEN:
                    self.warn("MD_MDX_HIDDEN", "已忽略脚本、样式或隐藏区域。", line + child.start_point.row)
                else:
                    yield self._element(child, scope, line, depth + 1)
            elif child.type == "jsx_expression":
                if not child.named_child_count or child.named_child(0).type == "comment":
                    continue
                value = child.named_child(0)
                if value.type == "call_expression" and (items := self._map(value, scope, line, depth + 1)) is not None:
                    yield from items
                else:
                    yield self._display(_value(value, scope), line + child.start_point.row)
            else:
                yield unescape(_text(child))

    def _attributes(self, opening, scope, kind, allowed, line):
        props, extra = {}, {}
        for attr in opening.children_by_field_name("attribute"):
            key = _text(attr.named_child(0))
            if key in ("client:visible", "key"):
                continue
            if key not in (*allowed, "class", "className", "label", "alt", "title"):
                if key.lower().startswith("on"):
                    extra["event"] = True
                self.warn("MD_MDX_ATTRIBUTE", "已忽略不支持的属性或事件。请使用组件的静态展示属性。", line)
                continue
            value = _value(attr.named_child(1), scope) if attr.named_child_count > 1 else True
            if key in ("class", "className") and isinstance(value, str):
                tokens = list(dict.fromkeys(value.split()))
                accepted = [token for token in tokens if token in LAYOUT_TOKENS]
                if accepted:
                    extra["class"] = " ".join(accepted)
                if len(accepted) == len(tokens):
                    continue
            elif key in allowed:
                if prop := normalized(kind, key, value, self.directory):
                    props.update(prop)
                    continue
                if key in ("items", "options") and isinstance(value, list):
                    extra["choices"] = " ".join(fallback_label(v) if isinstance(v, dict) else _PLACEHOLDER for v in value)
                if key == "href":
                    extra["blocked"] = True
            elif isinstance(value, str):
                extra[key] = value
                continue
            self.warn("MD_MDX_ATTRIBUTE", "属性值无效、动态或超出范围，已忽略。请检查属性类型和布局令牌。", line)
        return props, extra

    def _element(self, node, scope, line, depth=0):
        row = line + node.start_point.row
        self.nodes -= 1
        if self.nodes < 0:
            raise _ExpansionLimit
        if depth > _MAX_DEPTH:
            self.warn("MD_MDX_LIMIT", "组件嵌套过深，已显示占位。请拆分组件。", row)
            return {"kind": "span", "text": _PLACEHOLDER}
        opening = node.child_by_field_name("open_tag") or node
        name = _text(opening.child_by_field_name("name"))
        if name.lower() in _HIDDEN:
            self.warn("MD_MDX_HIDDEN", "已忽略脚本、样式或隐藏区域。", row)
            return {"kind": "span", "text": _PLACEHOLDER}
        kind, allowed = self.components.get(name, (name if name in _LAYOUT else "span", ()))
        props, extra = self._attributes(opening, scope, kind, allowed, row)
        self.remaining_text -= len(json.dumps([props, extra], ensure_ascii=False))
        if self.remaining_text < 0:
            raise _ExpansionLimit
        parts = list(self._children(node, scope, line, depth)) if node.type == "jsx_element" else []
        flat = all(isinstance(part, str) for part in parts)
        if not flat:
            parts = [part for part in parts if isinstance(part, dict) or part.strip()]
        text = " ".join("".join(parts).split()) if flat else " ".join(_caption(part) for part in parts).strip()
        if name not in self.components and name not in _LAYOUT:
            self.warn("MD_MDX_UNKNOWN", "未登记的组件已转为静态内容。请提供正文、标签或替代文字。", row)
            if not text:
                text = fallback_label(extra)
        elif kind not in (*_LAYOUT, "Card"):
            # Qt 叶控件没有子布局。按钮和徽章允许将格式化子项归一为标签，其余槽位必须为空。
            invalid = bool(text) and (kind not in ("Button", "Badge") or not all(map(_text_slot, parts)))
            if kind == "Button":
                if not text or text == _PLACEHOLDER:
                    text = fallback_label({**extra, **props})
                invalid = invalid or text == _PLACEHOLDER or (
                    ("event" in extra or "blocked" in extra) and not props.get("href"))
            elif kind in ("Chips", "SegmentedButton"):
                invalid |= not (props.get("items") or props.get("options"))
            elif kind == "Slider":
                invalid |= props.get("min", 0) >= props.get("max", 100)
            if invalid:
                self.warn("MD_MDX_SLOT", "控件缺少可读内容、包含不支持的子项或依赖事件，已改为静态文字。", row)
                label = text or extra.get("choices") or fallback_label({**extra, **props})
                if choices := props.get("items") or props.get("options"):
                    label = " ".join([*(item["label"] for item in choices), text]).strip()
                return {"kind": "span", "text": label}
            flat = True
        result = {"kind": kind}
        if "class" in extra:
            result["class"] = extra["class"]
        if props:
            result["props"] = props
        if not flat:
            result["children"] = [item if isinstance(item, dict) else {"kind": "span", "text": item.strip()}
                                  for item in parts]
        elif text:
            result["text"] = text
        return result

    def block(self, source, line=1, silent=False):
        node = _expression(self.parser, source)
        if node and node.type in _JSX:
            if silent:
                return True
            try:
                return {"type": "mdx", "root": self._element(node, self.constants, line)}
            except _ExpansionLimit:
                self.warn("MD_MDX_LIMIT", "组件展开量超限，已显示占位。请拆分组件或减少选项。", line)
                return {"type": "paragraph", "spans": [{"text": _PLACEHOLDER}]}


def component_rule(state, start, end, silent):
    """优先读取完整 JSX，避免空行把含多个卡片的容器拆成 HTML 片段。"""
    mdx = state.env.get("mdx")
    if not mdx or state.is_code_block(start):
        return False
    pos = state.bMarks[start] + state.tShift[start]
    if _MODULE.match(state.src, pos):
        if not silent:
            # 正文中错放的模块不进入作用域，也不把路径和常量源码发布为段落。
            stop, _ = mdx._declarations(state.src, pos, register=False)
            mdx.warn("MD_MDX_MODULE", "已隐藏正文中的模块声明。请将声明放在开头，示例使用代码围栏。", start + 1)
            state.line = min(end, start + len(state.src[pos:stop].splitlines()))
            token = state.push("embed", "", 0)
            token.meta = {"type": "paragraph", "spans": [{"text": _PLACEHOLDER}]}
            token.map = [start, state.line]
        return True
    match = _START.match(state.src, pos)
    if not match:
        return False
    name = match[1]
    unknown = name not in _LAYOUT and name not in mdx.components
    if unknown and not name[0].isupper():
        return False
    close = f"</{name}>"
    for line in range(start, end):
        if state.eMarks[line] - state.bMarks[start] > _MAX_SOURCE or line - start >= 512:
            break
        tail = state.src[state.bMarks[line]:state.eMarks[line]].rstrip()
        if not tail.endswith((close, "/>")):
            continue
        if unknown and tail.endswith(close):
            return False  # 有正文的第三方组件继续按 HTML 解析，保留链接和行内样式。
        source = state.getLines(start, line + 1, state.blkIndent, False)
        if (name in _LAYOUT and ("{" not in source or re.search(r"<(?:pre|code)(?=[\s>])", source))
                and not any(f"<{k}" in source for k in mdx.components)):
            if tail.endswith(close) and mdx.block(source, silent=True):
                return False  # 普通 HTML 沿用原有链接、图片和行内样式的解析。
            continue
        if not (block := mdx.block(source, start + 1, silent)):
            continue
        if not silent:
            if unknown and block["type"] == "mdx":
                block = {"type": "paragraph", "spans": [{"text": block["root"]["text"]}]}
            token = state.push("embed", "", 0)
            token.meta = block
            token.map = [start, line + 1]
            state.line = line + 1
        return True
    return False
