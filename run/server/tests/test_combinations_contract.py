"""跨类型组合只检查内容、诊断与发布协议，不对排版像素做快照。"""
import json
import random
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from generator.article import Article
from generator.build import article_json
from generator.code_blocks import highlight_code
from generator.figures import render_figures
from generator.markdown_text import summary_from_blocks, words_from_blocks


class CombinationContract(unittest.TestCase):
    def test_mixed_content_without_renderers(self):
        rng = random.Random(12345)
        # 故意选取不完整的容器和表格。无法判定结束位置的声明另有专门的恢复用例。
        parts = [
            "# Hi", "", "<table><tr><td>", "</td></tr></table>", "<div>", "</div>",
            "<details><summary>summary</summary>", "</details>", "<script>PRIVATE</script>",
            "A $x$ B", '{fn("}")}', ":spoiler[text]", ":::tabs", "@tab B", ":::grid", ":::steps",
            ":::code-tree", ":::field", ":::", "- one", "1. first", "> quote", "![label](image.png)",
            '<Button title="xxx"/>', "<pre>x</pre>", ":::file-tree", "---", "|abc|def|", "|-|-|",
            '<a href="bad">yes</a>', "<source>", '<th colspan="300000">', "$$\nb\n$$",
            "<video></video>", "<caption>title</caption>", '::github{repo="a/b"}',
        ]
        with TemporaryDirectory() as tmp, patch("subprocess.run", side_effect=FileNotFoundError):
            for n in range(200):
                middle = "\n".join(rng.choices(parts, k=rng.randint(1, 15)))
                with self.subTest(case=n, content=middle):
                    parser = Article(None, None)
                    doc = parser.parse("BEGIN_TEXT\n\n" + middle + "\n\n# END_TEXT", mdx=bool(n % 2))
                    self.assertIn("BEGIN_TEXT", summary_from_blocks(doc["blocks"]))
                    self.assertGreater(words_from_blocks(doc["blocks"]), 0)
                    render_figures({"article": doc}, Path(tmp), parser.report)
                    highlight_code(doc, parser.report)
                    result = article_json(doc)
                    self.assertNotIn("MD_INTERNAL", {d.code for d in parser.diagnostics})
                    self.assertNotIn("PRIVATE", result)
                    self.assertEqual(json.loads(result)["schemaVersion"], 1)
                    self.assertEqual(result.count("BEGIN_TEXT"), 1)
                    self.assertEqual(result.count("END_TEXT"), 1)
