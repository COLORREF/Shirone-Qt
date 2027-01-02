"""配置编辑器和命令行共用文件计划。每个目标路径对应文本、二进制内容、原件复制或删除（None）。"""
import difflib
import hashlib
from dataclasses import dataclass
from pathlib import Path
from tempfile import NamedTemporaryFile
from urllib.parse import quote


@dataclass(frozen=True)
class FileCopy:
    """只保留预览时的路径和摘要。暂存时复核实际复制的内容，再替换站点文件。"""
    source: Path
    size: int
    digest: str

    @classmethod
    def scan(cls, stream, destination=None):
        digest = hashlib.sha256()
        size = 0
        while chunk := stream.read(1024 * 1024):
            digest.update(chunk)
            size += len(chunk)
            if destination is not None:
                destination.write(chunk)
        return cls(Path(stream.name), size, digest.hexdigest())

    def matches(self, path):
        if path.stat().st_size != self.size:
            return False
        with path.open("rb") as stream:
            return self.scan(stream).digest == self.digest

    def stage(self, destination):
        with self.source.open("rb") as stream:
            if self.scan(stream, destination) != self:
                raise ValueError(f"原文件已变更，请重新预览：{self.source}")


def public_file(path, output):
    """将公开目录中的原始文件名编码成带版本的地址，流式计算大文件的摘要。"""
    root = output.resolve()
    target = (root / path.lstrip("/")).resolve()
    if not target.is_relative_to(root):
        raise ValueError(f"资源路径越界: {path}")
    if not target.is_file():
        return None
    with target.open("rb") as stream:
        version = FileCopy.scan(stream).digest[:12]
    return quote(target.relative_to(root).as_posix()) + "?v=" + version


def changed_files(plan):
    # 启动清单按实际发布的 UTF-8 字节计算大小和版本，不能忽略这些配置的 CRLF 差异。
    startup_dirs = {path.parent / "config" for path in plan if path.name == "startup.json"}

    def changed(path, value):
        if value is None:
            return path.exists()
        if not path.exists():
            return True
        if isinstance(value, FileCopy):
            return not value.matches(path)
        if isinstance(value, str) and path.parent in startup_dirs:
            return path.read_bytes() != value.encode("utf-8")
        current = path.read_bytes() if isinstance(value, bytes) else path.read_text(encoding="utf-8")
        return current != value

    return {path: value for path, value in plan.items() if changed(path, value)}


def preview_text(path, value, changed):
    """文本显示差异，图片只显示大小。删除项没有新内容，按可预览的文本格式识别。"""
    if isinstance(value, FileCopy):
        return f"{path.name}  {value.size} bytes"
    if isinstance(value, bytes):
        return f"{path.name}  {len(value)} bytes"
    text = value or ""
    if not changed or not path.exists():
        return text
    if value is None and path.suffix.lower() not in (".json", ".html", ".md", ".mdx"):
        return f"{path.name}  {path.stat().st_size} bytes"
    old = path.read_text(encoding="utf-8")
    if value is not None and old == text:
        return f"{path.name}  统一换行符为 LF"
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
                if isinstance(value, FileCopy):
                    value.stage(tmp)
                else:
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
