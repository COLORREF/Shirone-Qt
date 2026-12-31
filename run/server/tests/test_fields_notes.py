import unittest
from pathlib import Path

from generator.article import Article
from generator.posts import split_post


def render(source):
    return Article(lambda url: {"url": url}, None).parse(source)["blocks"]


def example(name):
    posts = Path(__file__).resolve().parents[1] / "content" / "posts"
    return render(split_post((posts / (name + ".md")).read_text(encoding="utf-8"))[1])


class FieldCards(unittest.TestCase):
    def test_reference_cards(self):
        blocks = example("markdown-fields")
        groups = [b for b in blocks if b["type"] == "field-group"]
        self.assertEqual([len(b["blocks"]) for b in groups], [2, 3, 3])
        render_fn, retries, legacy = groups[-1]["blocks"]
        self.assertEqual([render_fn["status"], retries["status"], legacy["status"]],
                         ["required", "optional", "deprecated"])
        self.assertEqual(render_fn["value_type"], "(value: unknown) => string")
        self.assertEqual(render_fn["blocks"][1]["type"], "list")
        self.assertTrue(render_fn["blocks"][0]["spans"][1]["bold"])
        self.assertEqual(retries["default"], "3")
        self.assertTrue(legacy["blocks"][0]["spans"][1]["code"])
        field, = [b for b in blocks if b["type"] == "field"]
        self.assertEqual((field["name"], field["default"]), ("format", "'short'"))

    def test_field_spec(self):
        for header in ("field format", "field[format]", 'field{name="format"}'):
            with self.subTest(header=header):
                field, = render(":::" + header + "\n@type string\n@deprecated\n\n@unknown keep\n\n[API](#test)\n:::")
                self.assertEqual(field["name"], "format")
                self.assertEqual(field["value_type"], "string")
                self.assertEqual(field["status"], "deprecated")
                self.assertEqual(field["blocks"][0]["spans"][0]["text"], "@unknown keep")
                self.assertEqual(field["blocks"][1]["spans"][0]["href"], "#test")

    def test_unknown_metadata_and_code_are_retained(self):
        field, = render(":::field\n@name ref\n\n@unknown tag\n@required\n\n```txt\n@type code\n```\n:::")
        self.assertEqual(field["name"], "ref")
        self.assertEqual(field["status"], "")
        self.assertEqual(field["blocks"][0]["spans"][-1]["text"], "@required")
        self.assertEqual(field["blocks"][1]["code"], "@type code\n")


class Annotations(unittest.TestCase):
    def test_reference_notes(self):
        notes = [s["note"] for b in example("content-annotations") for s in b.get("spans", []) if "note" in s]
        self.assertEqual([n["label"] for n in notes], ["islands", "rich-note", "review"])
        title, items, end = notes[1]["blocks"]
        self.assertTrue(title["spans"][0]["bold"])
        self.assertEqual(len(items["items"]), 3)
        self.assertTrue(items["items"][2]["blocks"][0]["spans"][1]["code"])
        self.assertIn("docs.astro.build", end["spans"][1]["href"])
        numbered, = notes[-1]["blocks"]
        self.assertTrue(numbered["annotations"])
        self.assertEqual(len(numbered["items"]), 3)

    def test_multiple_references_fences_and_tabs(self):
        source = "[+n.1] twice [+n.1]\n\n[+n.1]:\n\t*body*\n\n  ```js\n  let a = 1;\n  ```"
        paragraph, = render(source)
        first, _, second = paragraph["spans"]
        self.assertEqual(first, second)
        text, code = first["note"]["blocks"]
        self.assertTrue(text["spans"][0]["italic"])
        self.assertEqual(code["code"], "let a = 1;\n")

    def test_contexts(self):
        paragraph, code = render("[+missing] `[+yes]` [[+yes]](#api) API\n\n"
                                 "```md\n[+missing]: sample\n```\n\n"
                                 "[+yes]: hello\n*[API]: application")
        self.assertFalse(any("note" in item for item in paragraph["spans"]))
        self.assertEqual(paragraph["spans"][-1]["tooltip"], "application")
        self.assertEqual(code["code"], "[+missing]: sample\n")

    def test_note_in_cell(self):
        table, = render("| Header |\n| --- |\n| [+param] |\n\n[+param]: [link](#hello)")
        note = table["rows"][1][0][0]["note"]
        self.assertEqual(note["blocks"][0]["spans"][0]["href"], "#hello")

    def test_no_cycle(self):
        paragraph, = render("[+n]\n[+n]: self [+n]")
        self.assertEqual(paragraph["spans"][0]["note"]["blocks"][0]["spans"], [{"text": "self [+n]"}])
