import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from generator.article import Article
from generator.build import article_json
from generator.code_blocks import highlight_code
from generator.diagnostics import grouped_diagnostics
from generator.figures import render_figures
from generator.processing import batches


class ProcessingContract(unittest.TestCase):
    def test_formula_cache_reuse_and_invalidation(self):
        def article(source="x", **style):
            return {"articles/post-test": {"blocks": [{"text": source, "formula": True, **style}]}}

        png = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII="
        with TemporaryDirectory() as tmp, patch("generator.figures._render",
                                                return_value=[{"mask": png, "whiteInk": png}]) as render:
            output = Path(tmp)
            path = output / "config/articles/post-test.json"
            path.parent.mkdir(parents=True)
            original = article()
            render_figures(original, output)
            body = original["articles/post-test"]
            path.write_text(json.dumps(body), encoding="utf8")
            cached = article()
            render_figures(cached, output)
            self.assertEqual(cached, original)
            render.assert_called_once()

            for doc in (article("y"), article(type="equation")):
                with self.subTest(content=doc):
                    render.reset_mock()
                    render_figures(doc, output)
                    render.assert_called_once()
            render.reset_mock()
            with patch("generator.figures._formula_version", return_value=b"new"):
                render_figures(article(), output)
            render.assert_called_once()
            render.reset_mock()
            body["blocks"][0]["whiteInk"] = "bad"
            path.write_text(json.dumps(body), encoding="utf8")
            render_figures(article(), output)
            render.assert_called_once()

    def test_invalid_renderer_output_keeps_source(self):
        parser = Article(None, None)
        doc = parser.parse("~~~js\nx\n~~~\n\n$x$\n\n~~~mermaid\nA-->B\n~~~")
        broken = [{"mask": "not a png"}, {"svg": "<svg/>", "width": 1, "height": 40000}]
        with TemporaryDirectory() as tmp, patch("generator.figures._render", return_value=broken):
            render_figures({"test": doc}, Path(tmp), parser.report)
        code = {"type": "code", "collapse": [[1, 2]], "lines": [{"spans": []}]}
        with patch("generator.code_blocks._highlight", return_value=[code, code]):
            highlight_code(doc, parser.report)
        first, formula, diagram = json.loads(article_json(doc))["blocks"]
        self.assertEqual(first["lines"][0]["spans"][0]["text"], "x")
        self.assertEqual(formula["spans"], [{"text": "x", "code": True}])
        self.assertEqual(diagram["lines"][0]["spans"][0]["text"], "A-->B")
        self.assertEqual({d.code for d in parser.diagnostics}, {"MD_MATH", "MD_DIAGRAM", "MD_HIGHLIGHT"})

    def test_copied_formulas_keep_source_locations(self):
        parser = Article(None, None, path="posts/test.md", first_line=7)
        doc = parser.parse(":::tabs\n\n@tab A $i$\n\nfirst\n\n@tab B\n\nsecond\n\n:::\n\n"
                           ":::collapse\n- Panel $x$\n\n  text\n:::\n\n"
                           "<table><tr><td>\n\nA $y$\n\n</td></tr></table>")
        with TemporaryDirectory() as tmp, patch("subprocess.run", side_effect=FileNotFoundError):
            render_figures({"test": doc}, Path(tmp), parser.report)
        self.assertEqual([d.line for d in parser.diagnostics], [9, 20, 27])
        summary, = grouped_diagnostics(parser.diagnostics)
        self.assertIn("posts/test.md:9,20,27 [MD_MATH]", summary)

    def test_missing_tools_preserve_content(self):
        article = Article(None, None, path="posts/demo.md", first_line=8)
        doc = article.parse('before $x$\n\n$$y$$\n\n~~~mermaid\nA-->B\n~~~\n\n'
                            '~~~js title="app.js"\n  a\n\nb\n~~~\n\nafter')
        with TemporaryDirectory() as tmp, patch("subprocess.run", side_effect=FileNotFoundError) as run:
            self.assertEqual(render_figures({"example": doc}, Path(tmp), article.report), {})
            highlight_code(doc, article.report)
            self.assertEqual(run.call_count, 2)
        inline, equation, diagram, code, after = json.loads(article_json(doc))["blocks"]
        self.assertEqual(inline["spans"][-1], {"text": "x", "code": True})
        self.assertEqual(equation["spans"], [{"text": "y", "code": True}])
        self.assertEqual(diagram["lines"][0]["spans"], [{"text": "A-->B"}])
        self.assertEqual(code["title"], "app.js")
        self.assertEqual([line["spans"][0]["text"] for line in code["lines"]], ["  a", "", "b"])
        self.assertEqual(after["spans"], [{"text": "after"}])
        self.assertEqual([(d.path, d.line, d.code) for d in article.diagnostics],
                         [("posts/demo.md", line, code) for line, code in [
                             (8, "MD_MATH"), (10, "MD_MATH"), (12, "MD_DIAGRAM"),
                             (12, "MD_HIGHLIGHT"), (16, "MD_HIGHLIGHT")]])

    def test_isolate_one_bad_result(self):
        parser = Article(None, None)
        doc = parser.parse("~~~js\na\n~~~\n\n~~~py\nb\n~~~")
        good = {"type": "code", "title": "ok", "lines": [{"spans": [{"text": "b"}]}]}
        with patch("generator.code_blocks._highlight", return_value=[{"error": True}, good]):
            highlight_code(doc, parser.report)
        a, b = doc["blocks"]
        self.assertEqual(a["lines"], [{"spans": [{"text": "a"}]}])
        self.assertEqual(b, good)
        self.assertEqual(len(parser.diagnostics), 1)

    def test_broken_process_does_not_restart(self):
        for error in (subprocess.TimeoutExpired("node", 1), ValueError(), OSError()):
            with self.subTest(error=error), patch("subprocess.run", side_effect=error) as render:
                self.assertEqual(list(batches(["a", "b", "c"], render, limit=1)), [None] * 3)
                render.assert_called_once()
        self.assertEqual(list(batches(["a", "b"], lambda group: [{}])), [None, None])
