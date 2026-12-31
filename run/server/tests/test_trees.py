import tempfile
import unittest
from pathlib import Path

from generator.article import Article
from generator.code_blocks import highlight_code
from generator.posts import split_post


def render(source, root=None):
    return Article(lambda url: {"url": url}, None, tree_root=root).parse(source)["blocks"]


class TreeBlocks(unittest.TestCase):
    def test_list(self):
        tree, = render(""":::file-tree{title="Demo"}
- src
  - icons/
    - ++ **test.svg** # newly added
    - -- gone.ts # removed
- empty/
:::""")
        self.assertEqual((tree["type"], tree["title"]), ("file-tree", "Demo"))
        src, empty = tree["items"]
        self.assertNotIn("closed", src)
        self.assertEqual(empty, {"name": "empty", "closed": True, "items": []})
        icons, = src["items"]
        self.assertTrue(icons["closed"])
        added, removed = icons["items"]
        self.assertEqual(added, {"name": "test.svg", "status": "added", "bold": True, "comment": "newly added"})
        self.assertEqual(removed, {"name": "gone.ts", "status": "deleted", "comment": "removed"})

    def test_terminal(self):
        for source in ("dist\n├── folder/\n│   └── file.css\n└── favicon.svg",
                       "dist\n+---folder/\n|   \\---file.css\n\\---favicon.svg",
                       "dist\n|-- folder/\n|   `-- file.css\n`-- favicon.svg"):
            with self.subTest(source=source):
                tree, = render('```file-tree title="dist" icon="simple"\n' + source + '\n```')
                self.assertEqual(tree["icon"], "simple")
                folder, logo = tree["items"][0]["items"]
                self.assertTrue(folder["closed"])
                self.assertEqual(folder["items"], [{"name": "file.css"}])
                self.assertEqual(logo["name"], "favicon.svg")

    def test_precedence_and_grouping(self):
        for spec, index in (("", 1), ('entry="a.js"', 0), ('entry="src/style.css"', 2), ('entry="unknown"', 0)):
            tree, = render(f""":::code-tree{{height="22.5rem" {spec}}}
```js title="./src/a.js"
const a = 1;
```

```json title="package.json" :active
{{}}
```

```css file="src/style.css"
/* hello */
```
:::""")
            self.assertEqual((tree["height"], tree["unit"]), (22.5, "rem"))
            self.assertEqual(tree["selected"], index)
            self.assertEqual(tree["items"][0]["items"], [{"name": "a.js", "file": 0},
                                                         {"name": "style.css", "file": 2}])

    def test_directory(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            project = root / "demo"
            for name in (".hidden", "node_modules", "dist", "lib"):
                sub = project / name
                sub.mkdir(parents=True)
                (sub / "file.ts").write_text("export const number = 10;", encoding="utf8")
            (project / "README.md").write_text("# Docs", encoding="utf8")
            (project / ".env").write_text("hidden", encoding="utf8")
            (project / "data").write_bytes(b"not\x00text")
            (project / "binary").write_bytes(b"\xff\xff")
            (project / "too_long").write_bytes(b"z" * (256 * 1024 + 1))
            for expr in ('@[code-tree entry="README.md"](/demo)', '[@code-tree entry="README.md"](demo)',
                         '::code-tree{dir="demo" entry="README.md"}',
                         ':::code-tree{dir="./demo" entry="README.md"}\n:::'):
                with self.subTest(expr=expr):
                    tree, = render(expr, root)
                    self.assertEqual(tree["selected"], 1)
                    first, second = tree["files"]
                    self.assertEqual(first["language"], "typescript")
                    self.assertEqual(first["meta"], 'title="lib/file.ts"')
                    self.assertEqual(second["code"], "# Docs")
            self.assertEqual(render("@[code-tree](/demo)")[0]["spans"], [{"text": "〔代码目录不可用〕"}])

    def test_no_escape_or_example_import(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for path in ("../", "../../config", "demo/../", ".hidden", "missing"):
                parser = Article(None, None, tree_root=root)
                before, placeholder, after = parser.parse(f"A\n\n@[code-tree]({path})\n\nB")["blocks"]
                self.assertEqual([b["spans"][0]["text"] for b in (before, placeholder, after)],
                                 ["A", "〔代码目录不可用〕", "B"])
                code = "MD_TREE_MISSING" if path == "missing" else "MD_TREE_DENIED"
                self.assertEqual(parser.diagnostics[0].code, code)
            blocks = render("```md\n@[code-tree](../)\n```\n\nSee @[code-tree](../) for details", root)
            self.assertEqual([b["type"] for b in blocks], ["code", "paragraph"])

    def test_demo_highlighting(self):
        content = Path(__file__).resolve().parents[1] / "content"
        source = (content / "posts" / "markdown-enhancements.md").read_text(encoding="utf8")
        trees = [b for b in render(split_post(source)[1], content / "code-trees") if b["type"].endswith("-tree")]
        self.assertEqual([b["type"] for b in trees], ["file-tree", "file-tree", "code-tree", "code-tree"])
        highlight_code(trees)
        for tree, name in zip(trees[2:], ("src/Button.svelte", "siteConfig.ts")):
            file = tree["files"][tree["selected"]]
            self.assertEqual(file["title"], name)
            self.assertTrue(any(len(s.get("fg", [])) == 2 for line in file["lines"] for s in line["spans"]))
