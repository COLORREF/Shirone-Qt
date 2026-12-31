from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from PIL import Image

from generator.build import article_json, generate, prepare, publication
from generator.config import SOURCE, OUTPUT, load_config


class PublicationContract(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        (self.root / "posts").mkdir()
        shutil.copytree(SOURCE / "config", self.root / "config")
        for name, meta, body in [
            ("public", "", "Before\n\n:::grid\n文字\n:::\n\nAfter"),
            ("draft", "draft: true\n", "<Bad>PRIVATE</Bad>"),
            ("hidden", "hidden: true\n", "<Bad>PRIVATE</Bad>"),
            ("future", "published: 2099-01-01\n", "<Bad>PRIVATE</Bad>"),
            ("locked", "encrypted: true\nhideHomeContent: true\n", "PRIVATE\n\n<!-- @include: snippets/no.md -->"),
        ]:
            published = "" if "published:" in meta else "published: 2024-01-01\n"
            text = f"---\ntitle: Demo\n{published}{meta}---\n{body}"
            (self.root / f"posts/{name}.md").write_text(text, encoding="utf8")

    def test_visibility_first(self):
        files = prepare(self.root, OUTPUT, load_config(self.root), datetime(2026, 1, 1, tzinfo=timezone.utc))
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

    def test_body_is_validated_once_and_published_with_its_hash(self):
        config = load_config(self.root)
        with patch("generator.build.article_json", wraps=article_json) as encode:
            files = prepare(self.root, OUTPUT, config)
            plan = publication(OUTPUT, config, files)
            encode.assert_called_once()
        post = next(p for p in files["posts"] if p["body_url"])
        path, version = post["body_url"].split("?v=")
        self.assertEqual(hashlib.sha256(plan[OUTPUT / path].encode()).hexdigest()[:12], version)

    def test_strict_check_is_optional(self):
        command = [sys.executable, "-B", "-X", "utf8", "-m", "generator.build", "--source", str(self.root), "--check"]
        for strict in (False, True):
            result = subprocess.run(command + (["--strict-markdown"] if strict else []), cwd=SOURCE.parent,
                                    capture_output=True, encoding="utf8", timeout=45)
            self.assertEqual(result.returncode, int(strict), result.stderr)
            self.assertIn("posts/public.md:7 [MD_GRID_MIXED]", result.stderr)
            self.assertNotIn("PRIVATE", result.stderr)

    def test_broken_generator_cannot_replace_existing_site(self):
        broken = [{"type": "grid", "columns": 0, "images": []}]
        for patch_args, reason in [
            ({"return_value": broken}, r"posts/public\.md.*\$\.blocks\[1\]\.columns"),
            ({"side_effect": ValueError("broken parser")}, r"posts/public\.md.*MD_INTERNAL"),
        ]:
            with self.subTest(reason=reason), patch("generator.article.container", **patch_args):
                with patch("generator.build.write_files") as publish:
                    with self.assertRaisesRegex(ValueError, reason):
                        generate(self.root, OUTPUT)
                    publish.assert_not_called()

    def test_cover_recovery_and_asset_selection(self):
        assets = self.root / "post-assets"
        assets.mkdir()
        Image.new("RGB", (1, 1)).save(assets / "cover.png")
        Image.new("RGB", (2, 2)).save(assets / "discarded.png")
        for name, cover in (("good", "cover.png"), ("bad", "https://[invalid")):
            text = f"---\ntitle: Demo\npublished: 2024-01-01\ncover: '{cover}'\n---\n正文"
            (self.root / f"posts/{name}.md").write_text(text, encoding="utf8")
        # 候选图片已解析，但所在扩展失败，最终正文中只留下其他块。
        def discarded(_node, parser):
            parser.picture({"src": "discarded.png"}, "unused")
            raise ValueError("bad grid")

        with patch("generator.article.container", side_effect=discarded) as fail:
            files = prepare(self.root, OUTPUT, load_config(self.root))
            fail.assert_called_once()
        self.assertIn("MD_INTERNAL", {d.code for d in files.diagnostics})
        posts = {p["id"]: p for p in files["posts"]}
        self.assertIsNone(posts["bad"]["cover_url"])
        self.assertEqual([d.code for d in files.diagnostics if d.path == "posts/bad.md"], ["MD_COVER"])
        self.assertEqual(files.images, {OUTPUT / posts["good"]["cover_url"]: (assets / "cover.png").read_bytes()})
