from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from PIL import Image

from generator.build import article_json, changed_files, generate, prepare, publication
from generator.config import SOURCE, load_config
from generator.includes import expand_includes


class PublicationContract(unittest.TestCase):
    now = datetime(2026, 1, 1, tzinfo=timezone.utc)

    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name) / "content"
        self.output = Path(directory.name) / "www"
        (self.root / "posts").mkdir(parents=True)
        (self.root / "config").mkdir()

        # 使用独立的站点目录和配置，无需复制字体、媒体和已部署的正文。
        config = load_config()
        config["site"]["icon"] = ""
        config["profile"].update(avatar_url="", drawer_illustration="")
        config["friends"]["items"] = []
        config["music"].update(default_track_id="", tracks=[])
        config["fonts"]["files"] = []
        for key in ("desktop_light", "desktop_dark", "mobile_light", "mobile_dark"):
            config["banner"][key] = []
        for name, data in config.items():
            (self.root / f"config/{name}.json").write_text(json.dumps(data), encoding="utf8")

        for name, meta, body in [
            ("public", "", "Before\n\n:::grid\n文字\n:::\n\nAfter"),
            ("draft", "draft: true\n", "<Bad>PRIVATE</Bad>"),
            ("hidden", "hidden: true\n", "<Bad>PRIVATE</Bad>"),
            ("future", "published: 2099-01-01\n", "<Bad>PRIVATE</Bad>"),
            ("locked", "encrypted: true\nhideHomeContent: true\n", "PRIVATE\n\n<!-- @include: snippets/no.md -->"),
        ]:
            self.post(name, meta, body)

    def post(self, name, meta, body):
        published = "" if "published:" in meta else "published: 2024-01-01\n"
        text = f"---\ntitle: Demo\n{published}{meta}---\n{body}"
        (self.root / f"posts/{name}.md").write_text(text, encoding="utf8")

    def preview(self):
        return prepare(self.root, self.output, load_config(self.root), self.now)

    def snapshot(self):
        return {p.relative_to(self.output): p.read_bytes() for p in self.output.rglob("*") if p.is_file()}

    def test_visibility_first(self):
        files = self.preview()
        self.assertFalse(self.output.exists())
        posts = {p["id"]: p for p in files["posts"]}
        self.assertEqual(set(posts), {"public", "locked"})
        self.assertIsNone(posts["locked"]["body_url"])
        self.assertIsNone(posts["locked"]["word_count"])
        self.assertEqual(posts["public"]["description"], "Before 文字 After")
        self.assertEqual(posts["public"]["word_count"], 4)
        warning, = files.diagnostics
        self.assertEqual((warning.path, warning.line, warning.code), ("posts/public.md", 7, "MD_GRID_MIXED"))
        document, = [v for k, v in files.items() if k.startswith("articles/")]
        self.assertEqual(json.loads(article_json(document))["schemaVersion"], 1)
        public = json.dumps(files, ensure_ascii=False)
        for private in ("PRIVATE", "MD_GRID_MIXED", "snippets/no.md", "posts/public.md"):
            self.assertNotIn(private, public)

    def test_archive_and_sidebar_only_count_public_posts(self):
        self.post("pinned", "published: 2023-01-01\npinned: true\ncategory: News\ntags: [Qt, Qt, Markdown]\n", "Headline")
        self.post("recent", "published: 2025-06-01\ncategory: News\ntags: [Qt]\n", "Recent post")
        site = self.preview()
        self.assertEqual([p["id"] for p in site["posts"]][:2], ["pinned", "recent"])
        self.assertEqual(site["archive"]["year"], [
            {"name": "2025", "posts": ["recent"]}, {"name": "2024", "posts": ["locked", "public"]},
            {"name": "2023", "posts": ["pinned"]},
        ])
        self.assertEqual(site["archive"]["tag"][-1], {"name": "Qt", "posts": ["recent", "pinned"]})
        self.assertEqual({tag["name"]: tag["count"] for tag in site["tags"]}, {"Qt": 2, "Markdown": 1})
        self.assertEqual(site["stats"]["posts"], 4)
        self.assertEqual(site["calendar"], [{"date": "2023-01-01", "count": 1}, {"date": "2024-01-01", "count": 2},
                                            {"date": "2025-06-01", "count": 1}])

    def test_friends_publish_local_avatars_and_distinct_tags_without_changing_source(self):
        avatar = self.output / "Images/Friends/头像#1.png"
        avatar.parent.mkdir(parents=True)
        Image.new("RGB", (2, 2)).save(avatar)
        config = load_config(self.root)
        items = [
            dict(title="B", description="Demo", url="https://www.Example.org/blog?q=1",
                 avatar_url="/Images/Friends/头像#1.png", tags=[" Theme ", "blog", "Theme"]),
            dict(title="A", description="", url="http://a.example:8080", avatar_url="", tags=["Design", "blog"]),
        ]
        config["friends"].update(items=items, page_size=1)
        files = prepare(self.root, self.output, config, self.now)
        plan = publication(self.output, config, files)
        friends = json.loads(plan[self.output / "config/friends.json"])
        self.assertEqual(friends["page_size"], 1)
        self.assertEqual(friends["tags"], ["blog", "Design", "Theme"])
        first, second = friends["items"]
        self.assertEqual([first["host"], second["host"]], ["example.org", "a.example"])
        self.assertEqual(first["tags"], ["Theme", "blog"])
        version = hashlib.sha256(avatar.read_bytes()).hexdigest()[:12]
        self.assertEqual(first["avatar_url"], f"Images/Friends/%E5%A4%B4%E5%83%8F%231.png?v={version}")
        self.assertEqual(second["avatar_url"], "")
        self.assertNotIn("host", items[0])
        self.assertEqual(items[0]["tags"], [" Theme ", "blog", "Theme"])

    def test_legacy_site_has_an_empty_friends_page(self):
        (self.root / "config/friends.json").unlink()
        friends = self.preview()["friends"]
        self.assertEqual(friends, {"title": "友链", "description": "", "page_size": 12, "items": [], "tags": []})

    def test_invalid_friends_are_rejected_before_publication(self):
        config = load_config(self.root)
        friend = dict(title="Demo", description="", url="https://example.org", avatar_url="", tags=[])
        for invalid in [
            {"url": ""}, {"url": "/relative"}, {"url": "//example.org"}, {"url": "javascript:void(0)"},
            {"url": "https://bad host"}, {"url": "https://a.example:80888"},
            {"avatar_url": "missing.png"}, {"avatar_url": "https://example.org/avatar.png"},
            {"avatar_url": "../content/config/friends.json"}, {"tags": [" "]},
        ]:
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, "友链"):
                config["friends"]["items"] = [{**friend, **invalid}]
                prepare(self.root, self.output, config, self.now)
        self.assertFalse(self.output.exists())

    def test_invalid_site_settings_prevent_publication(self):
        for section, changes in [
            ("site", {"timezone": "Unknown/Region"}),
            ("site", {"icon": "../content/config/site.json"}),
            ("display", {"texture_opacity": 1.1}),
            ("display", {"hue": True}),
            ("article", {"related_count": -1}),
            ("friends", {"page_size": 0}),
            ("music", {"default_track_id": "missing"}),
            ("footer", {"copyright": "{unknown}"}),
            ("sidebar", {"left": ["tags"], "right": ["tags"]}),
            ("top_bar", {"links": [{"label": "parent", "url": "/a", "children": [{"label": "child"}]}]}),
        ]:
            with self.subTest(section=section, changes=changes):
                config = load_config(self.root)
                config[section].update(changes)
                with self.assertRaises(ValueError):
                    prepare(self.root, self.output, config, self.now)
        self.assertFalse(self.output.exists())

    def test_snippet_expanded_once_per_visible_body(self):
        (self.root / "snippets").mkdir()
        (self.root / "snippets/api.md").write_text("## Included API\n\nShared body.", encoding="utf8")
        for slug, meta in [("public", ""), ("manual", "description: Custom\n"), ("secret", "encrypted: true\n")]:
            self.post(slug, meta, "<!-- @include: src/content/snippets/api.md -->")
        with patch("generator.article.expand_includes", wraps=expand_includes) as expand:
            site = self.preview()
            self.assertEqual(expand.call_count, 2)
        posts = {p["id"]: p for p in site["posts"]}
        self.assertEqual(posts["public"]["word_count"], 4)
        self.assertEqual(posts["public"]["description"], "Included API Shared body.")
        self.assertEqual(posts["manual"]["description"], "Custom")
        self.assertEqual(posts["secret"]["description"], "")
        self.assertIsNone(posts["secret"]["body_url"])

    def test_body_is_validated_once_and_published_with_its_hash(self):
        config = load_config(self.root)
        with patch("generator.build.article_json", wraps=article_json) as encode:
            files = prepare(self.root, self.output, config, self.now)
            plan = publication(self.output, config, files)
            encode.assert_called_once()
        post = next(p for p in files["posts"] if p["body_url"])
        path, version = post["body_url"].split("?v=")
        self.assertEqual(hashlib.sha256(plan[self.output / path].encode()).hexdigest()[:12], version)

    def test_strict_check_is_optional(self):
        command = [sys.executable, "-B", "-X", "utf8", "-m", "generator.build",
                   "--source", str(self.root), "--output", str(self.output)]
        for flags in (["--check"], ["--check", "--strict-markdown"], ["--strict-markdown"]):
            with self.subTest(flags=flags):
                result = subprocess.run(command + flags, cwd=SOURCE.parent, capture_output=True,
                                        encoding="utf8", timeout=45)
                self.assertEqual(result.returncode, int("--strict-markdown" in flags), result.stderr)
                self.assertIn("posts/public.md:7 [MD_GRID_MIXED]", result.stderr)
                self.assertNotIn("PRIVATE", result.stderr)
                self.assertFalse(self.output.exists())

    def test_broken_generator_cannot_replace_existing_site(self):
        generate(self.root, self.output, self.now)
        before = self.snapshot()
        self.assertIn(Path("config/posts.json"), before)
        self.post("new", "", "Should not reach existing site")
        broken = [{"type": "grid", "columns": 0, "images": []}]
        for patch_args, reason in [
            ({"return_value": broken}, r"posts/public\.md.*\$\.blocks\[1\]\.columns"),
            ({"side_effect": ValueError("broken parser")}, r"posts/public\.md.*MD_INTERNAL"),
        ]:
            with self.subTest(reason=reason), patch("generator.article.container", **patch_args):
                with self.assertRaisesRegex(ValueError, reason):
                    generate(self.root, self.output, self.now)
                self.assertEqual(self.snapshot(), before)

    def test_republishing_removes_only_unused_generated_files(self):
        assets = self.root / "post-assets"
        assets.mkdir()
        Image.new("RGB", (2, 2)).save(assets / "shared.png")
        for slug in ("public", "mirror"):
            self.post(slug, "", "Visible\n\n![shared](shared.png)")
        first = generate(self.root, self.output, self.now)
        self.assertEqual(changed_files(publication(self.output, load_config(self.root), first)), {})
        paths = {p["id"]: self.output / p["body_url"].split("?")[0] for p in first["posts"] if p["body_url"]}
        self.assertEqual(set(paths), {"public", "mirror"})
        self.assertTrue(all(path.is_file() for path in paths.values()))
        shared, = (self.output / "Images/Imported").glob("*.png")
        custom = shared.with_name("my-own.png")
        custom.write_bytes(b"unmanaged")

        self.post("public", "encrypted: true\n", "Private")
        generate(self.root, self.output, self.now)
        self.assertFalse(paths["public"].exists())
        self.assertTrue(paths["mirror"].is_file())
        self.assertTrue(shared.is_file())
        self.post("mirror", "draft: true\n", "Unpublished")
        generate(self.root, self.output, self.now)
        self.assertFalse(paths["mirror"].exists())
        self.assertFalse(shared.exists())
        self.assertEqual(custom.read_bytes(), b"unmanaged")

    def test_cover_recovery_and_asset_selection(self):
        assets = self.root / "post-assets"
        assets.mkdir()
        Image.new("RGB", (1, 1)).save(assets / "cover.png")
        Image.new("RGB", (2, 2)).save(assets / "discarded.png")
        for name, cover in (("good", "cover.png"), ("bad", "https://[invalid")):
            self.post(name, f"cover: '{cover}'\n", "正文")
        # 候选图片已解析，但所在扩展失败，最终正文中只留下其他块。
        def discarded(_node, parser):
            parser.picture({"src": "discarded.png"}, "unused")
            raise ValueError("bad grid")

        with patch("generator.article.container", side_effect=discarded) as fail:
            files = self.preview()
            fail.assert_called_once()
        self.assertIn("MD_INTERNAL", {d.code for d in files.diagnostics})
        posts = {p["id"]: p for p in files["posts"]}
        self.assertIsNone(posts["bad"]["cover_url"])
        self.assertEqual([d.code for d in files.diagnostics if d.path == "posts/bad.md"], ["MD_COVER"])
        self.assertEqual(files.images, {self.output / posts["good"]["cover_url"]: (assets / "cover.png").read_bytes()})
