"""MDX 的发布边界、诊断和静态降级。"""
import json
from pathlib import Path
import unittest

from generator.article import Article
from generator.posts import split_post


BUTTON = 'import B from "@components/atoms/action/Button.svelte";\n\n'


class MdxContract(unittest.TestCase):
    def parse(self, source, *, first_line=1, mdx=True):
        article = Article(lambda src: {"url": src}, None, path="post.mdx", first_line=first_line)
        blocks = article.parse(source, mdx=mdx)["blocks"]
        self.public = json.dumps(blocks, ensure_ascii=False, allow_nan=False)
        self.diagnostics = [(d.code, d.line) for d in article.diagnostics]
        return blocks

    def test_recover_at_heading_without_publishing_declaration(self):
        source = ('export const a = "甲";\nexport const b = {\n  private: "PRIVATE",\n\n'
                  '# 标题\n\n正文 {a}\n\n<Unknown title="尾部"/>')
        notice, heading, body, tail = self.parse(source, first_line=10)
        self.assertTrue(notice["spans"][0]["text"])
        self.assertEqual(heading["type"], "heading")
        self.assertEqual(body["spans"], [{"text": "正文 甲"}])
        self.assertEqual(tail["spans"], [{"text": "尾部"}])
        self.assertNotIn("PRIVATE", self.public)
        self.assertNotIn("export const", self.public)
        self.assertEqual(self.diagnostics, [("MD_MDX_DECLARATION", 11), ("MD_MDX_UNKNOWN", 18)])

    def test_module_position_and_literal_code(self):
        self.parse('export const a = {\n\nprivate: "PRIVATE"')
        self.assertNotIn("PRIVATE", self.public)
        self.assertIn(("MD_MDX_DECLARATION", 1), self.diagnostics)
        source = '前文\n\nexport const b = "PRIVATE";\n\n后文\n\n```js\nexport const c = "EXAMPLE";\n```'
        first, notice, last, code = self.parse(source)
        self.assertNotIn("PRIVATE", self.public)
        self.assertEqual(first["spans"][0]["text"], "前文")
        self.assertEqual(last["spans"][0]["text"], "后文")
        self.assertIn("EXAMPLE", code["code"])
        self.assertIn(("MD_MDX_MODULE", 3), self.diagnostics)

    def test_nonstandard_declarations_do_not_become_prose(self):
        for declaration in (
            'export * from "PRIVATE";', 'export type T = "PRIVATE";',
            'import type {Thing} from "PRIVATE";', 'import "other";\nconst data="PRIVATE";',
            'function f() { return "PRIVATE" }', 'const data="PRIVATE";',
        ):
            for prefix in ("", "Before\n\n"):
                with self.subTest(prefix=prefix, declaration=declaration):
                    blocks = self.parse(prefix + declaration + "\n\n正文\n\n# After")
                    self.assertNotIn("PRIVATE", self.public)
                    self.assertEqual(blocks[-2]["spans"], [{"text": "正文"}])
                    self.assertEqual(blocks[-1]["id"], "after")
                    self.assertIn("MD_MDX_MODULE", [code for code, line in self.diagnostics])

    def test_unknown_title_in_both_contexts(self):
        block, inline = self.parse('<ThirdParty title="Caption"/>\n\nA <ThirdParty title="Caption"/> B')
        self.assertEqual(block["spans"], [{"text": "Caption"}])
        self.assertEqual("".join(s["text"] for s in inline["spans"]), "A Caption B")
        self.assertEqual(self.diagnostics, [("MD_MDX_UNKNOWN", 1), ("MD_MDX_UNKNOWN", 3)])

    def test_button_text_and_active_attributes(self):
        source = BUTTON + """<B href="./post.md"><span>阅读</span></B>
<B label={run("PRIVATE")}/>
<B onclick={run("PRIVATE")}>静态说明</B>
<B title="后备" disabled="false" class="flex bad-token" />"""
        link, empty, action, fallback = [b["root"] for b in self.parse(source)]
        self.assertEqual(link, {"kind": "Button", "text": "阅读", "props": {"href": "/posts/post/"}})
        self.assertEqual(empty, {"kind": "span", "text": "〔动态内容〕"})
        self.assertEqual(action, {"kind": "span", "text": "静态说明"})
        self.assertEqual(fallback, {"kind": "Button", "text": "后备", "class": "flex"})
        self.assertNotIn("PRIVATE", self.public)
        self.assertIn(("MD_MDX_SLOT", 4), self.diagnostics)
        self.assertIn(("MD_MDX_ATTRIBUTE", 6), self.diagnostics)

    def test_blank_and_nested_controls_are_not_buttons(self):
        blocks = self.parse(BUTTON + '<B label=" "/>\n<B><B>内部文字</B></B>')
        self.assertEqual([b["root"] for b in blocks], [
            {"kind": "span", "text": "〔动态内容〕"}, {"kind": "span", "text": "内部文字"}])
        self.assertEqual(self.diagnostics, [("MD_MDX_SLOT", 3), ("MD_MDX_SLOT", 4)])

    def test_missing_or_invalid_options_and_unsupported_slots(self):
        source = """import S from "@components/atoms/selection/SegmentedButton.svelte";
import D from "@components/atoms/display/Divider.svelte";

<S />
<S options={[{label:"保留",value:"v"},{value:"PRIVATE"}]}/>
<D><span>子内容</span></D>"""
        missing, partial, divider = [b["root"] for b in self.parse(source)]
        self.assertEqual(missing, {"kind": "span", "text": "〔动态内容〕"})
        self.assertEqual(partial["text"], "保留 〔动态内容〕")
        self.assertEqual(divider, {"kind": "span", "text": "子内容"})
        self.assertNotIn("PRIVATE", self.public)
        self.assertEqual([line for code, line in self.diagnostics if code == "MD_MDX_SLOT"], [4, 5, 6])

    def test_dynamic_fragments_do_not_become_markdown_or_script(self):
        source = ('export const xs = [1];\n\n'
                  'A {run(**PRIVATE**)} {fn({"x": "PRIVATE"})} B\n\n'
                  '<div>{xs.map(x => <script>PRIVATE</script>)}</div>\n\n'
                  '`{literal}` and $e^{x}$')
        first, _, last = self.parse(source)
        self.assertNotIn("PRIVATE", self.public)
        self.assertEqual(first["spans"][0]["text"], "A 〔动态内容〕 〔动态内容〕 B")
        self.assertEqual(last["spans"][0], {"text": "{literal}", "code": True})
        self.assertEqual(last["spans"][-1], {"text": "e^{x}", "formula": True})
        self.assertIn(("MD_MDX_DYNAMIC", 3), self.diagnostics)
        self.assertIn(("MD_MDX_HIDDEN", 5), self.diagnostics)
        self.assertEqual(self.parse("普通 {x}", mdx=False)[0]["spans"], [{"text": "普通 {x}"}])

    def test_cross_paragraph_expression_is_not_a_markdown_image(self):
        source = '前文 {run(\n\n![PRIVATE](private.jpg)\n\n)} 后文\n\n# 章节\n\n尾段'
        paragraph, heading, tail = self.parse(source)
        self.assertNotIn("PRIVATE", self.public)
        self.assertNotIn("private.jpg", self.public)
        self.assertEqual(paragraph["spans"], [{"text": "前文 〔动态内容〕 后文"}])
        self.assertEqual(heading["type"], "heading")
        self.assertEqual(tail["spans"], [{"text": "尾段"}])
        self.assertEqual(self.diagnostics, [("MD_MDX_DYNAMIC", 1)])

    def test_expansion_limits_are_local(self):
        source = ('export const xs = ' + json.dumps(list(range(32))) + ';\n\n'
                  '<div>{xs.map(x => <div>{xs.map(y => <span>{y}</span>)}</div>)}</div>\n\n尾部')
        blocks = self.parse(source)
        self.assertEqual(blocks[-1]["spans"], [{"text": "尾部"}])
        self.assertLessEqual(self.public.count('"kind"'), 300)
        self.assertIn(("MD_MDX_DYNAMIC", 3), self.diagnostics)
        source = 'export const n0 = "A";\n' + "".join(
            f"export const n{i} = n{i-1} + n{i-1};\n" for i in range(1, 60))
        self.assertEqual(self.parse(source + "\n{n59}")[0]["spans"], [{"text": "〔动态内容〕"}])

    def test_literal_html_code_in_plain_layout(self):
        code, paragraph = self.parse('<div><pre>{x}</pre><p><code>{run()}</code></p></div>')
        self.assertEqual(code["code"].strip(), "{x}")
        self.assertEqual(paragraph["spans"], [{"text": "{run()}", "code": True}])
        self.assertEqual(self.diagnostics, [])

    def test_showcase_needs_no_degradation(self):
        path = Path(__file__).resolve().parents[1] / "content/posts/mdx-showcase.mdx"
        self.parse(split_post(path.read_text(encoding="utf-8"), required=True)[1])
        self.assertEqual(self.diagnostics, [])
