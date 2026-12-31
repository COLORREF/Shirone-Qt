"""批量排版公式与图表。从已发布的正文和图表文件复用未变的排版结果。"""
import hashlib
import json
from pathlib import Path
import subprocess

from .code_blocks import code_block
from .processing import batches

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
                             capture_output=True, timeout=120, check=True)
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
        except (OSError, ValueError, RecursionError):
            continue
        for node in _nodes(previous, ("mask",)):
            if not node.get("maskStamp") or not isinstance(node.get("text"), str):
                continue
            key = _formula_key(node)
            if node["maskStamp"] == _mask_stamp(version, key, node):
                masks[key] = {k: node[k] for k in ("mask", "whiteInk") if k in node}
    return masks


def _valid_diagram(data):
    return (isinstance(data, dict) and isinstance(data.get("svg"), str)
            and data["svg"].lstrip().startswith("<svg")
            and all(type(data.get(key)) in (int, float) and 0 < data[key] < 100000
                    for key in ("width", "height")))


def _version(calculate):
    try:
        return calculate()
    except (KeyError, OSError, ValueError):
        return None


def render_figures(articles, output, report=None):
    nodes = list(_nodes(articles))
    if not nodes:
        return {}
    formula_version = _version(_formula_version) if any("formula" in node for node in nodes) else None
    masks = _published_masks(articles, output, formula_version) if formula_version else {}
    version = _version(_diagram_version) if any("mermaid" in node for node in nodes) else None
    images, tasks = {}, {}
    for node in nodes:
        if "formula" in node:
            key = _formula_key(node)
            if formula_version and key not in masks and len(key[1]) <= 65536:
                tasks.setdefault(key, None)
            continue
        key = ("diagram", node["mermaid"])
        if not version or len(key[1]) > 65536:
            continue
        identifier = hashlib.sha256(version + json.dumps(key).encode()).hexdigest()[:24]
        node["url"] = f"Images/Diagrams/{identifier}.json"
        path = output / node["url"]
        if path not in images and key not in tasks:
            try:
                data = path.read_bytes()
                if _valid_diagram(json.loads(data)):
                    images[path] = data
                    continue
            except (OSError, ValueError, RecursionError):
                pass
            tasks[key] = path

    if tasks:
        results = batches([dict(kind=k, source=s) for k, s in tasks], _render, limit=32)
        for key, result in zip(tasks, results, strict=True):
            if not result or "error" in result:
                continue
            if key[0] in ("inline", "display"):
                if isinstance(result.get("mask"), str) and result["mask"]:
                    masks[key] = {k: result[k] for k in ("mask", "whiteInk") if k in result}
            elif _valid_diagram(result):
                images[tasks[key]] = (json.dumps(result, ensure_ascii=False) + "\n").encode()

    for node in nodes:
        if node.pop("formula", False):
            key = _formula_key(node)
            if key in masks:
                node.update(masks[key], maskStamp=_mask_stamp(formula_version, key, masks[key]))
                continue
            if report:
                report.warn_node(node, "MD_MATH", "公式排版失败或超限，已保留 LaTeX。请检查语法和排版环境。")
            if node.get("type") == "equation":
                node.update(type="paragraph", spans=[{"text": node.pop("text"), "code": True}])
            else:
                node["code"] = True
            continue
        source = node.pop("mermaid")
        path = output / node.get("url", "")
        if path in images:
            diagram = json.loads(images[path])
            node.update(width=diagram["width"], height=diagram["height"], title=diagram.get("title", ""),
                        fallback=code_block("mermaid", source))
            if report:
                report.inherit(node["fallback"], node)
        else:
            if report:
                report.warn_node(node, "MD_DIAGRAM", "图表排版失败或超限，已保留源码。请检查语法和排版环境。")
            node.clear()
            node.update(code_block("mermaid", source))
    return images
