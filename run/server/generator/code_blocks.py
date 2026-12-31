"""收集正文中的代码块，一次启动 Node.js 完成所有文章的双主题高亮。"""
import json
from pathlib import Path

from .directives import attributes
from .processing import article_nodes, batches, run_node

_MAX_LENGTH = 256 * 1024


def code_block(info: str, content: str) -> dict:
    fields = info.strip().split(maxsplit=1)
    return {"type": "code", "language": fields[0].lower() if fields else "",
            "meta": fields[1] if len(fields) > 1 else "", "code": content}


def _highlight(blocks):
    script = Path(__file__).with_name("highlight.mjs")
    return json.loads(run_node(script, blocks, timeout=90))


def _plain(block):
    """即使高亮器完全不可用，也生成 CodeBlock 能复制和展示的行。"""
    title = attributes(block["meta"]).get("title", "")
    lines = block["code"].removesuffix("\n").split("\n")
    return {"type": "code", "language": block["language"], "title": title, "wrap": True,
            "lines": [{"spans": [{"text": text}]} for text in lines]}


def _valid(result):
    return (result and result.get("type") == "code" and isinstance(result.get("lines"), list)
            and result["lines"] and all(
                isinstance(line, dict) and isinstance(line.get("spans"), list)
                and all(isinstance(span, dict) and isinstance(span.get("text"), str) for span in line["spans"])
                for line in result["lines"]))


def highlight_code(articles, report=None):
    blocks = list(article_nodes(articles, lambda node: node.get("type") == "code"))
    candidates = [block for block in blocks if len(block["code"]) <= _MAX_LENGTH]
    results = batches(candidates, _highlight)
    for block in blocks:
        too_long = len(block["code"]) > _MAX_LENGTH
        result = None if too_long else next(results)
        if not _valid(result):
            if report:
                message = ("代码超过高亮长度上限" if too_long else
                           "高亮器不可用，请检查 Node 和 npm 依赖" if result is None else
                           "无法高亮该段代码，请检查围栏参数")
                report.warn_node(block, "MD_HIGHLIGHT", message + "。已保留普通代码。")
            result = _plain(block)
        block.clear()
        block.update(result)
