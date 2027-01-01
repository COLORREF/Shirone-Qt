"""Shirone 15242f7 的 23 项稳定扩展、34 种写法。只验证解析语义，运行时不读参考仓库。"""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from generator.article import Article
from generator.extensions import EXTENSIONS


# 按上游 forms 顺序列出。注解的引用与定义必须配对解析，字段组里的换行使用实际换行符。
EXAMPLES = {
    "abbreviation": ("*[SSR]: Server-Side Rendering\n\nSSR 输出可直接阅读。",),
    "acfun": ('::acfun{acid="ac48649632" title="AcFun video"}',),
    "admonition": (
        ":::tip[提示]\n正文\n:::",
        "::: warning 部署前检查\n正文\n:::",
        "> [!NOTE]\n> 正文",
    ),
    "artplayer": ('::artplayer{src="/videos/example.mp4" title="Example video"}',),
    "audio-reader": (':audio-reader[Pronunciation sample]{src="/assets/music/url/cl.mp3"}',),
    "bilibili": ('::bilibili{bvid="BV1fK4y1s7Qf" title="Bilibili video" p=1}',),
    "code-tree": (
        ':::code-tree{title="组件示例" height="420px" entry="Button.svelte"}\n'
        '```svelte title="Button.svelte"\n<button>Click</button>\n```\n:::',
        '@[code-tree title="站点配置" entry="siteConfig.ts"](/src/config)',
    ),
    "collapse-panels": (
        "::: collapse accordion\n- :+ 标题\n\n  面板正文\n:::",
        ":::collapse{expand=true}\n- 标题\n\n  面板正文\n:::",
    ),
    "content-annotation": ("Astro 使用孤岛架构 [+islands]。", "[+islands]:\n  孤岛是由静态 HTML 包围的交互组件。"),
    "expressive-code": ('```js title="app.js" ins={2} collapse={4-8} showLineNumbers\nconst app = true\n```',),
    "fields": (":::: field-group\n\n::: field title\n@type string\n@optional\n\nDescription.\n:::\n\n::::",),
    "file-tree": (
        ':::file-tree{title="src"}\n- src/\n  - index.ts\n:::',
        '```file-tree title="dist" icon="simple"\ndist\n└── index.html\n```',
    ),
    "github-card": ('::github{repo="LyraVoid/Shirone"}',),
    "image-grid": (':::grid{columns="3" aspect="16/9" fit="cover"}\n![说明](./one.webp)\n![说明](./two.webp)\n:::',),
    "image-presentation": ('![架构图 w-60%](./architecture.webp "处理流程")',),
    "include": (
        "<!-- @include: ../snippets/example.md -->",
        "<!-- @include: ../snippets/example.md{2-6} -->",
        "<!-- @include: ../snippets/example.md#public-api -->",
    ),
    "marker": ("使用 ==主题主色强调== 标记核心结论。", "==需要修正的条件=={.error}"),
    "math": (r"Euler: $e^{i\pi}+1=0$", "$$\nE = mc^2\n$$"),
    "mermaid": ("```mermaid\nflowchart LR\n  A --> B\n```",),
    "option-groups": ("::: tabs#runtime\n\n@tab Node.js#node\n\nNode 正文。\n\n@tab:active Bun#bun\n\nBun 正文。\n\n:::",),
    "spoiler": ("答案是 :spoiler[42]。",),
    "steps": (
        ':::steps{title="部署流程"}\n1. **准备环境**\n\n   克隆仓库并安装依赖。\n2. **启动服务**\n\n   运行构建并发布。\n:::',
        ":::steps[快速入门]\n1. 安装依赖\n2. 启动开发服务器\n:::",
    ),
    "youtube": ('::youtube{id="5gIf0_xpFPI" title="YouTube video"}',),
}


