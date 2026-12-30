"""批量排版公式与图表。复用上次发布的图表，公式以透明蒙版随行内文本保存。"""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

from .code_blocks import code_block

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


def _diagram_version():
    lock = _RENDER.parent.parent / "package-lock.json"
    version = "".join(path.read_text(encoding="utf8") for path in
                      (_RENDER, _RENDER.with_name("diagram.js"), lock)).encode()
    # 字体影响浏览器计算的行宽和基线，更换本地字体时也要刷新缓存。
    digest = hashlib.sha256(version)
    fonts = _RENDER.parent.parent / "www/font/Shirone"
    for name in ("Outfit-400", "Outfit-500", "Outfit-700", "Yozai-Medium"):
        digest.update((fonts / f"{name}.ttf").read_bytes())
    return digest.digest()


def render_figures(articles, output):
    nodes = list(_nodes(articles))
    if not nodes:
        return {}
    version = _diagram_version() if any("mermaid" in node for node in nodes) else None
    images, tasks = {}, {}
    for node in nodes:
        if "formula" in node:
            key = ("display" if node.get("type") == "equation" else "inline", node["text"])
            tasks.setdefault(key, None)
            continue
        key = ("diagram", node["mermaid"])
        identifier = hashlib.sha256(version + json.dumps(key).encode()).hexdigest()[:24]
        node["url"] = f"Images/Diagrams/{identifier}.json"
        path = output / node["url"]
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
                masks[key] = result
            else:
                images[tasks[key]] = (json.dumps(result, ensure_ascii=False) + "\n").encode()

    for node in nodes:
        if node.pop("formula", False):
            key = ("display" if node.get("type") == "equation" else "inline", node["text"])
            if key in masks:
                node.update(masks[key])
            elif node.get("type") == "equation":
                node.update(type="paragraph", spans=[{"text": node.pop("text"), "code": True}])
            else:
                node["code"] = True
            continue
        source = node.pop("mermaid")
        path = output / node["url"]
        if path in images:
            diagram = json.loads(images[path])
            node.update(width=diagram["width"], height=diagram["height"], title=diagram.get("title", ""),
                        fallback=code_block("mermaid", source))
        else:
            node.clear()
            node.update(code_block("mermaid", source))
    return images
