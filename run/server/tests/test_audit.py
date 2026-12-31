import unittest
from generator.article import Article


def blocks(source):
    return Article(lambda s: {"url": s}, None).parse(source)["blocks"]


class Audit(unittest.TestCase):
    def test_cross_block(self):
        d, after = blocks("<details>\n<summary>Hi</summary>\n\n**Important** text\n\n</details>\n\nEnd")
        self.assertTrue(d["blocks"][0]["spans"][0]["bold"])
        self.assertEqual(after["spans"][0]["text"], "End")
        t, = blocks("<table>\n<tr><th>Title</th></tr>\n\n<tr><td><p>first</p><p>second</p><ul><li>A</li><li>B</li></ul><pre>x\n  y</pre></td></tr>\n</table>")
        self.assertEqual("".join(s["text"] for s in t["rows"][1][0]["spans"]), "first\nsecond\nA\nB\nx\n  y")

        spans = t["rows"][1][0]["spans"]
        self.assertEqual([s["text"] for s in spans if s.get("bullet")], ["A", "B"])
        self.assertEqual(sum(1 for s in spans if s.get("blockBreak")), 4)
        self.assertEqual(spans[-1], {"text":"x\n  y", "pre":True})

    def test_table_list_blocks(self):
        table, = blocks('<table><tr><td id="cell"><ol start="3"><li id="entry"><p><a href="#cell">one</a></p>'
                        '<p>more</p><ul><li>nested</li></ul></li><li><code>two</code></li></ol></td></tr></table>')
        spans = table["rows"][0][0]["spans"]
        self.assertEqual([s["id"] for s in spans if s.get("id")], ["cell","entry"])
        content = [s for s in spans if s.get("listDepth")]
        self.assertEqual([s["listDepth"] for s in content], [1,1,2,1])
        self.assertEqual([s.get("number") for s in content], [3,None,None,4])
        self.assertTrue(content[2]["bullet"])
        self.assertTrue(content[3]["code"])
        self.assertNotIn("pre", content[3])

    def test_anchors(self):
        h,l,i = blocks('## ![A](a) Install\n\n<ul><li id="ref">text</li></ul>\n\n![A [+a]](x)\n\n[+a]: secret')
        self.assertEqual(h["id"],"-install")
        self.assertEqual(l["items"][0]["blocks"][0]["id"],"ref")
        self.assertEqual(i["alt"],"A [+a]")

    def test_cjk(self):
        p, = blocks("分别介绍了**概念甲(A)**和**概念乙(B)**两种方案。请读**[例](#url)**说明或**看 `ABC`**内容。")
        self.assertEqual([s["text"] for s in p["spans"] if s.get("bold")],["概念甲(A)","概念乙(B)","例","看 ","ABC"])
        p, = blocks(r"foo_bar_baz a*(b)*c \*\*术语(A)\*\* 2 * (3 + 4) * 5")
        self.assertTrue(all(len(s)==1 for s in p["spans"]))

    def test_literal(self):
        for value in ['::youtube{id="invalid" title="A"}','::youtube{id="5gIf0_xpFPI"}',':audio-reader[Hi]{src="a.wav"}',
                      '===abc===','==  ==','==abc=={.unknown}', '*[-API]: bad', '*['+'a'*49+']: invalid']:
            self.assertEqual(blocks(value)[0]["spans"],[dict(text=value)])
        a,b=blocks('*[API]: one\n\n*[API]: duplicate\n\nAPI')
        self.assertEqual(a['spans'],[dict(text='*[API]: duplicate')])
        self.assertEqual(b['spans'][0]['tooltip'],'one')
        self.assertEqual(blocks('::: collapse expanded\n- A\n\n  Body\n:::')[0]['type'],'paragraph')
        self.assertEqual(blocks('==abc=={.TIP}')[0]['spans'][0]['mark'],'tip')

    def test_math(self):
        p,b=blocks(r"Before $$x+y$$ after"+'\n\n$$a+b=c$$')
        self.assertEqual(p["spans"],[dict(text="Before "),dict(text="x+y",formula=True),dict(text=" after")])
        self.assertEqual(b["type"],"equation")

    def test_tabs(self):
        def tabs(a,b):
            return blocks(':::tabs{sync="env"}\n\n@tab:active '+a+'\n\nApple\n\n@tab:active '+b+'\n\nOrange\n\n:::')
        t,=tabs('**One**#one','Two #hash')
        self.assertEqual(t['id'],'env')
        self.assertEqual([i['open'] for i in t['items']],[True,False])
        self.assertEqual(t['items'][0]['spans'],[dict(text='One',bold=True)])
        self.assertEqual(t['items'][1]['title'],'Two #hash')
        for a,b in [('One#same','Two#same'),('One\nBody','Two')]:
            self.assertEqual([p["type"] for p in tabs(a,b)],["paragraph"]*4)
        d,h = blocks(":::details[**Bold** and `abc`]\n\nTest\n:::\n\n<details><summary><strong>S</strong></summary>Body</details>")
        self.assertTrue(d["spans"][-1]["code"])
        self.assertTrue(h["spans"][0]["bold"])

    def test_image_lines(self):
        p,img,q,pair,a,text,b=blocks('before\n![图 w-40%](a "Caption")\nafter\n\n![one](x) ![two](y)\n\n:::grid{columns="2"}\n![A](a)\n\nText\n\n![B](b)\n:::')
        self.assertEqual(img['title'],'Caption')
        self.assertEqual(img['percent'],40)
        self.assertEqual([p['type'],q['type'],pair['type']],['paragraph']*3)
        self.assertEqual([s['url'] for s in pair['spans'] if 'url' in s],['x','y'])
        self.assertEqual((a["url"], text["spans"], b["url"]), ("a", [{"text": "Text"}], "b"))
        a,b=blocks('<img src="a" alt="Alt w-40%" title="T" data-no-enhance />\n\n<img src="b" width="45%" />')
        self.assertEqual((a['alt'],a['percent'],a['title'],a['tooltip']),('Alt w-40%',0,'','T'))
        self.assertEqual(b['percent'],45)
        self.assertEqual(blocks("X\nY  \nZ")[0]['spans'],[{'text':t} for t in 'X Y\nZ'])

    def test_summaries(self):
        from generator.markdown_text import summary_from_markdown as summary
        self.assertEqual(summary('答案是 :spoiler[42 **hidden**]。'),'答案是 …。')
        self.assertEqual(summary('正文[+n]。\n\n[+n]: **hidden**'),'正文。')
        self.assertEqual(summary(':::tabs\n\n@tab A\n\nhidden\n\n@tab:active B\n\nshow\n\n:::'),'show')
        self.assertEqual(summary('<details><summary>X</summary>\n\nsecret\n\n</details>'),'X')
        self.assertEqual(summary('first **strong** and [link](foo) \n\n~~~\ncode\n~~~'),'first strong and link')
        self.assertEqual(summary('test ![abc](image.png) https://example.org'),'test')

    def test_publication(self):
        from generator.build import SOURCE,OUTPUT,prepare,load_config
        from pathlib import Path
        from tempfile import TemporaryDirectory
        from shutil import copytree
        from unittest.mock import patch
        from generator.includes import expand_includes
        with TemporaryDirectory() as temp:
            source=Path(temp)
            (source/'posts').mkdir()
            copytree(SOURCE/'snippets',source/'snippets')
            for key,extra in (('auto',''),('manual','description: Custom\n'),('secret','encrypted: true\n')):
                (source/'posts'/(key+'.md')).write_text('---\ntitle: Example\npublished: 2025-01-01\n'+extra+'---\n<!-- @include: src/content/snippets/include-example.md -->',encoding='utf8')
            with patch('generator.article.expand_includes',wraps=expand_includes) as expand:
                site=prepare(source,OUTPUT,load_config())
                self.assertEqual(expand.call_count,2)
            posts={p['id']:p for p in site['posts']}
            self.assertEqual(posts['auto']['word_count'],18)
            self.assertIn('Included API',posts['auto']['description'])
            self.assertEqual(posts['manual']['description'],'Custom')
            self.assertEqual(posts['secret']['description'],'')
            self.assertIsNone(posts['secret']['body_url'])

    def test_formula_cache(self):
        import json
        from tempfile import TemporaryDirectory
        from pathlib import Path
        from unittest.mock import patch
        from generator.figures import render_figures
        def article(source="x"):
            return {"articles/post-test":{"blocks":[{"text":source,"formula":True}]}}
        png = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII="
        with TemporaryDirectory() as tmp, patch("generator.figures._render", return_value=[dict(mask=png, whiteInk=png)]) as render:
            root=Path(tmp)
            path=root/'config/articles/post-test.json'
            path.parent.mkdir(parents=True)
            a=article()
            render_figures(a,root)
            path.write_text(json.dumps(a["articles/post-test"]))
            b=article()
            render_figures(b,root)
            self.assertEqual(a,b)
            render.assert_called_once()
            render_figures(article('y'),root)
            d=article()
            d['articles/post-test']['blocks'][0].update(type='equation')
            render_figures(d,root)
            with patch('generator.figures._formula_version',return_value=b"new"):
                render_figures(article(),root)
            a["articles/post-test"]["blocks"][0]['whiteInk']='bad'
            path.write_text(json.dumps(a["articles/post-test"]))
            render_figures(article(),root)
            self.assertEqual(render.call_count,5)
