"""批量排版公式与图表。复用上次发布的图表，公式以透明蒙版随行内文本保存。"""
import base64
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys

_RENDER = Path(__file__).with_name("render.mjs")


def _nodes(value):
    if isinstance(value, list):
        for item in value:
            yield from _nodes(item)
    elif isinstance(value, dict):
        if "formula" in value or "mermaid" in value:
            yield value
        else:
            for child in value.values():
                yield from _nodes(child)


def _render(tasks):
    process = subprocess.run(["node", str(_RENDER)], input=json.dumps(tasks).encode(),
                             capture_output=True)
    if process.returncode:
        raise ValueError("公式和图表生成失败，请检查 npm ci 和浏览器安装。\n" +
                         process.stderr.decode("utf8", errors="replace")[:800])
    return [json.loads(line) for line in process.stdout.splitlines()]


def render_figures(articles, output):
    nodes = list(_nodes(articles))
    if not nodes:
        return {}
    lock = _RENDER.parent.parent / "package-lock.json"
    version = (_RENDER.read_text(encoding="utf8") + lock.read_text(encoding="utf8")).encode()
    images, tasks = {}, {}
    for node in nodes:
        if "formula" in node:
            key = ("display" if node.get("type") == "equation" else "inline", node["text"])
            tasks.setdefault(key, None)
            continue
        for theme, field in (("default", "url"), ("dark", "darkUrl")):
            key = (theme, node["mermaid"])
            digest = hashlib.sha256(version + json.dumps(key).encode()).hexdigest()[:24]
            name = f"Images/Diagrams/{digest}.png"
            node[field] = name
            path = output / name
            if path.exists():
                images[path] = path.read_bytes()
            else:
                tasks[key] = path

    masks = {}
    if tasks:
        results = _render([dict(kind=k, source=s) for k, s in tasks])
        for key, result in zip(tasks, results, strict=True):
            if "error" in result:
                print(f"排版失败，保留源码 {key[1][:48]}: {result['error'][:200]}", file=sys.stderr)
            elif key[0] in ("inline", "display"):
                masks[key] = result["png"]
            else:
                images[tasks[key]] = base64.b64decode(result["png"])

    for node in nodes:
        if node.pop("formula", False):
            key = ("display" if node.get("type") == "equation" else "inline", node["text"])
            if key in masks:
                node["mask"] = masks[key]
            elif node.get("type") == "equation":
                node.update(type="paragraph", spans=[{"text": node.pop("text"), "code": True}])
            else:
                node["code"] = True
            continue
        source = node.pop("mermaid")
        if all(output / node[field] in images for field in ("url", "darkUrl")):
            width, height = struct.unpack(">II", images[output / node["url"]][16:24])
            node.update(type="image", alt="Mermaid", width=width // 2, height=height // 2)
        else:
            from .code_blocks import code_block
            node.clear()
            node.update(code_block("mermaid", source))
    return images
