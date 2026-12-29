"""本机静态预览。只读取 www，支持 Qt WebAssembly 多线程。"""
import argparse
import json
from pathlib import Path

from flask import Flask, abort, send_from_directory

WWW = Path(__file__).resolve().parent / "www"
MIME_TYPES = {".wasm": "application/wasm", ".js": "text/javascript", ".json": "application/json"}


def create_app(root=WWW):
    root = root.resolve()
    app = Flask(__name__, static_folder=None)

    def single_thread_page(response):
        if response.mimetype != "text/html":
            return False
        # 两个预设共用发布目录，运行期间也可切换。不缓存当前构建类型。
        try:
            build = json.loads((root / "wasm-build.json").read_text(encoding="utf-8"))
        except (FileNotFoundError, json.JSONDecodeError):
            return False
        return build.get("variant") == "singlethread"

    @app.after_request
    def isolation_headers(response):
        response.headers["Cross-Origin-Opener-Policy"] = "same-origin"
        # 单线程不需要 SharedArrayBuffer，允许没有 credentialless iframe 的浏览器嵌入平台页。
        if not single_thread_page(response):
            response.headers["Cross-Origin-Embedder-Policy"] = "require-corp"
        response.headers["Cross-Origin-Resource-Policy"] = "same-origin"
        return response

    @app.get("/.well-known/<path:probe>")
    def browser_probe(probe):
        return "", 204

    @app.get("/")
    @app.get("/<path:path>")
    def public_file(path="index.html"):
        # 限制符号链接和 Windows 目录联接的实际目标。
        target = (root / path).resolve()
        if not target.is_relative_to(root):
            abort(404)
        return send_from_directory(root, path, mimetype=MIME_TYPES.get(target.suffix.lower()))

    return app


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8000)
    args = parser.parse_args()
    create_app().run(host="127.0.0.1", port=args.port, debug=False, use_reloader=False)
