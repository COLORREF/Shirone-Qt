"""静态组件的发布契约。属性以目标控件实际读取的类型为准。"""
import re

from .article_links import link_style


ATOMS = {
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

# 继续使用已有 Qt 客户端认识的令牌。禁止把任意类、样式和 URL 透传给客户端。
LAYOUT_TOKENS = frozenset("""
    grid grid-cols-1 md:grid-cols-2 md:grid-cols-3 flex flex-1 flex-col flex-wrap items-center
    justify-center justify-between border border-[var(--outline-variant)] text-center font-bold
    p-4 p-5 !p-5 p-6 gap-1.5 gap-2 gap-3 gap-4 w-6 h-6 h-16 mb-1 mb-2 mt-2 my-4 my-6 m-0
    rounded-lg rounded-xl rounded-2xl rounded-full text-xs text-sm text-lg
    bg-[var(--surface-container-low)] bg-[var(--surface-container)] bg-[var(--surface-container-high)]
    bg-[var(--primary)] text-[var(--on-primary)] text-[var(--primary)] text-[var(--on-surface)]
    text-[var(--on-surface-variant)]
""".split())

_VARIANTS = {
    "Button": ("filled", "outlined", "elevated", "tonal", "text"),
    "Card": ("filled", "outlined", "elevated"),
    "Skeleton": ("circle", "text", "rect"),
    "TextField": ("filled", "outlined"),
}


def _selection(value):
    return type(value) in (int, float) or isinstance(value, str) and value.strip()


def _options(values):
    if not isinstance(values, list) or not values:
        return
    result = []
    for item in values:
        if not isinstance(item, dict) or not _selection(item.get("value")):
            return
        if not isinstance(item.get("label"), str) or not item["label"].strip():
            return
        option = {"label": item["label"], "value": item["value"]}
        if isinstance(item.get("disabled"), bool):
            option["disabled"] = item["disabled"]
        result.append(option)
    return result


def normalized(kind, key, value, directory):
    """返回可写入 JSON 的单个属性。空字典表示属性不能传给原生控件。"""
    if key == "href":
        return link_style({"href": value}, directory) if isinstance(value, str) else {}
    if key == "variant":
        valid = value in _VARIANTS[kind]
    elif key in ("items", "options"):
        value = _options(value)
        valid = bool(value)
    elif key in ("values", "checkedValues"):
        valid = isinstance(value, list) and all(_selection(item) for item in value)
    elif key == "value" and kind in ("Chips", "SegmentedButton"):
        valid = _selection(value)
    elif key == "checked":
        valid = isinstance(value, bool) or (kind == "Checkbox" and value is None)
    elif key in ("disabled", "full", "multiple", "icons", "triState", "hideLabel", "contained", "showStop"):
        valid = isinstance(value, bool)
    elif key == "size" and kind == "AccentBar":
        valid = value in ("small", "medium", "large")
    elif key == "size":
        valid = type(value) is int and 1 <= value <= 1024
    elif key in ("width", "height", "radius"):
        valid = (type(value) is int and 0 <= value <= 4096 or isinstance(value, str)
                 and re.fullmatch(r"\d{1,3}(?:\.\d{1,4})?(?:%|rem)", value))
    elif key == "progress":
        valid = type(value) in (float, int) and 0 <= value <= 1
    elif key == "strokeCap":
        valid = value in ("butt", "round")
    elif key == "gapSize":
        valid = type(value) in (float, int) and 0 <= value <= 100
    elif key == "indeterminate":
        valid = value in ("single", "double")
    elif kind == "Slider" and key != "label":
        valid = type(value) is int and abs(value) <= 1_000_000 and (key != "step" or value > 0)
    else:
        valid = isinstance(value, str)
    return {key: value} if valid else {}
