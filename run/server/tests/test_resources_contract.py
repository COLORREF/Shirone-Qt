from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from generator.article import Article
from generator.build import article_json
from generator.includes import expand_includes


class ResourcesContract(unittest.TestCase):
    def test_wrong_include_syntax_is_not_a_silent_comment(self):
        parser = Article(None, None)
        doc = parser.parse("<!-- ordinary comment -->\n\n<!-- @include: PRIVATE.md{abc} -->\n\nAfter")
        self.assertEqual([b["spans"][0]["text"] for b in doc["blocks"]], ["〔引用片段不可用〕", "After"])
        self.assertNotIn("PRIVATE", article_json(doc))
        self.assertEqual([(d.code, d.line) for d in parser.diagnostics], [("MD_INCLUDE_SYNTAX", 3)])

    def test_nested_source_and_recovery(self):
        with TemporaryDirectory() as tmp:
            snippets = Path(tmp) / "snippets"
            snippets.mkdir()
            (snippets / "a.md").write_text("skip\n\n<!-- @include: missing.md -->\n\nA", encoding="utf8")
            parser = Article(None, snippets, path="posts/demo.md", first_line=7)
            doc = parser.parse("before\n\n<!-- @include: snippets/a.md{2-} -->\n\nafter")
            self.assertEqual([b["spans"][0]["text"] for b in doc["blocks"]],
                             ["before", "〔引用片段不可用〕", "A", "after"])
            issue, = parser.diagnostics
            self.assertEqual((issue.code, issue.path, issue.line, issue.chain),
                             ("MD_INCLUDE_MISSING", "snippets/a.md", 3, ("posts/demo.md:9",)))
            self.assertNotIn("snippets", article_json(doc))
            self.assertNotIn("missing.md", article_json(doc))

    def test_literal_and_budget(self):
        with TemporaryDirectory() as tmp:
            snippets = Path(tmp) / "snippets"
            snippets.mkdir()
            (snippets / "a.md").write_text("included", encoding="utf8")
            directive = "<!-- @include: snippets/a.md -->"
            for start, end in [("~~~", "~~~"), ("<div><pre>", "</pre></div>"), ("<code>", "</code>"),
                               ("<script>", "</script>"), ("$$", "$$")]:
                text = f"{start}\n{directive}\n{end}"
                self.assertEqual(expand_includes(text, snippets, ""), text)
            parser = Article(None, snippets)
            with patch("generator.includes.MAX_BYTES", 8):
                doc = parser.parse(f"{directive}\n\n{directive}")
            self.assertEqual(parser.diagnostics[0].code, "MD_INCLUDE_LIMIT")
            self.assertEqual(doc["blocks"][0]["spans"][0]["text"], "included")

    def test_image_callback_failure(self):
        def broken(url):
            raise ValueError("local path must stay private")
        parser = Article(broken, None)
        doc = parser.parse("before ![alt](a.png) after")
        self.assertEqual("".join(s["text"] for s in doc["blocks"][0]["spans"]), "before alt after")
        self.assertNotIn("private", article_json(doc))
        self.assertEqual(parser.diagnostics[0].code, "MD_IMAGE")
