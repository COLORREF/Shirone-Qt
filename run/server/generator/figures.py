"""批量排版公式与图表。从已发布的正文和图表文件复用未变的排版结果。"""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

from .code_blocks import code_block

_RENDER = Path(__file__).with_name("render.mjs")


def _nodes(value, fields=("formula", "mermaid")):
    if isinstance(value, list):
        for item in value:
            yield from _nodes(item, fields)
    elif isinstance(value, dict):
        if any(field in value for field in fields):
            yield value
        else:
            for child in value.values():
                yield from _nodes(child, fields)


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


def _formula_version():
    # KaTeX 的发行包包含 CSS 与公式字体。锁文件标记依赖版本，实际字体也纳入校验。
    root = _RENDER.parent.parent
    lock = json.loads((root / "package-lock.json").read_text(encoding="utf8"))
    digest = hashlib.sha256(_RENDER.read_text(encoding="utf8").encode())
    for package in ("katex", "playwright-core"):
        digest.update(lock["packages"]["node_modules/" + package]["integrity"].encode())
    for path in sorted((root / "node_modules/katex/dist/fonts").glob("*.woff2")):
        digest.update(path.read_bytes())
    return digest.digest()


def _formula_key(node):
    return ("display" if node.get("type") == "equation" else "inline", node["text"])


def _mask_stamp(version, key, mask):
    # 同时校验源码、排版方式和两张采样图，避免把损坏的蒙版沿用到下一次发布。
    payload = json.dumps([*key, mask["mask"], mask.get("whiteInk")]).encode()
    return hashlib.sha256(version + payload).hexdigest()[:24]


def _published_masks(articles, output, version):
    masks = {}
    for name, article in articles.items():
        if not any(_nodes(article, ("formula",))):
            continue
        path = output / "config" / f"{name}.json"
        if not path.is_file():
            continue
        try:
            previous = json.loads(path.read_text(encoding="utf8"))
        except json.JSONDecodeError:
            continue
        for node in _nodes(previous, ("mask",)):
            if not node.get("maskStamp") or "text" not in node:
                continue
            key = _formula_key(node)
            if node["maskStamp"] == _mask_stamp(version, key, node):
                masks[key] = {k: node[k] for k in ("mask", "whiteInk") if k in node}
    return masks


def render_figures(articles, output):
    nodes = list(_nodes(articles))
    if not nodes:
        return {}
    formula_version = _formula_version() if any("formula" in node for node in nodes) else None
    masks = _published_masks(articles, output, formula_version) if formula_version else {}
    version = _diagram_version() if any("mermaid" in node for node in nodes) else None
    images, tasks = {}, {}
    for node in nodes:
        if "formula" in node:
            key = _formula_key(node)
            if key not in masks:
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
            key = _formula_key(node)
            if key in masks:
                node.update(masks[key], maskStamp=_mask_stamp(formula_version, key, masks[key]))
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
