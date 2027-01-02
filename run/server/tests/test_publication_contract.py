from datetime import datetime, timezone
import hashlib
from io import BytesIO
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from PIL import Image

from generator.build import article_json, changed_files, generate, prepare, publication
from generator.config import OUTPUT, SOURCE, load_config
from generator.file_plan import FileCopy, preview_text, write_files
from generator.includes import expand_includes
from generator.video_frames import poster_frame
from generator.video_posters import MAX_SIDE, POSTER_DIR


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
        config["anime"]["items"] = []
        config["compass"]["groups"] = []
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

    def moment(self, name, meta, body=""):
        path = self.root / f"moments/{name}.md"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(f"---\n{meta}\n---\n{body}", encoding="utf8")

    def preview(self):
        return prepare(self.root, self.output, load_config(self.root), self.now)

    def snapshot(self):
        return {p.relative_to(self.output): p.read_bytes() for p in self.output.rglob("*") if p.is_file()}

    def test_imported_video_poster_follows_the_public_article(self):
        picture = self.root / "post-assets/封面.png"
        picture.parent.mkdir()
        Image.new("RGB", (10, 8), "green").save(picture)
        self.post("public", "", '::artplayer{src="/clip.mp4" title="预告" poster="./封面.png"}')
        site = generate(self.root, self.output, self.now)
        document, = [v for k, v in site.items() if k.startswith("articles/")]
        poster = document["blocks"][0]["poster"]
        self.assertTrue(poster.startswith("Images/Imported/"))
        self.assertEqual((self.output / poster).read_bytes(), picture.read_bytes())
        self.assertFalse(site.diagnostics)
        self.post("public", "encrypted: true\n", "PRIVATE")
        generate(self.root, self.output, self.now)
        self.assertFalse((self.output / poster).exists())

    def test_local_video_poster_is_shared_cached_and_unpublished(self):
        clip = self.output / "短片 1.mp4"
        clip.parent.mkdir()
        clip.write_bytes((OUTPUT / "Images/Posts/markdown-gallery/countdown.mp4").read_bytes())
        self.post("public", "", '> ::artplayer{src="/短片%201.mp4?v=2" title="倒计时"}')
        self.moment("feed", "published: 2024-01-01", '<video><source src="/短片%201.mp4#t=1"></video>')
        before = self.snapshot()
        with patch("generator.video_posters.poster_frame", wraps=poster_frame) as extract:
            files = self.preview()
            extract.assert_called_once_with(clip.resolve(), 0, False, MAX_SIDE)
        self.assertFalse(files.diagnostics)
        self.assertEqual(before, self.snapshot())
        article, = [v for k, v in files.items() if k.startswith("articles/")]
        video = article["blocks"][0]["blocks"][0]
        self.assertEqual(video["duration_seconds"], 6)
        self.assertEqual(files["moments"]["items"][0]["blocks"][0]["duration_seconds"], 6)
        poster = self.output / video["poster"]
        self.assertEqual(poster.parent, self.output / POSTER_DIR)
        self.assertEqual(video["poster"], files["moments"]["items"][0]["blocks"][0]["poster"])
        with Image.open(BytesIO(files.images[poster])) as image:
            self.assertEqual((image.format, image.size), ("WEBP", (960, 540)))
            self.assertGreater(image.convert("L").getextrema()[1], 100)
        write_files(publication(self.output, load_config(self.root), files))
        with patch("generator.video_posters.poster_frame") as extract:
            cached = self.preview()
            extract.assert_not_called()
        self.assertFalse(changed_files(publication(self.output, load_config(self.root), cached)))

        poster.write_bytes(b"broken")
        repaired = generate(self.root, self.output, self.now)
        self.assertEqual(repaired.images[poster], files.images[poster])
        with clip.open("ab") as stream:
            stream.write(b"changed")
        with patch("generator.video_posters.poster_frame", wraps=poster_frame) as extract:
            updated = generate(self.root, self.output, self.now)
            extract.assert_called_once()
        self.assertFalse(poster.exists())
        updated_poster = self.output / updated["moments"]["items"][0]["blocks"][0]["poster"]
        self.assertNotEqual(updated_poster, poster)
        self.post("public", "encrypted: true\n", "PRIVATE")
        self.assertIn(updated_poster, self.preview().images)
        self.moment("feed", "draft: true")
        unrelated = poster.with_name("manual.webp")
        unrelated.write_bytes(b"keep")
        generate(self.root, self.output, self.now)
        self.assertFalse(updated_poster.exists())
        self.assertTrue(clip.exists() and unrelated.exists())

    def test_video_options_share_only_matching_posters_across_articles_and_moments(self):
        self.output.mkdir()
        clip = self.output / "clip.mp4"
        clip.write_bytes((OUTPUT / "Images/Posts/markdown-gallery/countdown.mp4").read_bytes())
        self.post("public", "", '::artplayer{src="/clip.mp4" title="默认"}\n\n'
                  '::artplayer{src="/clip.mp4" title="定时" poster_time="3.5"}\n\n'
                  '::artplayer{src="/clip.mp4" title="跳过" poster_time="3.50" poster_skip_solid="true"}')
        self.moment("feed", "published: 2024-01-01",
                    '<video data-poster-time="3.500" data-poster-skip-solid="true"><source src="/clip.mp4"></video>')
        with patch("generator.video_posters.poster_frame", wraps=poster_frame) as extract:
            files = generate(self.root, self.output, self.now)
            self.assertEqual(extract.call_count, 3)
            extract.assert_any_call(clip.resolve(), 3500, True, MAX_SIDE)
        self.assertFalse(files.diagnostics)
        article, = [v for k, v in files.items() if k.startswith("articles/")]
        first, timed, skipped = article["blocks"]
        moment, = files["moments"]["items"][0]["blocks"]
        self.assertEqual(skipped["poster"], moment["poster"])
        self.assertEqual(len({v["poster"] for v in article["blocks"]}), 3)
        self.assertNotEqual(files.images[self.output / first["poster"]], files.images[self.output / timed["poster"]])
        for video in (first, timed, skipped, moment):
            self.assertEqual(video["duration_seconds"], 6)
            self.assertNotIn("poster_options", video)
        self.post("public", "", '<video src="/clip.mp4" poster_time="3.500"></video>')
        with patch("generator.video_posters.poster_frame") as extract:
            generate(self.root, self.output, self.now)
            extract.assert_not_called()
        self.assertFalse((self.output / first["poster"]).exists())
        self.assertTrue((self.output / timed["poster"]).exists())
        self.assertTrue((self.output / skipped["poster"]).exists())

    def test_invalid_video_options_warn_and_reuse_default(self):
        self.output.mkdir()
        (self.output / "clip.mp4").write_bytes((OUTPUT / "Images/Posts/markdown-gallery/countdown.mp4").read_bytes())
        self.post("public", "", '::artplayer{src="/clip.mp4" title="默认"}\n\n'
                  '::artplayer{src="/clip.mp4" title="越界" poster_time="6"}\n\n'
                  '<video src="/clip.mp4" data-poster-time="-1" data-poster-skip-solid="bad"></video>\n\n'
                  '<video src="/clip.mp4" poster_time="nan"></video>')
        files = self.preview()
        self.assertEqual([(d.code, d.line) for d in files.diagnostics],
                         [("MD_VIDEO_POSTER", line) for line in (7, 9, 9, 11)])
        article, = [v for k, v in files.items() if k.startswith("articles/")]
        self.assertEqual(len({v["poster"] for v in article["blocks"]}), 1)

    def test_video_poster_skips_remote_private_and_manually_covered_sources(self):
        self.output.mkdir()
        (self.output / "local.mp4").write_bytes((OUTPUT / "Images/Posts/markdown-gallery/countdown.mp4").read_bytes())
        Image.new("RGB", (10, 10)).save(self.output / "custom.webp")
        self.post("public", "", '<video src="/local.mp4" poster="/custom.webp" data-poster-time="99"></video>\n\n'
                  '::artplayer{src="https://example.org/external.mp4" title="远程" poster_skip_solid="true"}')
        self.post("locked", "encrypted: true\n", '<video src="/local.mp4"></video>')
        with patch("generator.video_posters.poster_frame") as extract:
            files = self.preview()
            extract.assert_not_called()
        self.assertFalse(files.diagnostics)
        article, = [v for k, v in files.items() if k.startswith("articles/")]
        local, remote = article["blocks"]
        self.assertTrue(local["poster"].startswith("custom.webp?v="))
        self.assertEqual(local["duration_seconds"], 6)
        self.assertNotIn("poster_options", local)
        self.assertNotIn("poster_options", remote)
        self.assertNotIn("duration_seconds", remote)
        self.assertNotIn("poster", remote)

    def test_video_poster_failure_retains_player_and_reports_source(self):
        self.output.mkdir()
        (self.output / "bad.mp4").write_bytes(b"bad")
        self.post("public", "", '::artplayer{src="/bad.mp4" title="损坏"}\n\n<video src="/missing.mp4"></video>')
        files = self.preview()
        self.assertEqual([(d.code, d.path, d.line) for d in files.diagnostics],
                         [("MD_VIDEO_POSTER", "posts/public.md", line) for line in (5, 7)])
        article, = [v for k, v in files.items() if k.startswith("articles/")]
        self.assertEqual([v["src"] for v in article["blocks"]], ["/bad.mp4", "/missing.mp4"])
        self.assertTrue(all("poster" not in v for v in article["blocks"]))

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

    def test_numeric_password_withdraws_public_body_and_matches_other_collections(self):
        first = generate(self.root, self.output, self.now)
        old_body = next(p["body_url"] for p in first["posts"] if p["id"] == "public")
        self.post("public", "password: 0\n", "PRIVATE")
        self.post("string", "password: '0'\n", "PRIVATE")
        self.post("empty", "password: ''\n", "Visible")
        self.post("null", "password: null\n", "Visible")
        self.moment("numeric", "password: 0\npublished: 2024-01-01", "PRIVATE")
        self.album("numeric", password=0)
        site = generate(self.root, self.output, self.now)
        self.assertFalse((self.output / old_body.partition("?")[0]).exists())
        posts = {p["id"]: p for p in site["posts"]}
        for slug in ("public", "string"):
            self.assertTrue(posts[slug]["encrypted"])
            self.assertIsNone(posts[slug]["body_url"])
        for slug in ("empty", "null"):
            self.assertFalse(posts[slug]["encrypted"])
            self.assertTrue(posts[slug]["body_url"])
        self.assertEqual(site["moments"]["items"], [])
        self.assertTrue(site["albums/numeric"]["protected"])
        self.assertNotIn("PRIVATE", json.dumps(site))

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

    def more_config(self):
        config = load_config(self.root)
        for name, item in {
            "projects": dict(key="qt", title="Qt", phase="building"),
            "devices": dict(id="phone", name="Phone", status="active"),
            "games": dict(id="demo", name="Demo", status="playing"),
            "skills": dict(name="Python", level="expert"),
            "timeline": dict(title="Launch", date="2024-11"),
        }.items():
            config[name].update(enabled=True, items=[dict(item, category="first")],
                                categories=[dict(key="first", label="First"), dict(key="second", label="Second")])
        config["about"]["enabled"] = True
        return config

    def test_missing_and_disabled_more_pages_hide_only_local_links(self):
        names = ("timeline", "projects", "devices", "games", "skills", "about")
        config = self.more_config()
        external = dict(label="外部", url="https://example.org/about/")
        local = [dict(label=name, url=f"/{name}/") for name in names]
        config["top_bar"]["links"] = [dict(label="更多", children=local),
                                      dict(label="其他", children=[dict(label="项目", url="?projects=1"), external])]
        (self.root / "about.md").write_text("PRIVATE\n\n<video src='/bad.mp4'></video>", encoding="utf8")
        for name in names:
            config[name]["enabled"] = False
            (self.root / f"config/{name}.json").unlink()
        legacy = load_config(self.root)
        legacy["top_bar"] = config["top_bar"]
        for options in (legacy, config):
            site = prepare(self.root, self.output, options, self.now)
            self.assertEqual(site["top_bar"]["links"], [dict(label="其他", children=[external])])
            self.assertFalse(any(d.path == "about.md" for d in site.diagnostics))
            for name in names:
                self.assertFalse(site[name]["enabled"])
                if name == "about":
                    self.assertEqual(site[name]["blocks"], [])
                else:
                    self.assertEqual((site[name]["items"], site[name]["categories"]), ([], []))

    def test_showcase_publishes_only_visible_items_and_used_categories(self):
        self.output.mkdir()
        Image.new("RGB", (8, 8)).save(self.output / "封面#1.png")
        config = self.more_config()
        projects = config["projects"]
        projects["categories"].reverse()
        projects["items"][0]["cover_url"] = "/封面#1.png"
        projects["items"].extend([dict(projects["items"][0], key="hidden", enabled=False),
                                  dict(key="demo", title="Demo", category="second", phase="shipped")])
        config["devices"]["items"][0]["image_url"] = "https://example.org/img?v=1"
        games = config["games"]["items"]
        games[0].update(hours=0, rating=0)
        games.append(dict(games[0], id="other", hours=None, rating=None))
        site = prepare(self.root, self.output, config, self.now)
        self.assertEqual([c["key"] for c in site["projects"]["categories"]], ["second", "first"])
        items = site["projects"]["items"]
        self.assertEqual([i["key"] for i in items], ["qt", "demo"])
        self.assertTrue(items[0]["cover_url"].startswith("%E5%B0%81%E9%9D%A2%231.png?v="))
        self.assertNotIn("enabled", items[0])
        self.assertEqual(site["devices"]["items"][0]["image_url"], "https://example.org/img?v=1")
        self.assertEqual([c["key"] for c in site["skills"]["categories"]], ["first"])
        self.assertEqual([c["key"] for c in site["games"]["categories"]], ["first"])
        first, second = site["games"]["items"]
        self.assertEqual((first["hours"], first["rating"]), (0, 0))
        self.assertNotIn("hours", second)
        self.assertNotIn("rating", second)
        self.assertEqual(projects["items"][0]["cover_url"], "/封面#1.png")
        self.assertFalse(self.output.joinpath("config").exists())

    def test_timeline_order_uses_start_then_end_and_preserves_equal_dates(self):
        config = self.more_config()
        dates = ["2024-11", "2024.11 – Present", "2024.11 – 2025.06", "2024/01/05", "2024.01.05"]
        config["timeline"]["items"] = [dict(title=str(i), date=date) for i, date in enumerate(dates)]
        for order, indices in [("desc", [1, 2, 0, 3, 4]), ("asc", [3, 4, 0, 2, 1])]:
            config["timeline"]["order"] = order
            timeline = prepare(self.root, self.output, config, self.now)["timeline"]
            self.assertNotIn("order", timeline)
            self.assertEqual([item["title"] for item in timeline["items"]], list(map(str, indices)))

    def test_showcase_fields_validate_categories_states_and_links(self):
        for name, changes in [
            ("projects", dict(category="unknown")), ("projects", dict(repository="javascript:bad")),
            ("devices", dict(status="old")), ("devices", dict(image_url="../private.jpg")),
            ("games", dict(rating=4.4)), ("games", dict(rating=6)), ("games", dict(hours=-1)),
            ("skills", dict(level="5")), ("timeline", dict(links=[dict(label="link", url="file:///x")])),
        ]:
            with self.subTest(name=name, changes=changes), self.assertRaises(ValueError):
                config = self.more_config()
                config[name]["items"][0].update(changes)
                prepare(self.root, self.output, config, self.now)

    def test_about_uses_shared_markdown_pipeline_outside_post_indexes(self):
        self.output.mkdir()
        (self.output / "clip.mp4").write_bytes((OUTPUT / "Images/Posts/markdown-gallery/countdown.mp4").read_bytes())
        config = self.more_config()
        before = prepare(self.root, self.output, config, self.now)
        (self.root / "about.md").write_text("# 关于\n\n::github{repo=\"a/b\"}\n\n<video src='/clip.mp4'></video>",
                                            encoding="utf8")
        site = prepare(self.root, self.output, config, self.now)
        heading, repository, video = site["about"]["blocks"]
        self.assertEqual(heading["id"], "关于")
        self.assertEqual(repository["repo"], "a/b")
        self.assertIn(self.output / video["poster"], site.images)
        self.assertEqual(site["stats"], before["stats"])
        self.assertEqual(site["posts"], before["posts"])

    def anime_item(self, **changes):
        item = dict(title="Demo", url="", cover_url="", description="", status="watching", rating=9.5,
                    watched=2, total=12, year="2024", genres=[], studio="", period_start="2024-08", period_end="")
        return {**item, **changes}

    def test_anime_publishes_verified_covers_ordered_filters_and_public_fields(self):
        cover = self.output / "Images/Anime/封面#1.png"
        cover.parent.mkdir(parents=True)
        Image.new("RGB", (4, 6)).save(cover)
        (cover.parent / "bad.png").write_bytes(b"invalid")
        config = load_config(self.root)
        items = [
            self.anime_item(cover_url="/Images/Anime/封面#1.png", genres=[" #科幻 ", "科幻", "日常"],
                            url="https://example.org/entry?id=1"),
            self.anime_item(status="onHold", cover_url="Images/Anime/bad.png", rating=10),
            self.anime_item(status="dropped", cover_url="missing.png", rating=0),
            self.anime_item(status="watching", total=0, watched=0),
            self.anime_item(status="planned"), self.anime_item(status="completed"),
        ]
        config["anime"].update(items=items, page_size=2)
        files = prepare(self.root, self.output, config, self.now)
        anime = json.loads(publication(self.output, config, files)[self.output / "config/anime.json"])
        self.assertEqual(anime["page_size"], 2)
        self.assertEqual(anime["statuses"], ["watching", "onHold", "dropped", "planned", "completed"])
        self.assertEqual([item["status"] for item in anime["items"]], [item["status"] for item in items])
        first, *others = anime["items"]
        version = hashlib.sha256(cover.read_bytes()).hexdigest()[:12]
        self.assertEqual(first["cover_url"], f"Images/Anime/%E5%B0%81%E9%9D%A2%231.png?v={version}")
        self.assertTrue(all(not item["cover_url"] for item in others))
        self.assertEqual(first["genres"], ["科幻", "日常"])
        self.assertEqual(first["url"], items[0]["url"])
        self.assertEqual((first["rating"], first["watched"], first["total"]), (9.5, 2, 12))
        self.assertNotIn("period_start", first)
        self.assertNotIn("period_end", first)
        self.assertEqual(items[0]["period_start"], "2024-08")
        self.assertEqual(items[0]["cover_url"], "/Images/Anime/封面#1.png")

    def test_disabled_anime_removes_local_navigation_and_items_only(self):
        config = load_config(self.root)
        config["anime"].update(enabled=False, items=[self.anime_item(title="Private")])
        external = {"label": "External", "url": "https://example.org/anime/"}
        links = [{"label": "Local", "url": "/anime/?q=demo"},
                 {"label": "Sub", "children": [{"label": "Anime", "url": "anime"}, external]},
                 {"label": "Empty", "children": [{"label": "Anime", "url": "?anime=1"}]}]
        config["top_bar"]["links"] = links
        files = prepare(self.root, self.output, config, self.now)
        self.assertFalse(files["anime"]["enabled"])
        self.assertEqual(files["anime"]["items"], [])
        self.assertEqual(files["anime"]["statuses"], [])
        self.assertEqual(files["top_bar"]["links"], [{"label": "Sub", "children": [external]}])
        self.assertEqual(len(links[1]["children"]), 2)

    def test_legacy_site_has_no_demo_anime(self):
        (self.root / "config/anime.json").unlink()
        anime = self.preview()["anime"]
        self.assertEqual(anime, {"enabled": True, "title": "番剧", "description": "", "page_size": 12,
                                 "items": [], "statuses": []})

    def test_invalid_anime_entries_fail_before_publication(self):
        config = load_config(self.root)
        for invalid in [
            {"url": "javascript:void(0)"}, {"url": "//example.org"}, {"url": "https://a.example:80888"},
            {"cover_url": "https://example.org/cover.png"}, {"cover_url": "../content/config/site.json"},
            {"title": " "}, {"status": "other"}, {"watched": -1}, {"total": 1}, {"total": True},
            {"rating": -1}, {"rating": 11}, {"rating": True}, {"rating": 1.23}, {"rating": float("nan")},
            {"genres": ["　#"]}, {"period_start": "2024-13"}, {"period_end": "2024-02"},
        ]:
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, "番剧"):
                config["anime"]["items"] = [self.anime_item(**invalid)]
                prepare(self.root, self.output, config, self.now)
        self.assertFalse(self.output.exists())

    def test_compass_preserves_group_order_and_resolves_images_before_icons(self):
        image = self.output / "Images/Compass/icon#1.png"
        image.parent.mkdir(parents=True)
        Image.new("RGB", (4, 6)).save(image)
        (image.parent / "bad.png").write_bytes(b"invalid")
        config = load_config(self.root)
        entries = [
            dict(label="Docs", url="https://www.Example.org:8080/docs?q=1", note="Reference",
                 image_url="/Images/Compass/icon#1.png", icon="github"),
            dict(label="Missing", url="https://missing.example", image_url="gone.png", icon="github"),
            dict(label="Broken", url="https://bad.example", image_url="Images/Compass/bad.png"),
        ]
        config["compass"]["groups"] = [
            dict(key="dev-2", name="Docs", icon="code-rounded", blurb="Read", entries=entries),
            dict(key="empty", name="Empty", entries=[]),
            dict(key="1_a", name="Code", entries=[dict(label="GitHub", url="http://github.com", icon="github")]),
        ]
        files = prepare(self.root, self.output, config, self.now)
        compass = json.loads(publication(self.output, config, files)[self.output / "config/compass.json"])
        self.assertEqual([g["key"] for g in compass["groups"]], ["dev-2", "1_a"])
        docs, code = compass["groups"]
        self.assertEqual((docs["icon"], docs["blurb"]), ("code-rounded", "Read"))
        first, missing, broken = docs["entries"]
        version = hashlib.sha256(image.read_bytes()).hexdigest()[:12]
        self.assertEqual(first["image_url"], f"Images/Compass/icon%231.png?v={version}")
        self.assertEqual((first["host"], first["note"], first["icon"]), ("www.example.org", "Reference", ""))
        self.assertEqual(first["url"], entries[0]["url"])
        self.assertTrue(all(not e["image_url"] and not e["icon"] for e in (missing, broken)))
        self.assertEqual(code["entries"][0]["icon"], "github")
        self.assertNotIn("host", entries[0])
        self.assertEqual(entries[0]["icon"], "github")

    def test_disabled_compass_hides_private_groups_and_removes_only_local_links(self):
        config = load_config(self.root)
        config["compass"].update(enabled=False, groups=[
            dict(key="dev", name="Private", entries=[dict(label="Private", url="https://private.example")]),
        ])
        external = dict(label="External", url="https://example.org/compass/")
        anime = dict(label="Anime", url="?anime=1")
        config["top_bar"]["links"] = [
            dict(label="Local", url="./compass/?group=dev"),
            dict(label="Menu", children=[dict(label="Compass", url="index.html?compass=1"), external]),
            dict(label="Empty", children=[dict(label="Compass", url="?compass=1")]), anime,
        ]
        for enabled in (True, False):
            config["anime"]["enabled"] = enabled
            files = prepare(self.root, self.output, config, self.now)
            self.assertFalse(files["compass"]["enabled"])
            self.assertEqual(files["compass"]["groups"], [])
            self.assertEqual(files["top_bar"]["links"],
                             [dict(label="Menu", children=[external])] + ([anime] if enabled else []))

    def test_legacy_site_has_no_demo_compass(self):
        (self.root / "config/compass.json").unlink()
        self.assertEqual(self.preview()["compass"], dict(enabled=True, title="站点罗盘", description="", groups=[]))

    def test_invalid_compass_groups_and_sites_fail_before_publication(self):
        config = load_config(self.root)
        group = dict(key="dev", name="Code", entries=[])
        site = dict(label="Demo", url="https://example.org")
        invalid = [[group, group], [{**group, "key": "dev&x"}], [{**group, "name": " "}]]
        for entry in [dict(label="Demo"), {**site, "url": "javascript:void(0)"}, {**site, "url": "/relative"},
                      {**site, "icon": "unknown"}, {**site, "image_url": "https://example.org/logo.png"},
                      {**site, "image_url": "../content/config/site.json"}]:
            invalid.append([{**group, "entries": [entry]}])
        for groups in invalid:
            with self.subTest(groups=groups), self.assertRaisesRegex(ValueError, "站点罗盘"):
                config["compass"]["groups"] = groups
                prepare(self.root, self.output, config, self.now)
        self.assertFalse(self.output.exists())

    def album(self, name, **info):
        path = self.root / "albums" / name
        path.mkdir(parents=True, exist_ok=True)
        (path / "info.json").write_text(json.dumps(info), encoding="utf8")
        return path

    def test_album_index_is_lightweight_and_hidden_albums_are_only_in_details(self):
        local = self.album("Sample-1", title="本地", tags=[" 旅行 ", "旅行"], date="2025-08-01")
        Image.new("RGB", (400, 300), "green").save(local / "cover.jpg")
        Image.new("RGB", (840, 420), "blue").save(local / "10_海边_天空.png")
        Image.new("RGB", (200, 300), "red").save(local / "2.webp")
        (local / "2.jpg").write_bytes(b"ignored")
        self.album("Z", title="Z", date="2025-09-01")
        self.album("A", title="A", date="2025-09-01")
        self.album("Secret", hidden=True, tags=["直达"], layout="grid", columns=2)
        files = self.preview()
        self.assertFalse(self.output.exists())
        self.assertEqual([item["id"] for item in files["albums"]["items"]], ["A", "Z", "Sample-1"])
        self.assertEqual(files["albums"]["tags"], ["旅行"])
        item = files["albums"]["items"][-1]
        self.assertNotIn("photos", item)
        self.assertEqual(item["photo_count"], 2)
        detail = files["albums/Sample-1"]
        self.assertEqual((detail["layout"], detail["columns"]), ("masonry", 3))
        first, second = detail["photos"]
        self.assertEqual((first["alt"], second["alt"], second["tags"]), ("2", "10", ["海边", "天空"]))
        self.assertEqual((second["width"], second["height"]), (840, 420))
        self.assertTrue(first["url"].startswith("Images/albums/"))
        original = files.images[self.output / first["url"]]
        self.assertIsInstance(original, FileCopy)
        self.assertEqual(original.source, local / "2.webp")
        self.assertTrue(original.matches(local / "2.webp"))
        self.assertNotEqual(item["cover_url"], first["thumbnail"])
        hidden = json.loads(publication(self.output, load_config(self.root), files)[self.output / "config/albums/Secret.json"])
        self.assertEqual((hidden["layout"], hidden["columns"], hidden["photos"]), ("grid", 2, []))

    def test_album_originals_stream_to_staging_and_reject_changes_after_preview(self):
        album = self.album("Demo")
        photo = album / "photo.png"
        Image.new("RGB", (800, 700), "blue").save(photo, compress_level=0)
        data = photo.read_bytes()
        self.assertGreater(len(data), 1024 * 1024)
        site = self.preview()
        plan = changed_files(publication(self.output, load_config(self.root), site))
        target = self.output / site["albums/Demo"]["photos"][0]["url"]
        self.assertIsInstance(plan[target], FileCopy)
        self.assertIn(f"{len(data)} bytes", preview_text(target, plan[target], True))
        self.assertIn(hashlib.sha256(data).hexdigest()[:24], target.name)
        self.assertFalse(self.output.exists())
        # 文件长度不变，确保暂存、已发布文件校验都比较完整内容。
        altered = data[:-1] + bytes([data[-1] ^ 1])
        photo.write_bytes(altered)
        with self.assertRaisesRegex(ValueError, "原文件已变更"):
            write_files(plan)
        self.assertFalse(self.snapshot())
        photo.write_bytes(data)
        write_files(plan)
        self.assertEqual(target.read_bytes(), data)
        self.assertFalse(changed_files(plan))
        target.write_bytes(altered)
        self.assertEqual(set(changed_files(plan)), {target})

    def test_album_transcoded_original_is_still_published_as_webp(self):
        album = self.album("Demo")
        Image.new("RGB", (20, 10), "red").save(album / "original.bmp")
        site = generate(self.root, self.output, self.now)
        target = self.output / site["albums/Demo"]["photos"][0]["url"]
        self.assertIsInstance(site.images[target], bytes)
        with Image.open(target) as image:
            self.assertEqual((image.size, image.format), ((20, 10), "WEBP"))

    def test_album_thumbnail_rebuild_and_cleanup_preserve_unrelated_files(self):
        album = self.album("Demo")
        Image.new("RGB", (840, 420)).save(album / "1.jpg")
        page = self.output / "config/albums/Demo.json"
        generate(self.root, self.output, self.now)
        first, = json.loads(page.read_text(encoding="utf8"))["photos"]
        photo, thumb = (self.output / first[key] for key in ("url", "thumbnail"))
        with Image.open(thumb) as image:
            self.assertEqual((image.format, image.size), ("WEBP", (640, 320)))
        thumb.write_bytes(b"corrupt")
        self.assertEqual(set(changed_files(publication(self.output, load_config(self.root), self.preview()))), {thumb})
        generate(self.root, self.output, self.now)
        self.assertFalse(changed_files(publication(self.output, load_config(self.root), self.preview())))
        note = page.with_name("notes.json")
        note.write_text("{}", encoding="utf8")
        legacy = photo.parent / "AcgExample/07.webp"
        legacy.parent.mkdir()
        legacy.write_bytes(b"article")
        self.album("Demo", protected=True)
        generate(self.root, self.output, self.now)
        self.assertFalse(photo.exists() or thumb.exists())
        self.assertEqual(json.loads(page.read_text(encoding="utf8"))["photos"], [])
        (album / "info.json").unlink()
        generate(self.root, self.output, self.now)
        self.assertFalse(page.exists())
        self.assertTrue(note.exists() and legacy.exists())

    def test_album_password_and_media_never_published(self):
        private = dict(mode="external", passwordHint="SENSITIVE", cover="https://site.test/SENSITIVE",
                       photos=[dict(src="https://site.test/SENSITIVE")])
        self.album("Locked", password="SENSITIVE", **private)
        self.album("Numeric", password=0, **private)
        local = self.album("Local", protected=True)
        (local / "cover.webp").write_bytes(b"unreadable")
        files = self.preview()
        self.assertNotIn("SENSITIVE", json.dumps(files))
        self.assertFalse(files.images)
        for name in ("Locked", "Numeric", "Local"):
            detail = files[f"albums/{name}"]
            self.assertTrue(detail["protected"])
            self.assertEqual((detail["cover_url"], detail["photos"], detail["photo_count"]), ("", [], 0))

    def test_external_album_keeps_http_links_without_copying_media(self):
        src, thumb = "https://example.org/1.png", "https://example.org/thumb.png"
        self.album("Web", mode="external", photos=[
            dict(src=src, thumbnail=thumb, alt="第一张", width=600, height=900),
            dict(src=src, title="第二张"),
        ])
        files = self.preview()
        self.assertFalse(files.images)
        self.assertEqual(files["albums/Web"]["cover_url"], thumb)
        self.assertEqual(files["albums/Web"]["photos"], [
            dict(url=src, thumbnail=thumb, alt="第一张", width=600, height=900),
            dict(url=src, thumbnail=src, alt="第二张", width=0, height=0),
        ])

    def test_disabled_albums_remove_local_links_and_skip_all_source_media(self):
        (self.root / "config/albums.json").unlink()
        self.assertEqual(self.preview()["albums"], dict(enabled=True, title="相册", description="", items=[], tags=[]))
        self.album("Bad", mode="unknown")
        config = load_config(self.root)
        config["albums"]["enabled"] = False
        external = dict(label="External", url="https://example.org/albums/")
        config["top_bar"]["links"] = [
            dict(label="Local", url="/albums/"), dict(label="Detail", url="./albums/Bad/"),
            dict(label="Menu", children=[dict(label="Query", url="?albums=1&album=Bad"), external])]
        files = prepare(self.root, self.output, config, self.now)
        self.assertEqual(files["albums"]["items"], [])
        self.assertNotIn("albums/Bad", files)
        self.assertEqual(files["top_bar"]["links"], [dict(label="Menu", children=[external])])

    def test_invalid_album_is_reported_with_source_before_publishing(self):
        for invalid in [dict(layout="tiles"), dict(columns=True), dict(hidden="false"), dict(tags=[1]),
                        dict(date="tomorrow"), dict(mode="external", photos=[dict(src="file:///test.png")]),
                        dict(mode="external", photos=[dict(src="https://site.test", thumbnail="../demo")])]:
            self.album("Bad", **invalid)
            with self.subTest(info=invalid), self.assertRaisesRegex(ValueError, "albums/Bad/info.json"):
                generate(self.root, self.output, self.now)
        self.album("Bad")
        self.album("Bad.Name")
        with self.assertRaisesRegex(ValueError, "Bad.Name"):
            generate(self.root, self.output, self.now)
        self.assertFalse(self.output.exists())

    def test_moments_only_publish_public_items_and_use_site_timezone(self):
        (self.root / "config/moments.json").unlink()
        self.moment("2024/start", "date: 2024-01-01\npinned: true\ntags: [Dev, daily, Dev]\n"
                    "location: 桌前\nmood: material-symbols:desktop-windows-outline-rounded",
                    "**第一段**\n\n" + "字" * 200 + " [最后一行](https://example.org)")
        self.moment("b", "published: 2025-12-31T23:59:59Z\ntags: [daily]", "第二条")
        self.moment("a", "publishedAt: 2026-01-01T07:59:59", "第三条")
        for i, flag in enumerate(("hidden: true", "draft: true", "encrypted: true",
                                  "password: 0", "password: abc", "published: 2026-01-01T08:00:01")):
            self.moment(f"secret{i}", f"{flag}\ntags: bad\nimages: [{{src: /missing.png}}]", "PRIVATE")
        files = self.preview()
        plan = publication(self.output, load_config(self.root), files)
        feed = json.loads(plan[self.output / "config/moments.json"])
        self.assertEqual((feed["title"], feed["page_size"], feed["tags"]), ("动态", 10, ["daily", "Dev"]))
        self.assertEqual(files["stats"]["moments"], 3)
        self.assertEqual([m["id"] for m in feed["items"]], ["2024/start", "a", "b"])
        first, a, b = feed["items"]
        self.assertEqual(first["tags"], ["Dev", "daily"])
        self.assertEqual(first["location"], "桌前")
        self.assertEqual(first["mood"], "material-symbols:desktop-windows-outline-rounded")
        self.assertEqual(first["text"], "第一段 " + "字" * 200 + " 最后一行")
        self.assertEqual(first["blocks"][1]["spans"][-1]["href"], "https://example.org")
        self.assertEqual(a["published_at"], "2026-01-01T07:59:59+08:00")
        self.assertEqual(a["published_at"], b["published_at"])
        self.assertNotIn("PRIVATE", json.dumps(files))
        self.assertFalse(any(d.path.startswith("moments/") for d in files.diagnostics))

    def test_moment_images_support_thumbnails_and_visible_fallbacks(self):
        for name in ("scene/1.png", "scene/2.png", "thumbnails/scene/1-384.webp"):
            path = self.output / "Images/moments" / name
            path.parent.mkdir(parents=True, exist_ok=True)
            Image.new("RGB", (8, 5)).save(path)
        self.moment("photos", "published: 2025-02-01\nimages:\n"
                    "  - {src: /images/moments/scene/1.png, alt: 第一张}\n"
                    "  - {src: /Images/moments/scene/2.png}\n"
                    "  - {src: /images/moments/missing.png, alt: 缺图}\n"
                    "  - {src: 'javascript:foo', alt: 无效地址}\n"
                    "  - {src: 'https://bad host/1.png', alt: 域名无效}\n"
                    "  - {src: '../content/config/site.json', alt: 路径越界}",
                    "![正文图](/images/moments/scene/1.png)")
        files = self.preview()
        item, = files["moments"]["items"]
        first, second = item["images"]
        self.assertEqual((first["width"], first["height"], first["alt"]), (8, 5, "第一张"))
        for key, name in (("url", "scene/1.png"), ("thumbnail", "thumbnails/scene/1-384.webp")):
            digest = hashlib.sha256((self.output / "Images/moments" / name).read_bytes()).hexdigest()[:12]
            self.assertEqual(first[key], f"Images/moments/{name}?v={digest}")
        self.assertEqual(second["thumbnail"], second["url"])
        self.assertEqual(item["blocks"][0]["url"], first["url"])
        self.assertEqual(item["text"], "缺图 无效地址 域名无效 路径越界")
        self.assertNotIn("javascript:", json.dumps(item))
        self.assertEqual([d.code for d in files.diagnostics if d.path == "moments/photos.md"], ["MD_IMAGE"] * 4)

    def test_moment_uses_article_code_fallback_and_diagnostics(self):
        self.moment("demo", "published: 2025-03-01", "~~~python\nprint(42)\n~~~")
        with patch("generator.code_blocks._highlight", side_effect=OSError):
            files = self.preview()
        block, = files["moments"]["items"][0]["blocks"]
        self.assertEqual(block["lines"][0]["spans"][0]["text"], "print(42)")
        self.assertEqual(files["moments"]["items"][0]["text"], "print(42)")
        warning, = [d for d in files.diagnostics if d.path == "moments/demo.md"]
        self.assertEqual((warning.code, warning.line), ("MD_HIGHLIGHT", 4))

    def test_moment_search_keeps_visible_urls_and_code_without_altering_post_summary(self):
        body = ("打开 <https://example.org/test> [页面](https://example.org/target)\n\n"
                "~~~python\nprint(42)\n~~~\n\n<details><summary>更多</summary>\n\n代码示例\n\n</details>")
        self.moment("demo", "published: 2025-03-01", body)
        self.post("demo", "", body)
        code = {"type": "code", "lines": [{"spans": [{"text": "print"}, {"text": "(42)"}]}]}
        with patch("generator.code_blocks._highlight", return_value=[code, code]):
            files = self.preview()
        self.assertEqual(files["moments"]["items"][0]["text"], "打开 https://example.org/test 页面 print(42) 更多 代码示例")
        post = next(p for p in files["posts"] if p["id"] == "demo")
        self.assertEqual(post["description"], "打开 页面 更多")

    def test_moment_checks_local_images_and_falls_back_from_bad_thumbnails(self):
        photos = self.output / "Images/moments"
        (photos / "thumbnails").mkdir(parents=True)
        (self.output / "config").mkdir()
        (self.output / "config/posts.json").write_text("[]", encoding="utf8")
        Image.new("RGB", (32, 32)).save(photos / "good.png")
        # 保留完整的图片头，让只读取尺寸的检查也能通过。
        (photos / "broken.png").write_bytes((photos / "good.png").read_bytes()[:45])
        (photos / "thumbnails/good-384.webp").write_bytes(b"invalid")
        (photos / "broken.svg").write_text("<html/>", encoding="utf8")
        (photos / "good.svg").write_text('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 4 4"/>', encoding="utf8")
        self.moment("photos", "published: 2025-02-01\nimages:\n"
                    "  - {src: /images/moments/good.png}\n"
                    "  - {src: /images/moments/good.svg}\n"
                    "  - {src: 'https://example.org/photo'}\n"
                    "  - {src: /config/posts.json, alt: 配置文件}\n"
                    "  - {src: /images/moments/broken.png, alt: 损坏的位图}\n"
                    "  - {src: /images/moments/broken.svg, alt: 无效的矢量图}",
                    "![正文损坏](/images/moments/broken.png)")
        files = self.preview()
        item, = files["moments"]["items"]
        png, svg, remote = item["images"]
        self.assertTrue(png["url"].startswith("Images/moments/good.png?v="))
        self.assertEqual(png["thumbnail"], png["url"])
        self.assertTrue(svg["url"].startswith("Images/moments/good.svg?v="))
        self.assertEqual(remote["url"], "https://example.org/photo")
        self.assertEqual(item["text"], "正文损坏 配置文件 损坏的位图 无效的矢量图")
        self.assertEqual([d.code for d in files.diagnostics if d.path == "moments/photos.md"], ["MD_IMAGE"] * 4)

    def test_invalid_moment_metadata_is_reported_with_source_path(self):
        for field in ("tags: tag", "tags: [' ']", "tags: [3]", "images: string", "images: [1]", "pinned: 1"):
            with self.subTest(field=field), self.assertRaisesRegex(ValueError, "moments/bad.md"):
                self.moment("bad", f"published: 2025-03-01\n{field}")
                self.preview()
        self.assertFalse(self.output.exists())

    def test_site_title_update_preserves_loading_page_and_escapes_name(self):
        files = generate(self.root, self.output, self.now)
        config = load_config(self.root)
        config["site"]["name"] = "示例 & Demo"
        page = publication(self.output, config, files)[self.output / "index.html"]
        self.assertIn("<title>示例 &amp; Demo</title>", page)
        loader = page.split("<!-- site:loader -->")[1].split("<!-- /site:loader -->")[0]
        self.assertEqual(loader.count("示例 &amp; Demo"), 1)
        self.assertIn('id="loadingProgress"', page)
        self.assertIn("startup.js", page)

    def test_startup_lists_only_top_level_configs_with_published_byte_sizes_and_versions(self):
        self.album("Sample", title="示例")
        files = self.preview()
        plan = publication(self.output, load_config(self.root), files)
        self.assertFalse(self.output.exists())
        write_files(plan)
        manifest = json.loads((self.output / "startup.json").read_bytes())
        self.assertTrue((self.output / "startup.js").is_file())
        self.assertFalse(manifest["fonts"])
        expected = []
        for path in sorted((self.output / "config").glob("*.json")):
            data = path.read_bytes()
            expected.append({"path": f"config/{path.name}", "size": len(data),
                             "version": hashlib.sha256(data).hexdigest()[:12]})
        self.assertEqual(manifest["configs"], expected)
        self.assertFalse(changed_files(plan))

    def test_startup_normalizes_only_published_config_line_endings(self):
        files = generate(self.root, self.output, self.now)
        plan = publication(self.output, load_config(self.root), files)
        path = self.output / "config/fonts.json"
        source = self.root / "config/fonts.json"
        plan[source] = plan[path]
        crlf = plan[path].replace("\n", "\r\n").encode()
        path.write_bytes(crlf)
        source.write_bytes(crlf)
        changes = changed_files(plan)
        self.assertEqual(set(changes), {path})
        self.assertIn("LF", preview_text(path, changes[path], True))
        write_files(changes)
        self.assertEqual(path.read_bytes(), plan[path].encode())
        self.assertEqual(source.read_bytes(), crlf)

    def test_startup_deduplicates_fonts_preserving_paths_order_and_remote_urls(self):
        path = "font/字体 示例.ttf"
        remote = "https://example.org/font.ttf?v=1"
        local = self.output / path
        local.parent.mkdir(parents=True)
        config = load_config(self.root)
        config["fonts"]["files"] = [remote, "/" + path, path, remote]
        for data in (b"font1", b"font2"):
            local.write_bytes(data)
            files = prepare(self.root, self.output, config, self.now)
            plan = publication(self.output, config, files)
            self.assertEqual(json.loads(plan[self.output / "config/fonts.json"])["files"], [remote, path, path, remote])
            manifest = json.loads(plan[self.output / "startup.json"])
            self.assertEqual(manifest["fonts"], [
                {"path": remote},
                {"path": path, "size": len(data), "version": hashlib.sha256(data).hexdigest()[:12]},
            ])

    def test_music_versions_local_tracks_and_preserves_remote_and_legacy_entries(self):
        local = self.output / "audio/示例 #1.wav"
        local.parent.mkdir(parents=True)
        local.write_bytes((OUTPUT / "assets/audio/Baka.wav").read_bytes())
        version = hashlib.sha256(local.read_bytes()).hexdigest()[:12]
        config = load_config(self.root)
        remote = "https://example.org/stream?track=1&v=2"
        track = dict(title="示例", artist="", cover_url="")
        config["music"].update(default_track_id="local", tracks=[
            dict(track, id="local", audio_url="/audio/示例 #1.wav"),
            dict(track, id="stream", audio_url=remote, duration_seconds=-1),
            dict(track, id="legacy", duration_seconds=45),
        ])
        for mode in ("sequence", "repeat-one", "shuffle"):
            config["music"]["default_mode"] = mode
            music = prepare(self.root, self.output, config, self.now)["music"]
            self.assertEqual(music["default_mode"], mode)
            first, second, third = music["tracks"]
            self.assertEqual(first["audio_url"], f"audio/%E7%A4%BA%E4%BE%8B%20%231.wav?v={version}")
            self.assertEqual(first["duration_seconds"], -1)
            self.assertEqual(second["audio_url"], remote)
            self.assertEqual((third["audio_url"], third["duration_seconds"]), ("", 45))
        self.assertEqual(config["music"]["tracks"][0]["audio_url"], "/audio/示例 #1.wav")
        self.assertNotIn("audio_url", config["music"]["tracks"][2])

    def test_music_rejects_invalid_sources(self):
        self.output.mkdir()
        (self.output / "index.html").write_text("test", encoding="utf8")
        (self.root / "private.mp3").write_bytes(b"private")
        config = load_config(self.root)
        track = dict(id="track", title="示例", artist="", cover_url="")
        config["music"]["tracks"] = [track]
        for path in ("../content/private.mp3", "missing.mp3", "index.html", "//example.org/clip.mp3",
                     "file:///clip.mp3", "https://user:secret@example.org/audio", "https://bad host/audio"):
            with self.subTest(path=path), self.assertRaisesRegex(ValueError, "音乐.*音频"):
                track["audio_url"] = path
                prepare(self.root, self.output, config, self.now)

    def test_invalid_site_settings_prevent_publication(self):
        for section, changes in [
            ("site", {"timezone": "Unknown/Region"}),
            ("site", {"icon": "../content/config/site.json"}),
            ("display", {"texture_opacity": 1.1}),
            ("display", {"hue": True}),
            ("article", {"related_count": -1}),
            ("friends", {"page_size": 0}),
            ("moments", {"page_size": 0}),
            ("anime", {"page_size": 0}),
            ("music", {"default_track_id": "missing"}),
            ("music", {"default_mode": "other"}),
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
