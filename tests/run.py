"""从一个入口运行站点、编辑器、桌面和两种 WASM 的回归测试。用 --only 单独运行一组。"""
import argparse
from contextlib import contextmanager
import hashlib
import json
import logging
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from threading import Thread

ROOT = Path(__file__).resolve().parents[1]
SERVER = ROOT / "run/server"
WWW = SERVER / "www"
GROUPS = ("generator", "editor", "desktop", "singlethread", "multithread")
sys.path.insert(0, str(SERVER))


def run(*args, cwd=ROOT, timeout=None):
    print("+", *args, flush=True)
    subprocess.run(args, cwd=cwd, check=True, timeout=timeout)


def generator():
    # 使用与本机发布完全相同的 Python、原稿与依赖，不写入站点。
    run(sys.executable, "-B", "-m", "unittest", "discover", "-s", "tests", cwd=SERVER)
    run(sys.executable, "-B", "-m", "generator.build", "--check", "--strict-markdown", cwd=SERVER)


def editor():
    from PIL import Image
    from PySide6.QtWidgets import QApplication, QLabel, QListWidget, QPlainTextEdit
    from config_editor import Editor, Form, Review
    from generator.config import SECTIONS, SOURCE, load_config
    from generator.file_plan import write_files
    from generator.posts import split_post
    from post_editor import PostDialog, PostManager

    app = QApplication(["editor-test", "-platform", "offscreen"])
    with TemporaryDirectory() as tmp:
        source = Path(tmp) / "content"
        shutil.copytree(SOURCE / "config", source / "config")
        window = Editor(source, Path(tmp) / "www")
        # 删除旧照片与相册详情的操作都用 None 表示，仅 JSON 需要生成文本差异。
        image = window.output / "Images/albums/old-640.webp"
        detail = window.output / "config/albums/old.json"
        image.parent.mkdir(parents=True)
        detail.parent.mkdir(parents=True)
        Image.new("RGB", (10, 10)).save(image)
        detail.write_text('{"id":"old"}', encoding="utf8")
        review = Review(window, {image: None, detail: None}, "检查相册删除", "生成")
        preview = review.findChild(QPlainTextEdit)
        assert preview.toPlainText() == f"{image.name}  {image.stat().st_size} bytes"
        review.findChild(QListWidget).setCurrentRow(1)
        assert '-{"id":"old"}' in preview.toPlainText()
        assert image.exists() and detail.exists()
        review.close()
        draft = window.draft()
        assert draft == load_config(source), "配置在表单往返过程中发生变化"
        # 列表默认只保留字典，打开单项编辑器后才能检测评分精度和状态键的丢失。
        fields = SECTIONS["anime"][1]["items"].item
        for item in draft["anime"]["items"]:
            assert Form(fields, item, WWW).read() == item, "编辑番剧时字段发生变化"
        new_item = Form(fields, {}, WWW)
        new_item.inputs["rating"].setValue(9.8)
        new_item.inputs["status"].setCurrentText("搁置")
        assert new_item.read()["rating"] == 9.8 and new_item.read()["status"] == "onHold"
        for name in ("timeline", "projects", "devices", "games", "skills"):
            for key in ("categories", "items"):
                for row in draft[name][key]:
                    assert Form(SECTIONS[name][1][key].item, row, WWW).read() == row, f"编辑 {name} 时字段发生变化"
        game = Form(SECTIONS["games"][1]["items"].item, {}, WWW)
        assert game.read()["rating"] is None and game.read()["hours"] is None
        game.inputs["hours"].setValue(0)
        game.inputs["rating"].setValue(4.5)
        assert game.read()["hours"] == 0 and game.read()["rating"] == 4.5
        # 罗盘有两层列表。分别打开分组和站点，检查图标选项与本地图片路径能否还原。
        groups = window.forms["compass"].inputs["groups"]
        fields = groups.field.item
        for i, group in enumerate(draft["compass"]["groups"]):
            assert group["name"] in groups.view.item(i).text(), "罗盘分组名称未显示"
            assert Form(fields, group, WWW).read() == group, "编辑罗盘分组时字段发生变化"
            for entry in group["entries"]:
                assert Form(fields["entries"].item, entry, WWW).read() == entry, "编辑站点时字段发生变化"
        manager = window.findChild(PostManager)
        protected = Path(tmp) / "protected.md"
        protected.write_text("---\npassword: 0\n---\nPrivate", encoding="utf8")
        locked = PostDialog(manager, protected, importing=True)
        assert any("不发布正文" in label.text() for label in locked.findChildren(QLabel))
        assert locked.metadata()["password"] == 0
        original = Path(tmp) / "demo.md"
        body = "# 测试文章\n\n![图](cover.png)\n"
        original.write_text(body, encoding="utf8")
        Image.new("RGB", (4, 4)).save(original.with_name("cover.png"))
        dialog = PostDialog(manager, original, importing=True)
        dialog.tags.setText("甲，乙,甲")
        target, files, skipped = dialog.plan()
        assert not skipped and target == source / "posts/demo/index.md"
        assert set(files) == {target, source / "post-assets/demo/cover.png"}
        assert not target.exists(), "预览应仅读取文件"
        write_files(files)
        meta, content = split_post(target.read_text(encoding="utf8"))
        assert meta["draft"] and meta["title"] == "测试文章" and meta["tags"] == ["甲", "乙"]
        assert content == body == original.read_text(encoding="utf8")
        manager.refresh()
        assert manager.items.count() == 1 and "草稿" in manager.items.item(0).text()
        try:
            dialog.plan()
        except ValueError:
            pass
        else:
            raise AssertionError("导入时未拒绝重复的文章标识")
        window.close()
    app.quit()