class ExtensionContract(unittest.TestCase):
    def test_registered_extensions(self):
        self.assertEqual(set(EXTENSIONS), set(EXAMPLES))
        self.assertEqual(len(EXAMPLES), 23)
        self.assertEqual(sum(map(len, EXAMPLES.values())), 34)

    @classmethod
    def setUpClass(cls):
        directory = TemporaryDirectory()
        cls.addClassCleanup(directory.cleanup)
        root = Path(directory.name)
        (root / "posts").mkdir()
        cls.snippets = root / "snippets"
        cls.snippets.mkdir()
        (cls.snippets / "example.md").write_text(
            "首行\n\n范围\n\n<!-- #region public-api -->\n**接口**\n<!-- #endregion -->\n\n尾行", encoding="utf8")
        cls.trees = root / "code-trees"
        config = cls.trees / "src/config"
        config.mkdir(parents=True)
        (config / "siteConfig.ts").write_text("export const demo = true", encoding="utf8")

    def parse(self, source):
        article = Article(lambda url: {"url": url}, self.snippets, tree_root=self.trees)
        blocks = article.parse(source)["blocks"]
        self.assertEqual(article.diagnostics, [], source)
        return blocks

    def one(self, name, kind, index=0):
        forms = EXAMPLES[name]
        source = "\n\n".join(forms) if name == "content-annotation" else forms[index]
        block, = self.parse(source)
        self.assertEqual(block["type"], kind, source)
        return block

    def test_abbreviation_and_annotation(self):
        term = self.one("abbreviation", "paragraph")["spans"][0]
        self.assertEqual(term, {"text": "SSR", "tooltip": "Server-Side Rendering", "abbr": True})
        ref = self.one("content-annotation", "paragraph")["spans"][1]
        self.assertEqual((ref["text"], ref["note"]["label"]), ("+", "islands"))
        self.assertEqual(ref["note"]["blocks"][0]["spans"], [{"text": "孤岛是由静态 HTML 包围的交互组件。"}])

    def test_markers_and_spoiler(self):
        self.assertEqual(self.one("marker", "paragraph")["spans"][1], {"text": "主题主色强调", "mark": "primary"})
        self.assertEqual(self.one("marker", "paragraph", 1)["spans"][0], {"text": "需要修正的条件", "mark": "error"})
        secret = self.one("spoiler", "paragraph")["spans"][1]
        self.assertEqual((secret["text"], secret["spoiler"]), ("42", True))
        self.assertGreater(secret["spoilerId"], 0)

    def test_includes(self):
        expected = [["首行", "范围", "接口", "尾行"], ["范围", "接口"], ["接口"]]
        for form, labels in zip(EXAMPLES["include"], expected, strict=True):
            with self.subTest(source=form):
                spans = [block["spans"][0] for block in self.parse(form)]
                self.assertEqual([span["text"] for span in spans], labels)
                self.assertIn({"bold": True, "text": "接口"}, spans)

    def test_admonitions(self):
        for index, expected in enumerate([("tip", "提示"), ("warning", "部署前检查"), ("note", "")]):
            with self.subTest(form=index):
                block = self.one("admonition", "admonition", index)
                self.assertEqual((block["kind"], block["title"]), expected)
                self.assertEqual(block["blocks"][0]["spans"], [{"text": "正文"}])

    def test_collapsible_panels(self):
        for index, accordion in enumerate([True, False]):
            with self.subTest(form=index):
                block = self.one("collapse-panels", "collapse", index)
                self.assertEqual(block["accordion"], accordion)
                panel, = block["items"]
                self.assertEqual((panel["kind"], panel["title"], panel["open"]), ("details", "标题", True))
                self.assertEqual(panel["blocks"][0]["spans"], [{"text": "面板正文"}])

    def test_tab_group(self):
        tabs = self.one("option-groups", "tabs")
        self.assertEqual(tabs["id"], "runtime")
        self.assertEqual([(item["title"], item["value"], item["open"], item["blocks"][0]["spans"][0]["text"])
                          for item in tabs["items"]],
                         [("Node.js", "node", False, "Node 正文。"), ("Bun", "bun", True, "Bun 正文。")])

    def test_steps(self):
        for index, (title, labels) in enumerate([("部署流程", ["准备环境", "启动服务"]),
                                                 ("快速入门", ["安装依赖", "启动开发服务器"])]):
            with self.subTest(form=index):
                block = self.one("steps", "list", index)
                self.assertTrue(block["steps"] and block["ordered"])
                self.assertEqual((block["title"], block["start"]), (title, 1))
                self.assertEqual([item["blocks"][0]["spans"][0]["text"] for item in block["items"]], labels)

    def test_fields(self):
        field, = self.one("fields", "field-group")["blocks"]
        self.assertEqual((field["type"], field["name"], field["value_type"], field["status"]),
                         ("field", "title", "string", "optional"))
        self.assertEqual(field["blocks"][0]["spans"], [{"text": "Description."}])

    def test_file_trees(self):
        for index, (title, icon, file) in enumerate([("src", "colored", "index.ts"), ("dist", "simple", "index.html")]):
            with self.subTest(form=index):
                tree = self.one("file-tree", "file-tree", index)
                root, = tree["items"]
                self.assertEqual((tree["title"], tree["icon"], root["name"]), (title, icon, title))
                self.assertEqual(root["items"], [{"name": file}])

    def test_code_trees(self):
        inline = self.one("code-tree", "code-tree")
        self.assertEqual((inline["height"], inline["unit"]), (420, "px"))
        directory = self.one("code-tree", "code-tree", 1)
        for tree, name, language, source in [
            (inline, "Button.svelte", "svelte", "<button>Click</button>\n"),
            (directory, "siteConfig.ts", "typescript", "export const demo = true"),
        ]:
            with self.subTest(file=name):
                self.assertEqual(tree["items"], [{"name": name, "file": tree["selected"]}])
                code = tree["files"][tree["selected"]]
                self.assertEqual((code["type"], code["language"], code["code"]), ("code", language, source))

    def test_code_and_diagrams(self):
        code = self.one("expressive-code", "code")
        self.assertEqual((code["language"], code["code"]), ("js", "const app = true\n"))
        self.assertEqual(code["meta"], 'title="app.js" ins={2} collapse={4-8} showLineNumbers')
        self.assertEqual(self.one("mermaid", "diagram")["mermaid"], "flowchart LR\n  A --> B\n")

    def test_math(self):
        self.assertEqual(self.one("math", "paragraph")["spans"][1], {"text": r"e^{i\pi}+1=0", "formula": True})
        formula = self.one("math", "equation", 1)
        self.assertEqual((formula["formula"], formula["text"]), (True, "E = mc^2"))

    def test_images(self):
        grid = self.one("image-grid", "grid")
        self.assertEqual((grid["columns"], grid["aspect"], grid["fit"]), (3, 16 / 9, "cover"))
        self.assertEqual([item["url"] for item in grid["images"]], ["./one.webp", "./two.webp"])
        image = self.one("image-presentation", "image")
        self.assertEqual((image["url"], image["alt"], image["title"], image["percent"]),
                         ("./architecture.webp", "架构图", "处理流程", 60))

    def test_repository_and_audio(self):
        self.assertEqual(self.one("github-card", "github")["repo"], "LyraVoid/Shirone")
        audio, = self.one("audio-reader", "paragraph")["spans"]
        self.assertEqual((audio["audio"], audio["text"], audio["href"]),
                         (True, "Pronunciation sample", "/assets/music/url/cl.mp3"))

    def test_video_sources(self):
        for provider, title, href, source in [
            ("acfun", "AcFun video", "https://www.acfun.cn/v/ac48649632", "https://www.acfun.cn/player/ac48649632"),
            ("artplayer", "Example video", "/videos/example.mp4", "/videos/example.mp4"),
            ("bilibili", "Bilibili video", "https://www.bilibili.com/video/BV1fK4y1s7Qf?p=1",
             "https://player.bilibili.com/player.html?bvid=BV1fK4y1s7Qf&p=1"),
            ("youtube", "YouTube video", "https://www.youtube.com/watch?v=5gIf0_xpFPI",
             "https://www.youtube-nocookie.com/embed/5gIf0_xpFPI"),
        ]:
            with self.subTest(provider=provider):
                video = self.one(provider, "video")
                self.assertEqual((video["provider"], video["title"], video["href"]), (provider, title, href))
                self.assertTrue(video["src"].startswith(source))
                self.assertEqual(video["preload"], "none")
                self.assertNotIn("poster", video)

    def test_artplayer_poster(self):
        video, = self.parse('::artplayer{src="/clip.mp4" title="短片" poster="./封面.webp" preload="auto"}')
        self.assertEqual((video["poster"], video["src"], video["preload"]), ("./封面.webp", "/clip.mp4", "auto"))
        article = Article(None, None)
        video, = article.parse('::artplayer{src="/clip.mp4" title="短片" poster="javascript:bad"}')["blocks"]
        self.assertNotIn("poster", video)
        self.assertEqual(video["src"], "/clip.mp4")
        self.assertEqual([d.code for d in article.diagnostics], ["MD_VIDEO_POSTER"])
        video, = article.parse('::artplayer{src="/clip.mp4?v=1" title="短片" poster="/clip.mp4"}')["blocks"]
        self.assertNotIn("poster", video)

    def test_platform_video_ignores_poster(self):
        article = Article(None, None)
        video, = article.parse('::youtube{id="5gIf0_xpFPI" title="短片" poster="/image.png"}')["blocks"]
        self.assertEqual(video["provider"], "youtube")
        self.assertNotIn("poster", video)
        self.assertEqual([d.code for d in article.diagnostics], ["MD_DIRECTIVE_ATTRIBUTE"])
