"""正文遍历和批量排版。失败的任务返回空结果，调用方保留原始内容。"""
from itertools import repeat
import json
import subprocess


def article_nodes(value, match=None):
    """按原顺序遍历正文对象。指定筛选条件时，命中的节点作为整体处理。"""
    if isinstance(value, dict):
        if match is None:
            yield value
        elif match(value):
            yield value
            return
        value = value.values()
    elif not isinstance(value, list):
        return
    for child in value:
        yield from article_nodes(child, match)


def run_node(script, tasks, *, timeout):
    return subprocess.run(["node", str(script)], input=json.dumps(tasks).encode(),
                          capture_output=True, check=True, timeout=timeout).stdout


def batches(tasks, render, *, limit=128):
    """限制单批大小，进程不可用时不对剩余批次反复启动。"""
    for start in range(0, len(tasks), limit):
        group = tasks[start:start + limit]
        try:
            results = render(group)
            if not isinstance(results, list) or len(results) != len(group):
                raise ValueError("排版结果数量不符")
        except (OSError, subprocess.SubprocessError, ValueError, RecursionError):
            yield from repeat(None, len(tasks) - start)
            return
        for result in results:
            yield result if isinstance(result, dict) else None
