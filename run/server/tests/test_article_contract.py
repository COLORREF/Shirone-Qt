import json
from pathlib import Path
import unittest
from unittest.mock import patch

from generator.article import Article
from generator.build import article_json
from generator.markdown_text import summary_from_blocks, words_from_blocks


class ArticleContract(unittest.TestCase):
    def test_publication_barrier(self):
        for bad in ({"type": "code", "code": "raw"}, {"type": "unknown"},
                    {"type": "paragraph", "spans": [{"text": "x", "formula": True}]}):
            with self.subTest(block=bad), self.assertRaises(ValueError):
                article_json({"blocks": [{"type": "quote", "blocks": [bad]}]})
        old = {"blocks": [{"type": "rule"}]}
        published = json.loads(article_json(old))
        self.assertEqual(published, {"schemaVersion": 1, **old})
        self.assertEqual(json.loads(article_json(published)), published)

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
