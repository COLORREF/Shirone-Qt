"""开发时运行：根据 JSON 文件名更新 Defs.h 中 ConfigId 枚举的成员。"""
from __future__ import annotations

import argparse
import json
import re
from pathlib import Path

BASE = Path(__file__).resolve().parent


def generate(directory: Path) -> str:
    entries = []
    for path in sorted(directory.glob("*.json")):
        if not re.fullmatch(r"[a-z][a-z0-9]*(?:_[a-z0-9]+)*", path.stem):
            raise ValueError(f"配置文件名应使用小写下划线格式：{path.name}")
        value = json.loads(path.read_text(encoding="utf-8"))
        if not isinstance(value, (dict, list)):
            raise ValueError(f"配置顶层应为对象或数组：{path.name}")
        entries.append(path.stem)
    if not entries:
        raise ValueError(f"未找到 JSON 配置：{directory}")
    enum = "\n".join(f"    {name}," for name in entries)
    return enum


def replace_enum(source: str, members: str) -> str:
    # 忽略注释、字符串和字符字面量中的伪声明及花括号，保留原始偏移。
    literals = re.compile(
        r'//[^\n]*|/\*.*?\*/|R"(?P<delimiter>[^ ()\\\t\r\n]{0,16})\(.*?\)(?P=delimiter)"'
        r'|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'',
        re.DOTALL,
    )
    code = literals.sub(lambda match: re.sub(r"[^\n]", " ", match.group()), source)
    declarations = list(re.finditer(
        r"\benum\s+class\s+ConfigId\b(?:\s*:\s*[\w: ]+)?\s*\{", code
    ))
    if len(declarations) != 1:
        raise ValueError("应找到唯一的 enum class ConfigId 定义")
    start = declarations[0].end()
    depth = 1
    end = start
    while end < len(code) and depth:
        depth += (code[end] == "{") - (code[end] == "}")
        end += 1
    if depth or not code[end:].lstrip().startswith(";"):
        raise ValueError("ConfigId 枚举定义不完整")
    # 只替换花括号内部，保留声明、命名空间、Qt 注册和其他枚举。
    indent = re.match(r"[ \t]*", source[source.rfind("\n", 0, declarations[0].start()) + 1:]).group()
    # 按成员名保留行尾用途说明，避免配置文件增删后注释错位。
    comments = {}
    for match in re.compile(r"(?m)^[ \t]*(\w+),").finditer(code, start, end - 1):
        note = re.match(r"[ \t]*//[^\n]*", source[match.end():])
        if note:
            comments[match[1]] = note[0]
    rows = [indent + line + comments.get(line.strip().rstrip(","), "") for line in members.splitlines()]
    body = "\n" + "\n".join(rows) + "\n" + indent
    return source[:start] + body + source[end - 1:]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, default=BASE / "www/config")
    parser.add_argument("--output", type=Path,
                        default=BASE.parents[1] / "src/Core/Defs.h")
    args = parser.parse_args()
    with args.output.open(encoding="utf-8", newline="") as file:
        source = file.read()
    newline = "\r\n" if "\r\n" in source else "\n"
    result = replace_enum(source.replace("\r\n", "\n"), generate(args.input))
    with args.output.open("w", encoding="utf-8", newline="") as file:
        file.write(result.replace("\n", newline))
    print(f"已更新 ConfigId 枚举 → {args.output}")
