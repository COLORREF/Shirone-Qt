from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from PIL import Image

from generator.article import Article
from generator.build import article_json
from generator.includes import expand_includes
from generator.posts import attachments


class ResourcesContract(unittest.TestCase):
    def test_import_skips_unreferenced_invalid_and_outside_images(self):
        with TemporaryDirectory() as tmp:
            source = Path(tmp) / "source"
            target = Path(tmp) / "post-assets"
            (source / "assets").mkdir(parents=True)
            for path in ("cover.png", "assets/图.png", "unused.png", "../outside.png"):
                Image.new("RGB", (2, 2)).save(source / path)
            (source / "broken.png").write_text("invalid", encoding="utf8")
            body = ("![local](assets/图.png) ![remote](https://example.org/remote.png) ![outside](../outside.png)\n\n"
                    "![broken](broken.png) ![missing](missing.png)\n\n~~~md\n![example](unused.png)\n~~~")
            files, skipped = attachments(source / "post.md", body, "cover.png", target)
            self.assertEqual(files, {target / name: (source / name).read_bytes()
                                     for name in ("cover.png", "assets/图.png")})
            self.assertCountEqual(skipped, ["../outside.png", "broken.png", "missing.png"])
            self.assertFalse(target.exists())

    def test_include_ranges_regions_cycles_and_private_paths(self):
        with TemporaryDirectory() as temp:
            root = Path(temp)
            snippets = root / "snippets"
            snippets.mkdir()
            (root / "includes").mkdir()
            (root / "private.md").write_text("hidden", encoding="utf8")
            (snippets / "a.md").write_text("x\n<!-- @include: ../includes/b.txt#v1.0 -->\ny", encoding="utf8")
            (root / "includes/b.txt").write_text(
                "// region v1.0\n## Shared\n<!-- @include: ../snippets/a.md -->\n// endregion\nno", encoding="utf8")
            for spec, expected in [
                ("  <!-- @include: src/content/snippets/a.md{2-2} -->", "  ## Shared\n  〔引用片段不可用〕"),
                ("<!-- @include: ../snippets/a.md{-1} -->", "x"),
                ("<!-- @include: snippets/a.md{3-} -->", "y"),
                ("<!-- @include: snippets/../private.md -->", "〔引用片段不可用〕"),
                ("<!-- @include: snippets/a.md#missing -->", "〔引用片段不可用〕"),
                ("<!-- @include: snippets/a.md{3-1} -->", "〔引用片段不可用〕"),
            ]:
                with self.subTest(spec=spec):
                    self.assertEqual(expand_includes(spec, snippets, ""), expected)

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
