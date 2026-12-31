"""固定小样本验证排序规则，真实站点只校验跨文件约束。"""
from datetime import datetime
import hashlib
import json
import unittest

from generator.config import OUTPUT
from generator.contract import validate_article
from generator.reading import add_reading_links, license_override, stable_rank


def post(slug, day, *tags, category="未分类", series=None):
    return {"id": slug, "published_at": f"2026-01-{day:02d}", "category_name": category,
            "tags": list(tags), "series_id": series}


class ReadingTests(unittest.TestCase):
    def test_series_overrides_only_internal_directions(self):
        posts = [post("pin", 1), post("b", 3, series="guide"), post("other", 2),
                 post("a", 4, series="guide"), post("last", 1)]
        add_reading_links(posts, {"a": 1, "b": 2}, {"related_count": 0, "random_count": 0})
        self.assertEqual([(p["reading"]["prev"], p["reading"]["next"]) for p in posts],
                         [("b", None), ("a", "pin"), ("a", "b"), ("last", "b"), (None, "a")])
        for item in posts:
            self.assertEqual(item["reading"]["related"], [])
            self.assertEqual(item["reading"]["random"], [])

    def test_recommendations_rank_rare_tags_then_break_ties_by_index(self):
        posts = [post("root", 5, "common", "rare", category="Docs"),
                 post("first", 4, "COMMON"), post("second", 3, "common"),
                 post("rare", 2, "rare"), post("category", 1, category="docs"), post("other", 1)]
        options = {"related_count": 5, "random_count": 2}
        add_reading_links(posts, {}, options)
        before = [p["reading"] for p in posts]
        self.assertEqual(before[0]["related"], ["rare", "first", "second", "category"])
        self.assertEqual(before[0]["random"], ["other"])
        add_reading_links(posts, {}, options)
        self.assertEqual([p["reading"] for p in posts], before)
        add_reading_links(posts[:1], {}, options)
        self.assertEqual(posts[0]["reading"], {"prev": None, "next": None, "related": [], "random": []})
        self.assertEqual(stable_rank("中文😀"), 2437806608)

    def test_license_exports_only_known_fields(self):
        def license_for(value):
            defaults = {"license_enabled": True, "license_name": "CC", "license_url": "https://example.org/"}
            return license_override(value, defaults, "demo")

        self.assertFalse(license_for(False)["enabled"])
        self.assertEqual(license_for("MIT")["name"], "MIT")
        self.assertEqual(license_for({"author": "李"})["author"], "李")
        result = license_for({"author": {"name": "Author", "url": "https://example.com"},
                              "source": "https://example.com/a", "private": "x"})
        self.assertNotIn("private", result)
        self.assertEqual(result["author_url"], "https://example.com")
        self.assertEqual(result["source"], "https://example.com/a")
        for invalid in ({"url": "javascript:bad"}, {"author": {"url": "file:///tmp"}}, {"source": "//site"}):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                license_for(invalid)


class PublishedIndex(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.config = OUTPUT / "config"
        cls.posts = json.loads((cls.config / "posts.json").read_text(encoding="utf8"))

    def test_reading_targets_exist_and_recommendations_are_disjoint(self):
        options = json.loads((self.config / "post_list.json").read_text(encoding="utf8"))["article"]
        ids = {p["id"] for p in self.posts}
        self.assertEqual(len(ids), len(self.posts))
        order = [(not p["pinned"], -datetime.fromisoformat(p["published_at"]).timestamp(), p["id"])
                 for p in self.posts]
        self.assertEqual(order, sorted(order))
        for item in self.posts:
            with self.subTest(slug=item["id"]):
                links = item["reading"]
                suggestions = links["related"] + links["random"]
                self.assertEqual(len(suggestions), len(set(suggestions)))
                self.assertLessEqual(len(links["related"]), options["related_count"])
                self.assertLessEqual(len(links["random"]), options["random_count"])
                targets = suggestions + [links[k] for k in ("prev", "next") if links[k] is not None]
                self.assertLessEqual(set(targets), ids - {item["id"]})

    def test_body_versions_match_public_files(self):
        bodies = set()
        for post in self.posts:
            with self.subTest(slug=post["id"]):
                if post["encrypted"]:
                    self.assertIsNone(post["body_url"])
                    continue
                self.assertRegex(post["body_url"], r"^config/articles/post-[0-9a-f]{16}\.json\?v=[0-9a-f]{12}$")
                path, version = post["body_url"].split("?v=")
                body = OUTPUT / path
                # 检出时 Git 可能转换换行，版本号按生成器写入的 LF 文本计算。
                text = body.read_text(encoding="utf8")
                self.assertEqual(hashlib.sha256(text.encode()).hexdigest()[:12], version)
                validate_article(json.loads(text))
                self.assertNotIn(body, bodies)
                bodies.add(body)
        self.assertEqual(bodies, set((self.config / "articles").glob("post-*.json")))
