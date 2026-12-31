"""可选排版进程的公共边界。失败的任务返回空结果，调用方保留原始内容。"""
import subprocess


def batches(tasks, render, *, limit=128):
    """限制单批大小，进程不可用时不对剩余批次反复启动。"""
    stopped = False
    for start in range(0, len(tasks), limit):
        group = tasks[start:start + limit]
        if not stopped:
            try:
                results = render(group)
                if not isinstance(results, list) or len(results) != len(group):
                    raise ValueError("排版结果数量不符")
            except (OSError, subprocess.SubprocessError, ValueError, RecursionError):
                stopped = True
        if stopped:
            yield from [None] * len(group)
        else:
            for result in results:
                yield result if isinstance(result, dict) else None
