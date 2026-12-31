from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from generator.article import Article
from generator.includes import expand_includes


class Repairs(unittest.TestCase):
    def test_emphasis(self):
        spans = Article(None, None).parse("这是**（举例）**文字和*《斜体》*及~~《删除》~~内容")["blocks"][0]["spans"]
        self.assertEqual([s for s in spans if len(s) > 1], [
            dict(text="（举例）", bold=True), dict(text="《斜体》", italic=True),
            dict(text="《删除》", strike=True)])
        text = Article(None, None).parse(r"foo_bar_baz `**（举例）**` \*《不匹配》\*")["blocks"][0]["spans"]
        self.assertFalse(any("bold" in s or "italic" in s for s in text))

    def test_include(self):
        with TemporaryDirectory() as temp:
            root = Path(temp)
            snippets = root / "snippets"
            snippets.mkdir()
            (root / "includes").mkdir()
            (root / "private.md").write_text("hidden",encoding="utf8")
            (snippets / "a.md").write_text("x\n<!-- @include: ../includes/b.txt#v1.0 -->\ny",encoding="utf8")
            (root / "includes/b.txt").write_text(
                "// region v1.0\n## Shared\n<!-- @include: ../snippets/a.md -->\n// endregion\nno",encoding="utf8")
            def expand(text):
                return expand_includes(text, snippets, "")
            self.assertEqual(expand("  <!-- @include: src/content/snippets/a.md{2-2} -->"),
                             "  ## Shared\n  〔引用片段不可用〕")
            self.assertEqual(expand("<!-- @include: ../snippets/a.md{-1} -->"),"x")
            self.assertEqual(expand("<!-- @include: snippets/a.md{3-} -->"),"y")
            for line in ("<!-- @include: snippets/../private.md -->","<!-- @include: snippets/a.md#missing -->",
                         "<!-- @include: snippets/a.md{3-1} -->"):
                self.assertEqual(expand(line), "〔引用片段不可用〕")
            example = "~~~\n<!-- @include: snippets/a.md -->\n~~~"
            self.assertEqual(expand(example), example)
    def test_collapse(self):
        def panels(spec):
            return Article(None,None).parse("::: collapse "+spec+"\n- **A**\n\n  one\n\n- :+ `B` with *style*\n\n  two\n\n- :- C\n\n  three\n:::")["blocks"][0]["items"]
        values=panels("accordion expand")
        self.assertEqual([v["open"] for v in values],[False, True, False])
        self.assertTrue(values[1]["spans"][0]["code"])
        self.assertTrue(values[1]["spans"][-1]["italic"])
        self.assertEqual([v["open"] for v in panels("{accordion=false expand=true}")],[True,True,False])

    def test_html(self):
        blocks = Article(None,None).parse('<a name="target"></a>\n\nx<sup>2</sup> H<sub>2</sub><ins>O</ins>\n\n<table><tr><th rowspan="0">A</th><th colspan="2">B</th></tr><tr><td>C</td><td>D</td></tr></table>')["blocks"]
        self.assertEqual(blocks[0],dict(type="anchor",id="target"))
        self.assertEqual([s.get("script") for s in blocks[1]["spans"] if s.get("script")], ["sup","sub"])
        self.assertTrue(blocks[1]["spans"][-1]["underline"])
        row1,row2=blocks[2]["rows"]
        self.assertEqual(row1[0]["rowspan"],2)
        self.assertEqual(row1[1]["colspan"],2)
        self.assertEqual(row1[2],None)
        self.assertEqual(row2[0],None)
        self.assertEqual(row2[1]["spans"][0]["text"],"C")

    def test_controls(self):
        a,=Article(None,None).parse(":spoiler[answer **bold**] :spoiler[second] API\n\n*[API]: First")["blocks"]
        spans=a["spans"]
        self.assertEqual(spans[0]["spoilerId"],spans[1]["spoilerId"])
        self.assertNotEqual(spans[0]["spoilerId"],spans[3]["spoilerId"])
        self.assertEqual(spans[-1]["tooltip"],"First")
        self.assertTrue(spans[-1]["abbr"])

    def test_inline_images(self):
        doc = Article(lambda s: dict(url=s, width=32,height=32), None).parse(
            'a ![alt](a.png) b\n\n## ![icon](b.png) Title\n\n| Photo |\n| --- |\n| ![img](c.png) |\n\n![alone](d.png)\n\n:::grid\n![a](a.png)\n![b](b.png)\n:::')
        p,h,t,i,g=doc["blocks"]
        self.assertEqual([b["type"] for b in (p,h,t,i,g)],["paragraph","heading","table","image","grid"])
        self.assertEqual(p["spans"][1]["alt"], "alt")
        self.assertEqual(h["spans"][0]["type"],"image")
        self.assertEqual(t["rows"][1][0][0]["url"],"c.png")
        self.assertEqual(len(g["images"]),2)

    def test_mermaid(self):
        for info in ("MeRMAID title=Example","mermaid   extra","MERMAID"):
            block=Article(None,None).parse("~~~"+info+"\ngraph LR\nA-->B\n~~~")["blocks"][0]
            self.assertEqual(block["type"],"diagram")
        self.assertEqual(Article(None,None).parse("~~~mermaid-not\nx\n~~~")["blocks"][0]["type"],"code")
