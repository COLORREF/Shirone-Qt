"""配置编辑器和命令行共用文件计划。每个目标路径对应文本、二进制内容或删除操作（None）。"""
import difflib
from pathlib import Path
from tempfile import NamedTemporaryFile


def changed_files(plan):
    def changed(path, value):
        if value is None:
            return path.exists()
        if not path.exists():
            return True
        current = path.read_bytes() if isinstance(value, bytes) else path.read_text(encoding="utf-8")
        return current != value

    return {path: value for path, value in plan.items() if changed(path, value)}


def preview_text(path, value, changed):
    """文本显示差异，图片只显示大小。删除项没有新内容，按可预览的文本格式识别。"""
    if isinstance(value, bytes):
        return f"{path.name}  {len(value)} bytes"
    text = value or ""
    if not changed or not path.exists():
        return text
    if value is None and path.suffix.lower() not in (".json", ".html", ".md", ".mdx"):
        return f"{path.name}  {path.stat().st_size} bytes"
    old = path.read_text(encoding="utf-8")
    return "".join(difflib.unified_diff(old.splitlines(True), text.splitlines(True),
                                        fromfile="原文件", tofile="更新后"))


def write_files(plan):
    """同目录暂存后替换，避免读到半写入的 JSON。"""
    staged = {}
    try:
        for path, value in plan.items():
            if value is None:
                continue
            path.parent.mkdir(parents=True, exist_ok=True)
            with NamedTemporaryFile("wb", dir=path.parent, delete=False) as tmp:
                staged[path] = Path(tmp.name)
                tmp.write(value.encode() if isinstance(value, str) else value)
        for path, value in plan.items():
            if value is None:
                path.unlink(missing_ok=True)
                continue
            tmp = staged[path]
            if path.exists():
                tmp.chmod(path.stat().st_mode)
            else:
                tmp.chmod(0o644)
            tmp.replace(path)
    finally:
        for tmp in staged.values():
            tmp.unlink(missing_ok=True)
