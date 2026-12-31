import json
from pathlib import Path
import unittest

from generator.article import Article
from generator.posts import split_post


def render(source, *, mdx=True):
    return Article(lambda src: {"url": src}, None).parse(source, mdx=mdx)["blocks"]


def elements(root):
    yield root
    for item in root.get("children", []):
        yield from elements(item)


class MdxShowcase(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        path = Path(__file__).resolve().parents[1] / "content/posts/mdx-showcase.mdx"
        parser = Article(lambda src: {"url": src}, None)
        _, source = split_post(path.read_text(encoding="utf-8"), required=True)
        cls.blocks = parser.parse(source, mdx=True)["blocks"]
        cls.diagnostics = parser.diagnostics
        cls.roots = [b["root"] for b in cls.blocks if b["type"] == "mdx"]
        cls.atoms = [n for r in cls.roots for n in elements(r) if n["kind"][0].isupper()]

    def test_complete_article(self):
        self.assertEqual(self.diagnostics, [])
        document = json.dumps(self.blocks, ensure_ascii=False, allow_nan=False)
        self.assertNotIn("〔动态内容〕", document)
        self.assertNotIn("@components/atoms/", document)
        self.assertIn("Core Framework", document)
        self.assertIn(": Astro 7", document)
        self.assertIn(": Svelte 5", document)
        self.assertIn(": M3E Design Tokens", document)
        self.assertIn(": Islands Architecture", document)
        self.assertTrue({"table", "admonition", "github", "equation", "diagram"} <= {b["type"] for b in self.blocks})
        self.assertEqual(len(self.roots), 10)
        self.assertEqual({a["kind"] for a in self.atoms},
                         {"Button", "Chips", "Card", "AccentBar", "Badge", "Divider", "Skeleton",
                          "LoadingIndicator", "ProgressIndicator", "TextField", "Switch", "Checkbox",
                          "SegmentedButton", "Slider"})

    def test_showcase_data(self):
        cards = self.roots[0]["children"]
        self.assertEqual([c["children"][0]["children"][0]["text"] for c in cards], list("1234"))
        self.assertEqual(cards[3]["children"][0]["children"][1]["text"], "Extension Pipeline")
        self.assertIn("Expressive Code", cards[3]["children"][1]["text"])
        self.assertIn("md:grid-cols-2", self.roots[0]["class"])
        self.assertEqual([a["props"]["variant"] for a in self.atoms if a["kind"] == "Card"],
                         ["filled", "elevated", "outlined"])
        self.assertEqual([a["props"]["checked"] for a in self.atoms if a["kind"] == "Checkbox"], [True, False, None])
        self.assertEqual([a["props"]["progress"] for a in self.atoms if "progress" in a.get("props", {})], [0.68, 0.8])
        chips = next(a["props"] for a in self.atoms if a["kind"] == "Chips")
        self.assertEqual(chips["items"][3], {"value": "action", "label": "Interactive"})
        slider = next(a["props"] for a in self.atoms if a["kind"] == "Slider")
        self.assertEqual(slider, {"value": 60, "label": "Hue adjustment"})


class MdxParser(unittest.TestCase):
    def test_aliases_and_scope(self):
        blocks = render("""
import Act from '@components/atoms/action/Button.svelte';
export const names = [{name:"二"}, {name:"一"}];
export const prefix = '目录';

# {prefix}

<div className="flex">
  {names.map((n,i) => <Act key={n.name} client:visible>{prefix} {i+1} {n.name}</Act>)}

  <Act disabled variant="text">甲 &amp; 乙</Act>
</div>

<div>{names.map(value => <span>{value.name}</span>)}</div>

{n.name}
""")
        self.assertEqual(blocks[0]["spans"][0]["text"], "目录")
        self.assertEqual(blocks[1]["root"]["class"], "flex")
        buttons = blocks[1]["root"]["children"]
        self.assertEqual([b["text"] for b in buttons], ["目录 1 二", "目录 2 一", "甲 & 乙"])
        self.assertEqual(buttons[2], {"kind": "Button", "text": "甲 & 乙",
                                      "props": {"disabled": True, "variant": "text"}})
        self.assertEqual([s["text"] for s in blocks[2]["root"]["children"]], ["二", "一"])
        self.assertEqual(blocks[3]["spans"][0]["text"], "〔动态内容〕")

    def test_third_party_is_static(self):
        source = """
import Button from 'other-package/Button.svelte';
import Native from '@components/atoms/action/Button.svelte';
export const fallback = "Third party";

<Button><b>Info</b> <a href="https://example.org">See more</a></Button>

<Button label={fallback} />

<Button />

<div><Native>Press</Native><Button label="Read only" /></div>
"""
        rich, label, empty, mixed = render(source)
        self.assertEqual(rich["type"], "paragraph")
        self.assertTrue(rich["spans"][0]["bold"])
        self.assertEqual(rich["spans"][-1]["href"], "https://example.org")
        self.assertEqual(label["spans"][0]["text"], "Third party")
        self.assertEqual(empty["spans"][0]["text"], "〔动态内容〕")
        self.assertEqual(mixed["root"]["children"], [{"kind": "Button", "text": "Press"},
                                                      {"kind": "span", "text": "Read only"}])

    def test_never_dispatch_scripts(self):
        blocks = render("""
import Chip from '@components/atoms/action/Chips.svelte';
export const payload = arbitraryAuthorFunction();
export const choices = [{ label: "Test", value: "yes", extra: "private" }];

Text {payload} {window.location} {run()}

<div>
  <Chip items={choices} value={payload} onclick={doSomething} data-note="ignored" />
  <script>otherScript()</script>
  <span>{choices.map()}</span>
  <span>{choices.map(x => transform(x))}</span>
</div>
""")
        self.assertEqual(blocks[0]["spans"][0]["text"].count("〔动态内容〕"), 3)
        chip, empty, call = blocks[1]["root"]["children"]
        self.assertEqual(chip, {"kind": "Chips", "props": {"items": [{"label": "Test", "value": "yes"}]}})
        self.assertEqual([empty["text"], call["text"]], ["〔动态内容〕", "〔动态内容〕"])

    def test_markdown_contexts(self):
        source = """
import Btn from '@components/atoms/action/Button.svelte';
export const x = "evaluated";

{x} and `{x}` and $v^{x}$ [+note]

[+note]: {x}

```jsx
<Btn>{x}</Btn>
```

<div><a href="https://example.org">Link</a></div>

<Btn>Separate</Btn>
<Btn>Blocks</Btn>
"""
        paragraph, code, link, a, b = render(source)
        self.assertEqual(paragraph["spans"][0]["text"], "evaluated and ")
        self.assertEqual(paragraph["spans"][1], {"text": "{x}", "code": True})
        self.assertEqual(paragraph["spans"][3], {"text": "v^{x}", "formula": True})
        self.assertEqual(paragraph["spans"][-1]["note"]["blocks"][0]["spans"][0]["text"], "evaluated")
        self.assertEqual(code["code"], "<Btn>{x}</Btn>\n")
        self.assertEqual(link["spans"][0]["href"], "https://example.org")
        self.assertEqual([a["root"]["text"], b["root"]["text"]], ["Separate", "Blocks"])
        self.assertFalse(any(b["type"] == "mdx" for b in render(source, mdx=False)))

    def test_options_no_non_json_values(self):
        source = """
import Slide from '@components/atoms/selection/Slider.svelte';

<Slide value={1e999} min={{type: 'code'}} max={32}/>
"""
        blocks = render(source)
        json.dumps(blocks, allow_nan=False)
        self.assertEqual(blocks[0]["root"]["props"], {"max": 32})

    def test_control_props_and_link_policy(self):
        source = """
import B from "@components/atoms/action/Button.svelte";
import S from "@components/atoms/selection/SegmentedButton.svelte";
export const next = "./other.mdx#id";

<B href={next} full onclick={doSomething}>Next</B>
<B href="javascript:doSomething()">Disallowed</B>
<S multiple options={[{label:"A",value:"a"},{label:"B",value:"b"}]} checkedValues={["a","b"]} href={next}/>
"""
        next_button, blocked, segment = Article(None, None, "notes").parse(source, mdx=True)["blocks"]
        self.assertEqual(next_button["root"]["props"], {"href": "/posts/notes/other/#id", "full": True})
        self.assertNotIn("props", blocked["root"])
        self.assertEqual(segment["root"]["props"], {
            "multiple": True, "checkedValues": ["a", "b"],
            "options": [{"label": "A", "value": "a"}, {"label": "B", "value": "b"}]})
