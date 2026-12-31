"""编辑器导入前的标识冲突与默认标题。"""
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from generator.posts import destination, post_id, suggested_title


class PostImport(unittest.TestCase):
    def test_flat_files_and_directories_share_one_slug_namespace(self):
        with TemporaryDirectory() as tmp:
            posts = Path(tmp)
            (posts / "Existing.md").write_text("keep", encoding="utf8")
            (posts / "Demo.MDX").touch()
            (posts / "Folder").mkdir()
            for slug in ("Existing", "existing", "demo", "Folder", "folder", "../outside", "a/b", "", "CON", "com1"):
                with self.subTest(slug=slug), self.assertRaises(ValueError):
                    destination(posts, slug, ".mdx")

    def test_import_uses_relative_slug_and_first_heading(self):
        with TemporaryDirectory() as tmp:
            posts = Path(tmp)
            path = destination(posts, "文章-1", ".MDX")
            self.assertEqual(path, posts / "文章-1/index.mdx")
            self.assertEqual(post_id(path.relative_to(posts)), "文章-1")
            self.assertEqual(suggested_title("## Subtitle\n\n# Main", path), "Main")
            self.assertEqual(suggested_title("No title", path), "文章-1")
