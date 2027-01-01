"""用原稿中的独立标识核对 HTML 正文、可见性、降级和诊断位置。"""
import json
import unittest

from generator.article import Article
from generator.markdown_text import summary_from_blocks


class HtmlContract(unittest.TestCase):
    def render(self, source, *, mdx=False):
        self.images = []

        def resolve(url):
            self.images.append(url)
            return {"url": url}

        parser = Article(resolve, None, path="posts/example.md", first_line=10)
        blocks = parser.parse(source, mdx=mdx)["blocks"]
        self.codes = {d.code for d in parser.diagnostics}
        self.locations = {(d.code, d.path, d.line) for d in parser.diagnostics}
        self.output = json.dumps(blocks, ensure_ascii=False, allow_nan=False)
        return blocks

    def test_supported_semantics(self):
        heading, paragraph, image, caption = self.render(
            '<section><h3 id="here">Header</h3><p><strong>strong</strong> <mark>mark</mark> '
            '<abbr title="Hypertext">HT</abbr><br><a href="#here">link</a></p>'
            '<figure><img src="demo.png" width="40%" alt="picture"><figcaption>note</figcaption></figure></section>')
        self.assertFalse(self.codes)
        self.assertEqual((heading["id"], heading["level"]), ("here", 3))
        self.assertTrue(paragraph["spans"][0]["bold"])
        self.assertEqual(paragraph["spans"][2]["mark"], "primary")
        self.assertEqual(paragraph["spans"][4]["tooltip"], "Hypertext")
        self.assertEqual(paragraph["spans"][-1]["href"], "#here")
        self.assertEqual((image["alt"], image["percent"]), ("picture", 40))
        self.assertEqual(caption["spans"][0]["text"], "note")

    def test_named_anchor_and_inline_styles(self):
        anchor, text = self.render('<a name="target"></a>\n\nx<sup>2</sup> H<sub>2</sub><ins>O</ins>')
        self.assertEqual(anchor, {"type": "anchor", "id": "target"})
        self.assertEqual([s["script"] for s in text["spans"] if "script" in s], ["sup", "sub"])
        self.assertTrue(text["spans"][-1]["underline"])

    def test_table_retains_v1_layout(self):
        caption, table = self.render(
            '<table><caption>Caption</caption><tbody id="body"><tr id="r"><th rowspan="0" id="c">H</th>'
            '<td colspan="2" style="text-align: Center;">Wide</td></tr>'
            '<tr align="right"><td><ol start="4"><li>one</li><li>two</li></ol></td>'
            '<td><pre>x\n  y</pre></td></tr></tbody></table>')
        self.assertFalse(self.codes)
        self.assertEqual(caption["spans"][0]["text"], "Caption")
        top, bottom = table["rows"]
        self.assertTrue(top[0]["header"])
        self.assertEqual([span["id"] for span in top[0]["spans"][:-1]], ["body", "r", "c"])
        self.assertEqual((top[0]["rowspan"], top[1]["colspan"], top[1]["align"]), (2, 2, "center"))
        self.assertIsNone(top[2])
        self.assertIsNone(bottom[0])
        self.assertEqual(bottom[1]["align"], "right")
        self.assertEqual([s.get("number") for s in bottom[1]["spans"]], [4, None, 5])
        self.assertEqual(bottom[2]["spans"], [{"text": "x\n  y", "pre": True}])

    def test_table_blocks_preserve_separators_and_preformatted_whitespace(self):
        table, = self.render("<table>\n<tr><th>Title</th></tr>\n\n<tr><td><p>first</p><p>second</p>"
                             "<ul><li>A</li><li>B</li></ul><pre>x\n  y</pre></td></tr>\n</table>")
        spans = table["rows"][1][0]["spans"]
        self.assertEqual("".join(s["text"] for s in spans), "first\nsecond\nA\nB\nx\n  y")
        self.assertEqual([s["text"] for s in spans if s.get("bullet")], ["A", "B"])
        self.assertEqual(sum(1 for s in spans if s.get("blockBreak")), 4)
        self.assertEqual(spans[-1], {"text": "x\n  y", "pre": True})

    def test_table_nested_list_anchors_numbering_and_code(self):
        table, = self.render('<table><tr><td id="cell"><ol start="3"><li id="entry"><p><a href="#cell">one</a></p>'
                             '<p>more</p><ul><li>nested</li></ul></li><li><code>two</code></li></ol></td></tr></table>')
        spans = table["rows"][0][0]["spans"]
        self.assertEqual([s["id"] for s in spans if s.get("id")], ["cell", "entry"])
        content = [s for s in spans if s.get("listDepth")]
        self.assertEqual([s["listDepth"] for s in content], [1, 1, 2, 1])
        self.assertEqual([s.get("number") for s in content], [3, None, None, 4])
        self.assertTrue(content[2]["bullet"])
        self.assertTrue(content[3]["code"])
        self.assertNotIn("pre", content[3])

    def test_nested_table_is_readable_in_order(self):
        table, = self.render('<table><tr><td>A<table><tr><th>B</th><td><a href="#k">C</a></td></tr>'
                             '<tr><td>D</td><td>E</td></tr></table>F</td></tr></table>')
        self.assertIn("MD_HTML_TABLE_NESTED", self.codes)
        spans = table["rows"][0][0]["spans"]
        self.assertEqual("".join(span["text"] for span in spans), "A\nB\nC\nD\nE\nF")
        self.assertEqual(next(s["href"] for s in spans if s["text"] == "C"), "#k")

    def test_table_fallback_preserves_closed_details_and_only_resolves_once(self):
        blocks = self.render('Before\n\n<table><tr><td><img src="a.png"></td>'
                             '<td>Left<details><summary>Title</summary>Hidden</details>Right</td>'
                             '</tr></table>\n\nAfter')
        self.assertIn(("MD_HTML_TABLE_FLOW", "posts/example.md", 12), self.locations)
        self.assertEqual(summary_from_blocks(blocks), "Before Left Title Right After")
        self.assertEqual(self.images, ["a.png"])
        self.assertEqual(self.output.count("Hidden"), 1)
        self.assertFalse(blocks[1]["items"][0]["blocks"][2]["open"])

    def test_interactive_tabs_are_preserved_in_fallback(self):
        blocks = self.render('<table><tr><td>Begin\n\n:::tabs\n\n@tab A\n\nSelected\n\n'
                             '@tab B\n\nHidden\n\n:::\n\n</td></tr></table>\n\nEnd')
        self.assertIn("MD_HTML_TABLE_FLOW", self.codes)
        self.assertEqual(summary_from_blocks(blocks), "Begin Selected End")
        self.assertIn('"type": "tabs"', self.output)
        self.assertEqual(self.output.count("Hidden"), 1)

    def test_inline_closing_tag_does_not_capture_the_next_paragraph(self):
        for source in ("<div><details><summary>Title</summary>\n\n**Hidden**</details></div>",
                       "<details>\n<summary>Title</summary>\n\n**Hidden** text\n\n</details>"):
            with self.subTest(source=source):
                blocks = self.render(source + "\n\nAfter")
                self.assertFalse(self.codes)
                self.assertEqual(summary_from_blocks(blocks), "Title After")
                self.assertEqual(blocks[0]["blocks"][0]["spans"][0], {"text": "Hidden", "bold": True})

    def test_malformed_lists_and_tables_keep_siblings(self):
        cases = [
            ("MD_HTML_LIST", '<ul>Left<li>Middle</li>Right</ul>'),
            ("MD_HTML_TABLE", '<table>Left<tr><td>Middle</td></tr>Right</table>'),
            ("MD_HTML_TABLE", '<table><tbody><tr><td>Left</td>Middle<td>Right</td></tr></tbody></table>'),
            ("MD_HTML_TABLE", '<table><tr><td colspan="99999">Left</td><td>Middle</td><td>Right</td></tr></table>'),
        ]
        for code, source in cases:
            with self.subTest(source=source):
                blocks = self.render(source + "\n\nAfter")
                self.assertIn(code, self.codes)
                self.assertEqual(summary_from_blocks(blocks), "Left Middle Right After")

    def test_limits_fall_back_before_allocating_dense_table(self):
        blocks = self.render('<table><tr><td colspan="128">Header</td></tr>' +
                             '<tr><td>Body</td></tr>' * 128 + '</table>\n\nTail')
        self.assertIn("MD_HTML_TABLE", self.codes)
        self.assertFalse(any(block["type"] == "table" for block in blocks))
        self.assertEqual(self.output.count("Body"), 128)
        self.assertEqual(blocks[-1]["spans"][0]["text"], "Tail")
        blocks = self.render("<div>" * 800 + "Deep<script>secret</script>" + "</div>" * 800 + "\n\nTail")
        self.assertIn("MD_HTML_LIMIT", self.codes)
        self.assertEqual(summary_from_blocks(blocks), "Deep Tail")
        self.assertNotIn("secret", self.output)

    def test_pre_keeps_the_original_text_without_reinterpreting_markdown(self):
        literal = "\n\n# Heading\n\n  **bold**\n\n![alt](unused.png)\n\n::github{repo=\"a/b\"}\n\n"
        code, after = self.render("<div><pre><code>" + literal + "</code></pre></div>\n\nAfter")
        self.assertFalse(self.codes)
        self.assertFalse(self.images)
        self.assertEqual(code["code"], literal)
        self.assertEqual(after["spans"], [{"text": "After"}])
        table, = self.render("<table><tr><td><pre>before\n\n# Heading\n\nafter</pre></td></tr></table>")
        self.assertEqual(table["rows"][0][0]["spans"], [{"text": "before\n\n# Heading\n\nafter", "pre": True}])
        p, = self.render('X <code>**literal** ::github{repo="a/b"} {name}</code> Y', mdx=True)
        self.assertEqual(p["spans"][1], {"text": '**literal** ::github{repo="a/b"} {name}', "code": True})

    def test_hidden_content_never_reaches_the_body_or_resources(self):
        for tag in ("script", "style", "template", "head"):
            for prefix, suffix in [("<div>Before", "After</div>"), ("Before ", " After")]:
                with self.subTest(tag=tag, prefix=prefix):
                    blocks = self.render(prefix + f"<{tag}>private\n\n# private\n\n![alt](unused.png)\n\n"
                                         + f"</{tag}>" + suffix + "\n\nEnd")
                    self.assertIn("MD_HTML_HIDDEN", self.codes)
                    self.assertFalse(self.images)
                    self.assertNotIn("private", self.output)
                    self.assertEqual(summary_from_blocks(blocks).replace(" ", ""), "BeforeAfterEnd")
        example = chr(96) + "<script>literal</script>" + chr(96)
        inline, code = self.render(example + "\n\n~~~html\n<style>literal</style>\n~~~")
        self.assertFalse(self.codes)
        self.assertEqual(inline["spans"][0]["text"], "<script>literal</script>")
        self.assertEqual(code["code"], "<style>literal</style>\n")

    def test_hidden_content_can_begin_in_heading_or_pipe_table(self):
        for first in ("# Title <script>hide", "Title <script>hide\n---",
                      "| Title |\n| --- |\n| <script>hide |"):
            with self.subTest(first=first):
                blocks = self.render(first + "\n\nPRIVATE\n\n![hidden](private.png)\n\n</script>\n\n# After")
                self.assertIn("MD_HTML_HIDDEN", self.codes)
                self.assertFalse(self.images)
                self.assertNotIn("PRIVATE", self.output)
                self.assertEqual(summary_from_blocks(blocks), "Title After")
                self.assertEqual(blocks[-1]["id"], "after")

    def test_image_alt_excludes_non_visible_content(self):
        for tag in ("script", "style", "template", "head"):
            with self.subTest(tag=tag):
                image, = self.render(f'![A<{tag}>**PRIVATE**</{tag}>B](pic.png)')
                self.assertIn("MD_HTML_HIDDEN", self.codes)
                self.assertEqual(image["alt"], "AB")
                self.assertNotIn("PRIVATE", self.output)

    def test_mdx_html_expressions_are_masked_before_html_tokenization(self):
        for expression, fallback in [
            ('<ThirdParty onClick={() => show("PRIVATE")} title="Visible"/>', "Visible"),
            ('{call("}") + PRIVATE}', "〔动态内容〕"),
            ('{items.map(item => <b>PRIVATE</b>)}', "〔动态内容〕"),
        ]:
            with self.subTest(expression=expression):
                table, tail = self.render('<table><tr><td>Left' + expression +
                                          'Right</td></tr></table>\n\n# After', mdx=True)
                self.assertIn("MD_MDX_DYNAMIC", self.codes)
                self.assertNotIn("PRIVATE", self.output)
                self.assertEqual("".join(s["text"] for s in table["rows"][0][0]["spans"]),
                                 "Left" + fallback + "Right")
                self.assertEqual(tail["id"], "after")
        literal = '{call("}") + original}'
        ordinary, = self.render("<p>" + literal + "</p>")
        self.assertEqual(ordinary["spans"][0]["text"], literal)
        code, = self.render("<pre><code>" + literal + "</code></pre>", mdx=True)
        self.assertEqual(code["code"], literal)
        self.assertFalse(self.codes)

    def test_attributes_unknown_tags_and_active_links(self):
        blocks = self.render('<div class="raw" onclick="secret()">First\n'
                             '<unrecognized style="color:red"><p>Middle <a href="javascript:secret()">text</a>'
                             '</p></unrecognized>Last</div>')
        self.assertEqual(summary_from_blocks(blocks), "First Middle text Last")
        self.assertIn(("MD_HTML_TAG", "posts/example.md", 11), self.locations)
        self.assertIn("MD_HTML_ATTRIBUTE", self.codes)
        self.assertIn("MD_HTML_LINK", self.codes)
        for raw in ("secret", "javascript", "color:red", "raw"):
            self.assertNotIn(raw, self.output)

    def test_mdx_unknown_inline_components(self):
        blocks = self.render('Left <ThirdParty title="Caption"/> Right <Other label={private()} />', mdx=True)
        self.assertIn("MD_MDX_UNKNOWN", self.codes)
        self.assertEqual(blocks[0]["spans"][1]["text"], "Caption")
        self.assertIn("〔动态内容〕", self.output)
        self.assertNotIn("private", self.output)

    def test_block_media_keeps_source_anchor_and_fallback(self):
        video, anchor, body = self.render('<div><video poster="/film.webp"><source id="clip" src="/film.mp4">'
                                          '<p>备用说明</p></video></div>')
        self.assertFalse(self.codes)
        self.assertEqual(video["poster"], "/film.webp")
        self.assertEqual(video["src"], "/film.mp4")
        self.assertEqual(anchor, {"type": "anchor", "id": "clip"})
        self.assertEqual(body["spans"], [{"text": "备用说明"}])

    def test_video_poster(self):
        video, = self.render('<video src="/film.mp4" poster="https://example.org/cover.jpg"></video>', mdx=True)
        self.assertFalse(self.codes)
        self.assertEqual(video["poster"], "https://example.org/cover.jpg")
        self.assertEqual(self.images, [video["poster"]])
        video, = self.render('<div>\n<video src="/film.mp4" poster="../private.png"></video></div>')
        self.assertEqual(self.locations, {("MD_VIDEO_POSTER", "posts/example.md", 11)})
        self.assertFalse(self.images)
        self.assertNotIn("poster", video)
        self.assertEqual(video["src"], "/film.mp4")

    def test_media_is_static_in_table_and_unknown_iframe(self):
        table, link = self.render('<table><tr><td><video title="Film" src="/video.mp4"></video>'
                                  '<audio title="Song"><source src="/song.mp3"></audio></td></tr></table>\n\n'
                                  '<iframe src="https://example.org/unknown" title="External"></iframe>')
        self.assertIn("MD_HTML_TABLE_MEDIA", self.codes)
        self.assertIn("MD_HTML_MEDIA", self.codes)
        self.assertNotIn('"audio":', self.output)
        self.assertNotIn('"type": "video"', self.output)
        spans = table["rows"][0][0]["spans"]
        self.assertEqual([s["href"] for s in spans if "href" in s], ["/video.mp4", "/song.mp3"])
        self.assertEqual(link["spans"], [{"text": "External", "href": "https://example.org/unknown"}])
