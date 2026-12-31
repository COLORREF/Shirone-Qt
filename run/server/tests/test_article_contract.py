import json
from pathlib import Path
import unittest

from generator.article import Article
from generator.build import article_json
from generator.markdown_text import summary_from_blocks


class ArticleContract(unittest.TestCase):
    def test_grid_publication(self):
        parser = Article(lambda src: {"url": src}, None, path="posts/example.md", first_line=5)
        document = parser.parse(":::grid\n![A](a.png)\n\n说明\n\n![B](b.png)\n:::\n\n"
                                ":::grid\n![C](c.png) ![D](d.png)\n:::")
        fixture = Path(__file__).parent / "fixtures/grid.json"
        self.assertEqual(json.loads(article_json(document)), json.loads(fixture.read_text(encoding="utf8")))
        self.assertEqual(summary_from_blocks(document["blocks"]), "说明")
        warning, = parser.diagnostics
        self.assertEqual((warning.path, warning.line, warning.code), ("posts/example.md", 5, "MD_GRID_MIXED"))
