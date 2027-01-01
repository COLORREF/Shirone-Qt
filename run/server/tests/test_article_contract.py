import json
from pathlib import Path
import unittest
from unittest.mock import patch

from generator.article import Article
from generator.build import article_json
from generator.code_blocks import highlight_code
from generator.contract import valid_code, valid_mask, validate_article
from generator.directives import video_block
from generator.markdown_text import summary_from_blocks, words_from_blocks


class ArticleContract(unittest.TestCase):
    def assert_invalid(self, block, suffix):
        with self.subTest(block=block):
            with self.assertRaises(ValueError) as caught:
                validate_article({"blocks": [block]})
            self.assertIn("$.blocks[0]" + suffix, str(caught.exception))

    def test_publication_barrier(self):
        for bad in ({"type": "code", "code": "raw"}, {"type": "unknown"},
                    {"type": "paragraph", "spans": [{"text": "x", "formula": True}]}):
            with self.subTest(block=bad), self.assertRaises(ValueError):
                article_json({"blocks": [{"type": "quote", "blocks": [bad]}]})
        old = {"blocks": [{"type": "rule"}]}
        published = json.loads(article_json(old))
        self.assertEqual(published, {"schemaVersion": 1, **old})
        self.assertEqual(json.loads(article_json(published)), published)

    def test_structure_and_nested_paths(self):
        for document in (None, {"schemaVersion": True, "blocks": []}, {"blocks": {}},
                         {"blocks": [], "cover": {"url": "//example.org/x"}}):
            with self.subTest(document=document), self.assertRaises(ValueError):
                validate_article(document)
        empty = {"blocks": []}
        validate_article({"blocks": [{"type": "list", "items": [empty]}, {"type": "anchor", "id": "x"}]})
        tab = {"title": "A", "blocks": [{"type": "rule"}]}
        for node, path in [
            ({"type": "heading", "level": True, "id": "h", "spans": [{"text": "h"}]}, ".level"),
            ({"type": "paragraph", "spans": []}, ".spans"),
            ({"type": "paragraph", "spans": [{"text": "x"}], "level": 4}, ".level"),
            ({"type": "rule", "spans": [{"text": "x"}]}, ".spans"),
            ({"type": "image", "url": "a.jpg", "blocks": [{"type": "rule"}]}, ".blocks"),
            ({"type": "quote", "blocks": [False]}, ".blocks[0]"),
            ({"type": "list", "items": [{"type": "rule", **empty}]}, ".items[0].type"),
            ({"type": "tabs", "items": [tab, tab]}, ".items[1].value"),
            ({"type": "collapse", "items": [{"title": "A", **empty}]}, ".items[0].blocks"),
            ({"type": "paragraph", "spans": [{"note": empty}]}, ".spans[0].note.blocks"),
            ({"type": "paragraph", "spans": [{"note": {"blocks": [{"type": "unknown"}]}}]},
             ".spans[0].note.blocks[0].type"),
        ]:
            self.assert_invalid(node, path)

    def test_table_shape_and_content(self):
        merged = {"spans": [{"text": "merged"}], "rowspan": 2}
        table = {"type": "table", "align": ["left", "center"], "rows": [[merged, []], [None, []]]}
        self.assertEqual(json.loads(article_json({"blocks": [table]}))["blocks"], [table])
        for rows, path in [
            ([[[]]], "[0]"),
            ([[merged, None]], "[0][0].rowspan"),
            ([[merged, []], [[], []]], "[1][0]"),
            ([[None, [{"text": "x", "listDepth": 9}]]], "[0][1][0].listDepth"),
            ([[[], []]] * 2049, ""),
        ]:
            self.assert_invalid({**table, "rows": rows}, ".rows" + path)

    def test_media_addresses_and_grid(self):
        grid = {"type": "grid", "columns": 2, "images": [{"url": "a.jpg"}]}
        video = video_block("youtube", {"id": "abcdefghijk"})
        clip = video_block("artplayer", {"src": "/film.mp4"})
        validate_article({"blocks": [grid, video, clip, {**clip, "poster": "Images/video-posters/frame.webp",
                                                        "duration_seconds": 6}]})
        for node, path in [
            ({"type": "github", "repo": "../x"}, ".repo"),
            ({**video, "src": "https://example.org/embed/abcdefghijk"}, ".src"),
            ({**video, "href": "https://www.youtube.com/watch?v=changed"}, ".href"),
            ({**video, "poster": "/cover.webp"}, ".poster"),
            ({**video, "duration_seconds": 6}, ".duration_seconds"),
            ({**clip, "duration_seconds": True}, ".duration_seconds"),
            ({**clip, "duration_seconds": 0}, ".duration_seconds"),
            ({**clip, "duration_seconds": 2 ** 31}, ".duration_seconds"),
            ({**clip, "poster": {"url": "/cover.webp"}}, ".poster"),
            ({**clip, "poster": "Images/%2e%2e/a.jpg"}, ".poster"),
            ({"type": "paragraph", "spans": [{"text": "a", "audio": True, "href": "http://x"}]}, ".spans[0].href"),
            ({**grid, "aspect": 0}, ".aspect"),
            ({**grid, "columns": 7}, ".columns"),
            ({**grid, "images": [{"url": "a.jpg", "darkUrl": "x/%2e%2e/a"}]}, ".images[0].darkUrl"),
            ({"type": "image", "url": "a.jpg", "display_height": 32769}, ".display_height"),
        ]:
            self.assert_invalid(node, path)

    def test_code_trees_and_layout_fallbacks(self):
        code = {"type": "code", "lines": [{"spans": [{"text": "x"}]}], "collapse": [[1, 1]]}
        tree = {"type": "code-tree", "files": [code], "items": [{"name": "f", "file": 0}]}
        diagram = {"type": "diagram", "url": "chart.json", "width": 1, "height": 2.5, "fallback": code}
        validate_article({"blocks": [tree, diagram]})
        self.assertTrue(valid_code(code))
        self.assertFalse(valid_code(None))
        self.assertFalse(valid_code({**code, "start": -1}))
        self.assert_invalid({**tree, "selected": 1}, ".selected")
        self.assert_invalid({**tree, "items": [{"name": "f", "file": True}]}, ".items[0].file")
        self.assert_invalid({**tree, "files": [{**code, "collapse": [[1, 2]]}]}, ".files[0].collapse[0][1]")
        self.assert_invalid({**diagram, "url": "https://x/chart.json"}, ".url")
        self.assert_invalid({**diagram, "fallback": {**code, "lines": [{"spans": [{}]}]}},
                            ".fallback.lines[0].spans[0].text")
        self.assertFalse(valid_mask("iVBORw0KGgo="))
        self.assert_invalid({"type": "equation", "text": "x", "mask": "not-a-png"}, ".mask")

    def test_mdx_registry(self):
        def component(child):
            return {"type": "mdx", "root": {"kind": "div", "children": [child]}}

        validate_article({"blocks": [component({"kind": "span"}),
                                     component({"kind": "Checkbox", "props": {"checked": None}})]})
        for node, path in [
            ({"kind": "script"}, ".kind"),
            ({"kind": "Button", "fallbackText": "A"}, ""),
            ({"kind": "Button", "text": "A", "props": {"onclick": "x"}}, ".props.onclick"),
            ({"kind": "Button", "text": "A", "props": {"href": "javascript:x"}}, ".props.href"),
            ({"kind": "Switch", "children": [{"kind": "span"}]}, ".children"),
            ({"kind": "Slider", "props": {"min": 10, "max": 0}}, ".props"),
            ({"kind": "Chips", "props": {"items": [{"label": "", "value": 1}]}}, ".props.items"),
            ({"kind": "Card"}, ".children"),
        ]:
            self.assert_invalid(component(node), ".root.children[0]" + path)

    def test_author_errors_fall_back_before_publication(self):
        parser = Article(None, None)
        doc = parser.parse('#\n\n<h2 id="part"></h2>\n\n<img src="x.png" width="99999" height="32768">\n\n'
                           'A[+x]\n\n[+x]: <!-- empty -->\n\nAfter')
        first, second, image, text, tail = json.loads(article_json(doc))["blocks"]
        self.assertEqual([first, second], [{"type": "anchor", "id": "section"}, {"type": "anchor", "id": "part"}])
        self.assertNotIn("display_width", image)
        self.assertEqual(image["display_height"], 32768)
        self.assertTrue(text["spans"][-1]["note"]["blocks"][0]["spans"][0]["text"])
        self.assertEqual(tail["spans"][0]["text"], "After")
        self.assertEqual([d.code for d in parser.diagnostics],
                         ["MD_HEADING_EMPTY", "MD_HEADING_EMPTY", "MD_IMAGE_SIZE", "MD_NOTE_EMPTY"])

    def test_empty_card_keeps_label(self):
        parser = Article(None, None)
        doc = parser.parse('import Card from "@components/atoms/display/Card.svelte";\n\n<Card title="A"/>', mdx=True)
        self.assertEqual(json.loads(article_json(doc))["blocks"][0]["root"], {"kind": "span", "text": "A"})
        self.assertEqual(parser.diagnostics[0].code, "MD_MDX_SLOT")

    def test_empty_path_segments(self):
        doc = Article(None, None).parse('~~~file-tree\n/\n~~~\n\n:::code-tree{height=0px}\n'
                                        '~~~js title="src//one.js"\nx\n~~~\n:::')
        with patch("generator.code_blocks._highlight", return_value=[None, None]):
            highlight_code({"post": doc})
        code, tree = json.loads(article_json(doc))["blocks"]
        self.assertEqual(code["lines"][0]["spans"], [{"text": "/"}])
        self.assertEqual(tree["items"], [{"name": "src", "items": [{"name": "one.js", "file": 0}]}])
        self.assertNotIn("height", tree)

    def test_grid_publication(self):
        parser = Article(lambda src: {"url": src}, None, path="posts/example.md", first_line=5)
        document = parser.parse(":::grid\n![A](a.png)\n\n说明\n\n![B](b.png)\n:::\n\n"
                                ":::grid\n![C](c.png) ![D](d.png)\n:::")
        fixture = Path(__file__).parent / "fixtures/grid.json"
        self.assertEqual(json.loads(article_json(document)), json.loads(fixture.read_text(encoding="utf8")))
        self.assertEqual(summary_from_blocks(document["blocks"]), "说明")
        warning, = parser.diagnostics
        self.assertEqual((warning.path, warning.line, warning.code), ("posts/example.md", 5, "MD_GRID_MIXED"))

    def test_invalid_combinations(self):
        for source, text in [
            (":::steps[标题]\n- one\n- two\n:::", "标题 one two"),
            (":::file-tree\n- one\n\n  more\n- two\n:::", "one more two"),
            (":::file-tree\n- / # 说明\n- two\n:::", "/ # 说明 two"),
            (":::file-tree\n- ++ /\n:::", "++ /"),
            (":::demo[标题]\n正文\n:::", "标题 正文"),
            ("A :widget[标题]{data=private} B", "A 标题 B"),
            ('A ::unknown{data="private"} B', "A B"),
        ]:
            with self.subTest(source=source):
                parser = Article(None, None)
                doc = parser.parse(source)
                self.assertTrue(parser.diagnostics)
                self.assertNotIn("private", article_json(doc))
                self.assertEqual(summary_from_blocks(doc["blocks"]), text)

    def test_projection(self):
        parser = Article(None, None)
        doc = parser.parse("Visible :spoiler[secret]\n\n:::details[More]\n\nhidden\n:::\n\n"
                           "<script>private</script>\n\n~~~js\ncode\n~~~\n\n<!-- @include: missing.md -->")
        self.assertEqual(summary_from_blocks(doc["blocks"]), "Visible … More")
        self.assertEqual(words_from_blocks(doc["blocks"]), 4)

    def test_block_error_has_no_source_fallback(self):
        parser = Article(None, None)
        with patch("generator.article.container", side_effect=TypeError("PRIVATE")):
            doc = parser.parse("Before\n\n:::grid\nPRIVATE\n:::\n\nAfter")
        self.assertNotIn("PRIVATE", article_json(doc))
        self.assertEqual(summary_from_blocks(doc["blocks"]), "Before After")
        self.assertEqual(parser.diagnostics[0].code, "MD_INTERNAL")
        self.assertEqual(parser.diagnostics[0].line, 3)

    def test_invalid_media_and_links(self):
        for href in ("//other.test/x", "https://name@host.test/", "https://bad.test:123456/"):
            with self.subTest(href=href):
                parser = Article(None, None)
                doc = parser.parse(f"[read]({href})")
                self.assertEqual(doc["blocks"][0]["spans"], [{"text": "read"}])
                self.assertEqual(parser.diagnostics[0].code, "MD_LINK")
