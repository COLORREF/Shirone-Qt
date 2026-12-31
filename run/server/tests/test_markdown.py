"""基础 Markdown 与相邻扩展的解析边界，覆盖中文、排版语义和可见摘要。"""
import unittest

from generator.article import Article
from generator.markdown_text import summary_from_markdown


def blocks(source):
    parser = Article(lambda url: {"url": url}, None)
    result = parser.parse(source)["blocks"]
    if any(issue.code == "MD_INTERNAL" for issue in parser.diagnostics):
        raise AssertionError(parser.diagnostics)
    return result


class MarkdownTests(unittest.TestCase):
    def test_cjk_emphasis_and_literal_punctuation(self):
        paragraph, = blocks("这是**（举例）**文字和*《斜体》*及~~《删除》~~内容")
        self.assertEqual([s for s in paragraph["spans"] if len(s) > 1], [
            {"text": "（举例）", "bold": True}, {"text": "《斜体》", "italic": True},
            {"text": "《删除》", "strike": True}])
        paragraph, = blocks("分别介绍了**概念甲(A)**和**概念乙(B)**两种方案。请读**[例](#url)**说明或**看 `ABC`**内容。")
        self.assertEqual([s["text"] for s in paragraph["spans"] if s.get("bold")],
                         ["概念甲(A)", "概念乙(B)", "例", "看 ", "ABC"])
        paragraph, = blocks(r"foo_bar_baz a*(b)*c \*\*术语(A)\*\* 2 * (3 + 4) * 5 `**（举例）**` \*《不匹配》\*")
        self.assertFalse(any(s.keys() - {"text", "code"} for s in paragraph["spans"]))
        self.assertEqual([s["text"] for s in paragraph["spans"] if s.get("code")], ["**（举例）**"])

    def test_invalid_directives_remain_literal(self):
        for value in ('::youtube{id="invalid" title="A"}', '::youtube{id="5gIf0_xpFPI"}',
                      ':audio-reader[Hi]{src="a.wav"}', "===abc===", "==  ==", "==abc=={.unknown}",
                      "*[-API]: bad", "*[" + "a" * 49 + "]: invalid"):
            with self.subTest(value=value):
                self.assertEqual(blocks(value)[0]["spans"], [{"text": value}])
        self.assertEqual(blocks("::: collapse expanded\n- A\n\n  Body\n:::")[0]["type"], "paragraph")
        self.assertEqual(blocks("==abc=={.TIP}")[0]["spans"][0]["mark"], "tip")

    def test_spoiler_groups_and_duplicate_abbreviation(self):
        duplicate, paragraph = blocks("*[API]: First\n\n*[API]: duplicate\n\n:spoiler[answer **bold**] :spoiler[second] API")
        self.assertEqual(duplicate["spans"], [{"text": "*[API]: duplicate"}])
        spans = paragraph["spans"]
        self.assertEqual(spans[0]["spoilerId"], spans[1]["spoilerId"])
        self.assertNotEqual(spans[0]["spoilerId"], spans[3]["spoilerId"])
        self.assertEqual(spans[-1], {"text": "API", "tooltip": "First", "abbr": True})

    def test_formula_and_fence_boundaries(self):
        paragraph, equation = blocks("Before $$x+y$$ after\n\n$$a+b=c$$")
        self.assertEqual(paragraph["spans"], [{"text": "Before "}, {"text": "x+y", "formula": True},
                                             {"text": " after"}])
        self.assertEqual(equation["type"], "equation")
        for info, kind in [("MeRMAID title=Example", "diagram"), ("mermaid   extra", "diagram"),
                           ("MERMAID", "diagram"), ("mermaid-not", "code")]:
            with self.subTest(info=info):
                self.assertEqual(blocks(f"~~~{info}\ngraph LR\nA-->B\n~~~")[0]["type"], kind)

    def test_tabs_first_active_and_fallback(self):
        def tabs(a, b):
            return blocks(f':::tabs{{sync="env"}}\n\n@tab:active {a}\n\nApple\n\n@tab:active {b}\n\nOrange\n\n:::')

        group, = tabs("**One**#one", "Two #hash")
        self.assertEqual(group["id"], "env")
        self.assertEqual([i["open"] for i in group["items"]], [True, False])
        self.assertEqual(group["items"][0]["spans"], [{"text": "One", "bold": True}])
        self.assertEqual(group["items"][1]["title"], "Two #hash")
        for a, b in [("One#same", "Two#same"), ("One\nBody", "Two")]:
            with self.subTest(first=a, second=b):
                self.assertEqual([p["type"] for p in tabs(a, b)], ["paragraph"] * 4)

    def test_disclosure_titles_and_accordion_expansion(self):
        md, html = blocks(":::details[**Bold** and `abc`]\n\nTest\n:::\n\n"
                          "<details><summary><strong>S</strong></summary>Body</details>")
        self.assertTrue(md["spans"][-1]["code"])
        self.assertTrue(html["spans"][0]["bold"])
        for spec, opened in [("accordion expand", [False, True, False]),
                             ("{accordion=false expand=true}", [True, True, False])]:
            with self.subTest(spec=spec):
                group, = blocks(f"::: collapse {spec}\n- **A**\n\n  one\n\n- :+ `B` with *style*\n\n"
                                "  two\n\n- :- C\n\n  three\n:::")
                self.assertEqual([item["open"] for item in group["items"]], opened)
                spans = group["items"][1]["spans"]
                self.assertTrue(spans[0]["code"])
                self.assertTrue(spans[-1]["italic"])

    def test_images_in_headings_lists_and_tables(self):
        heading, items, image = blocks('## ![A](a) Install\n\n<ul><li id="ref">text</li></ul>\n\n'
                                       '![A [+a]](x)\n\n[+a]: secret')
        self.assertEqual(heading["id"], "-install")
        self.assertEqual(heading["spans"][0]["type"], "image")
        self.assertEqual(items["items"][0]["blocks"][0]["id"], "ref")
        self.assertEqual(image["alt"], "A [+a]")
        paragraph, table, grid = blocks("a ![alt](a.png) b\n\n| Photo |\n| --- |\n| ![img](c.png) |\n\n"
                                       ":::grid\n![a](a.png)\n![b](b.png)\n:::")
        self.assertEqual(paragraph["spans"][1]["alt"], "alt")
        self.assertEqual(table["rows"][1][0][0]["url"], "c.png")
        self.assertEqual([image["url"] for image in grid["images"]], ["a.png", "b.png"])

    def test_image_lines_and_hard_breaks(self):
        before, image, after, pair = blocks('before\n![图 w-40%](a "Caption")\nafter\n\n![one](x) ![two](y)')
        self.assertEqual((image["title"], image["percent"]), ("Caption", 40))
        self.assertEqual([b["type"] for b in (before, after, pair)], ["paragraph"] * 3)
        self.assertEqual([s["url"] for s in pair["spans"] if "url" in s], ["x", "y"])
        raw, sized = blocks('<img src="a" alt="Alt w-40%" title="T" data-no-enhance />\n\n<img src="b" width="45%" />')
        self.assertEqual((raw["alt"], raw["percent"], raw["title"], raw["tooltip"]), ("Alt w-40%", 0, "", "T"))
        self.assertEqual(sized["percent"], 45)
        self.assertEqual(blocks("X\nY  \nZ")[0]["spans"], [{"text": t} for t in "X Y\nZ"])

    def test_summary_respects_initial_visibility(self):
        for source, expected in [
            ("答案是 :spoiler[42 **hidden**]。", "答案是 …。"),
            ("正文[+n]。\n\n[+n]: **hidden**", "正文。"),
            (":::tabs\n\n@tab A\n\nhidden\n\n@tab:active B\n\nshow\n\n:::", "show"),
            ("<details><summary>X</summary>\n\nsecret\n\n</details>", "X"),
            ("first **strong** and [link](foo) \n\n~~~\ncode\n~~~", "first strong and link"),
            ("test ![abc](image.png) https://example.org", "test"),
        ]:
            with self.subTest(source=source):
                self.assertEqual(summary_from_markdown(source), expected)