def build(preset):
    options = ["-DSHIRONE_BUILD_TESTS=ON"] if preset == "desktop-msvc" else []
    run("cmake", "--preset", preset, *options)
    run("cmake", "--build", "build/" + preset, "--parallel", os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL", "4"))


@contextmanager
def site(variant):
    # 当前套件直接检查真实发布目录。另一套使用相同的 CMake 部署规则，只在临时副本切换。
    current = json.loads((WWW / "wasm-build.json").read_text(encoding="utf8"))
    if current["variant"] == variant:
        yield WWW
        return
    with TemporaryDirectory() as tmp:
        root = Path(tmp) / "www"
        shutil.copytree(WWW, root, ignore=shutil.ignore_patterns("Shirone-Qt-*.wasm", "Shirone-Qt-*.js"))
        run("cmake", f"-DINPUT_DIR={WWW}", f"-DDEPLOY_DIR={root}", f"-DVARIANT={variant}",
            "-P", "cmake/DeployWasm.cmake")
        yield root


def check_deployment(app, variant):
    client = app.test_client()
    manifest = client.get("/wasm-build.json").get_json()
    stem = f"Shirone-Qt-{variant}"
    assert manifest["variant"] == variant and manifest["stem"] == stem
    for ext, mime in [("wasm", "application/wasm"), ("js", "text/javascript")]:
        with client.get(f"/{stem}.{ext}") as response:
            assert response.status_code == 200 and response.mimetype == mime
            data = response.get_data()
            assert hashlib.sha256(data).hexdigest() == manifest[f"{ext}_sha256"], f"{stem}.{ext} 与清单不一致"
            if ext == "wasm":
                assert manifest["wasm_bytes"] == len(data), "WASM 文件大小与下载进度清单不一致"
                assert data[:8] == b"\0asm\1\0\0\0"
    configs = ("about albums announcement anime archive banner calendar categories compass devices display fonts "
               "footer friends games home_text moments music post_list posts profile projects series sidebar skills "
               "stats tags timeline top_bar").split()
    startup = client.get("/startup.json").get_json()
    fonts = client.get("/config/fonts.json").get_json()["files"]
    expected_configs = sorted(f"config/{name}.json" for name in configs)
    assert sorted(item["path"] for item in startup["configs"]) == expected_configs, \
        "启动清单应恰好包含顶层配置，文章正文和相册详情按需加载"
    assert [item["path"] for item in startup["fonts"]] == list(dict.fromkeys(fonts))
    for item in startup["configs"] + startup["fonts"]:
        path = item["path"]
        if path.startswith(("https://", "http://")):
            continue
        with client.get("/" + path) as response:
            assert response.status_code == 200, path
            data = response.get_data()
            assert len(data) == item["size"], path
            assert hashlib.sha256(data).hexdigest()[:12] == item["version"], path
    paths = ["/", "/player.html", "/qtloader.js", "/wasm-build.json", "/startup.js", "/startup.json"]
    for path in paths + [f"/config/{name}.json" for name in configs]:
        with client.head(path) as response:
            assert response.status_code == 200 and response.content_length > 0, path
            headers = response.headers
            assert headers["Cross-Origin-Opener-Policy"] == "same-origin"
            assert headers["Cross-Origin-Resource-Policy"] == "same-origin"
            single_html = variant == "singlethread" and response.mimetype == "text/html"
            assert headers.get("Cross-Origin-Embedder-Policy") == (None if single_html else "require-corp"), path
    with client.get("/Images/Posts/markdown-gallery/countdown.mp4", headers={"Range": "bytes=4-7"}) as video:
        assert video.status_code == 206 and video.get_data() == b"ftyp", "视频分段读取失败"
    assert client.get("/content/config/site.json").status_code == 404


def browser(variant):
    from preview import create_app
    from werkzeug.serving import make_server

    logging.getLogger("werkzeug").setLevel(logging.ERROR)
    with site(variant) as root:
        app = create_app(root)
        check_deployment(app, variant)
        with make_server("127.0.0.1", 0, app, threaded=True) as server:
            thread = Thread(target=server.serve_forever, daemon=True)
            thread.start()
            try:
                run("node", "tests/wasm.mjs", f"http://127.0.0.1:{server.server_port}/", variant, timeout=180)
            finally:
                server.shutdown()
                thread.join()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--only", choices=GROUPS, help="默认依次检查所有模块")
    parser.add_argument("--build", action="store_true", help="测试前按本机 CMake 预设配置并构建所选套件")
    args = parser.parse_args()
    if not __debug__:
        parser.error("测试依赖断言，请去掉 Python 的 -O 选项")
    os.environ["PYTHONDONTWRITEBYTECODE"] = "1"
    sys.dont_write_bytecode = True
    groups = [args.only] if args.only else GROUPS
    for group in groups:
        print(f"\n[{group}]", flush=True)
        if group == "generator":
            generator()
        elif group == "editor":
            editor()
        elif group == "desktop":
            if args.build:
                build("desktop-msvc")
            run("ctest", "--test-dir", "build/desktop-msvc", "--output-on-failure", "--no-tests=error")
        else:
            if args.build:
                build("wasm-" + group)
            browser(group)
    print(f"\n通过 {len(groups)} 组检查")


if __name__ == "__main__":
    main()
