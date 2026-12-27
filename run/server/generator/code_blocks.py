"""收集正文中的代码块，一次启动 Node.js 完成所有文章的双主题高亮。"""
import json
from pathlib import Path
import subprocess


def code_block(info: str, content: str) -> dict:
    fields = info.strip().split(maxsplit=1)
    return {"type": "code", "language": fields[0].lower() if fields else "",
            "meta": fields[1] if len(fields) > 1 else "", "code": content}


def _blocks(value):
    if isinstance(value, dict) and value.get("type") == "code":
        yield value
    elif isinstance(value, (dict, list)):
        for child in value.values() if isinstance(value, dict) else value:
            yield from _blocks(child)


def highlight_code(articles):
    blocks = list(_blocks(articles))
    if not blocks:
        return
    script = Path(__file__).with_name("highlight.mjs")
    process = subprocess.run(["node", str(script)], input=json.dumps(blocks).encode(), capture_output=True)
    if process.returncode:
        raise ValueError("代码高亮生成失败，请检查 npm ci 和围栏参数。\n" +
                         process.stderr.decode("utf8", errors="replace")[-1200:])
    for block, result in zip(blocks, json.loads(process.stdout), strict=True):
        block.clear()
        block.update(result)
