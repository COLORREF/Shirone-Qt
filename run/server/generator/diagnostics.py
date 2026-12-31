"""仅供作者查看的正文诊断。出处与节点分开保存，不进入发布 JSON。"""
from dataclasses import dataclass


@dataclass(frozen=True)
class Source:
    path: str
    line: int
    chain: tuple[str, ...] = ()


@dataclass(frozen=True)
class Diagnostic(Source):
    code: str = ""
    message: str = ""

    def __str__(self):
        location = " → ".join((*self.chain, f"{self.path}:{self.line}"))
        return f"{location} [{self.code}] {self.message}"


class Report:
    def __init__(self):
        self.entries = []
        self._seen = set()
        self._sources = {}

    def warn(self, source, code, message):
        item = Diagnostic(source.path, source.line, source.chain, code, message)
        if item not in self._seen:
            self._seen.add(item)
            self.entries.append(item)

    def track(self, node, source):
        """批量排版可能晚于解析，记下代码、公式和图表的原始位置。"""
        self._sources[id(node)] = source
        return node

    def warn_node(self, node, code, message):
        self.warn(self._sources.get(id(node), Source("正文", 1)), code, message)

    def inherit(self, node, parent):
        if id(parent) in self._sources:
            self.track(node, self._sources[id(parent)])
