"""站点配置字段。编辑器和命令行共享字段类型、选项和校验规则。"""
from __future__ import annotations

import json
import re
from dataclasses import dataclass
from datetime import date
from pathlib import Path
from string import Formatter
from urllib.parse import urlsplit
from zoneinfo import ZoneInfo, ZoneInfoNotFoundError

from .article_links import article_url, valid_image_url

BASE = Path(__file__).resolve().parents[1]
SOURCE = BASE / "content"
OUTPUT = BASE / "www"


@dataclass(frozen=True)
class Field:
    label: str
    kind: str = "text"
    choices: dict | None = None
    item: Field | dict | None = None
    hint: str = ""
    required: bool = False


def choice(label, options):
    return Field(label, "choice", choices=options)


def rows(label, item, hint=""):
    return Field(label, "list", item=item, hint=hint)


def text(label):
    return Field(label, required=True)


PAGE = {"enabled": Field("启用", "bool"), "title": text("页面标题"), "description": Field("页面说明")}
ITEM_ICON = Field("图标", hint="填写已打包的图标名，如 code-rounded 或 simple-icons:python")
FEATURED = Field("重点推荐", "bool")
TAGS = rows("标签", text("标签名"))


def showcase(label, item, *, timeline=False):
    fields = dict(PAGE)
    if timeline:
        fields["order"] = choice("日期排序", {"desc": "倒序", "asc": "正序"})
    fields["categories"] = rows("分类", {
        "key": Field("分类标识", "group_key", required=True), "label": text("显示名称"),
        "icon": ITEM_ICON, "description": Field("分类说明"),
    }, "按列表顺序显示筛选项，空分类自动隐藏。")
    fields["items"] = rows(label, {
        "enabled": Field("显示", "bool"), **item,
        "category": Field("分类标识", required=not timeline, hint="填写上方分类的标识"),
        "icon": ITEM_ICON,
    })
    return label, fields


SHOWCASES = {
    "timeline": showcase("时间线", {
        "title": text("标题"), "date": text("日期或时间段"), "subtitle": Field("副标题"),
        "location": Field("地点"), "description": Field("说明", "multiline"), "featured": FEATURED,
        "highlights": rows("要点", text("内容")), "tags": TAGS,
        "links": rows("相关链接", {"label": text("名称"), "url": Field("地址", "url", required=True), "icon": ITEM_ICON}),
    }, timeline=True),
    "projects": showcase("项目", {
        "key": text("项目标识"), "title": text("项目名称"), "summary": Field("简介", "multiline"),
        "phase": choice("阶段", dict(shipped="已发布", building="构建中", exploring="探索中")),
        "technologies": rows("技术栈", text("技术名称")), "year": Field("年份"), "featured": FEATURED,
        "cover_url": Field("封面", "cover"), "cover_alt": Field("封面说明"),
        "website": Field("项目网站", "website"), "repository": Field("源码仓库", "website"),
    }),
    "devices": showcase("我的设备", {
        "id": text("设备标识"), "name": text("设备名称"), "brand": Field("品牌"),
        "status": choice("状态", dict(active="主力在役", backup="备用设备", archived="退役收藏", wishlist="心愿清单")),
        "specs": Field("核心规格"), "spec_details": rows("详细规格", {
            "key": text("标识"), "label": text("名称"), "value": text("内容"),
        }),
        "description": Field("使用感受", "multiline"), "image_url": Field("图片", "cover"),
        "link": Field("详情链接", "website"), "year": Field("年份"), "featured": FEATURED,
    }),
    "games": showcase("游戏", {
        "id": text("游戏标识"), "name": text("游戏名称"), "developer": Field("开发商"),
        "status": choice("状态", dict(playing="正在游玩", completed="已通关", backlog="积压待玩", wishlist="愿望清单")),
        "cover_url": Field("封面", "cover"), "rating": Field("评分（0–5）", "game_rating"),
        "hours": Field("游玩时长（小时）", "hours"), "platform": Field("平台"), "year": Field("年份"),
        "tags": TAGS, "description": Field("简评", "multiline"), "link": Field("商店链接", "website"), "featured": FEATURED,
    }),
    "skills": showcase("技能", {
        "name": text("技能名称"), "description": Field("说明", "multiline"),
        "level": choice("熟练度", dict(beginner="入门", intermediate="熟悉", advanced="熟练", expert="精通")),
    }),
}


CARDS = dict(profile="个人资料", music="音乐", announcement="公告", categories="分类",
             series="系列", tags="标签", stats="站点统计", calendar="日历")
STATS = dict(posts="文章", moments="瞬间", categories="分类", tags="标签", series="系列",
             words="总字数", running_days="运行天数", last_activity="最近更新")
AUDIO_EXTENSIONS = (".mp3", ".m4a", ".aac", ".flac", ".wav", ".ogg", ".oga", ".opus", ".webm")
STYLES = dict(tonalSpot="柔和", vibrant="鲜艳", content="内容", expressive="表现力",
              rainbow="彩虹", fruitSalad="水果沙拉", monochrome="单色", neutral="中性", fidelity="保真")
TEXTURES = {"none": "无纹理", "starlight": "星芒光斑", "cyber-dots": "极客点阵",
            "topography": "流光等高线", "geometric": "几何晶体", "sakura": "落樱微瓣"}
ICONS = {
    "": "无图标", "x-twitter": "X", "steam": "Steam", "github": "GitHub",
    "home-outline-rounded": "主页", "archive-outline-rounded": "归档",
    "handshake-outline-rounded": "友链", "auto-awesome-outline-rounded": "动态",
    "live-tv-outline-rounded": "番剧", "explore-rounded": "罗盘",
    "photo-library-outline-rounded": "相册", "apps-rounded": "更多",
    "timeline-rounded": "时间线", "deployed-code-outline-rounded": "项目",
    "devices-rounded": "设备", "sports-esports-outline-rounded": "游戏",
    "workspaces-outline-rounded": "技能", "info-outline-rounded": "关于",
}
LINK = {"label": text("名称"), "icon": choice("图标", ICONS), "url": Field("链接", "url")}
COMPASS_ICON = choice("图标", {
    **ICONS, "code-rounded": "代码", "palette-outline": "调色板",
    "build-outline-rounded": "工具", "auto-stories-outline-rounded": "阅读",
    "menu-book-rounded": "文档", "star-rounded": "星标",
})
IMAGE = Field("图片", "asset", required=True)
CARD = choice("组件", CARDS)
SECTIONS = {
    "site": ("站点基础", {
        "name": text("站点名称"), "description": Field("站点描述"),
        "timezone": Field("时区", "timezone", required=True),
        "started_on": Field("建站日期", hint="YYYY-MM-DD，留空按最早公开文章计算"),
        "icon": Field("网站图标", "asset", hint="可选，显示在浏览器标签页"),
    }),
    "banner": ("首页横幅", {
        "title": Field("主标题", hint="留空使用站点名称"),
        "subtitles": rows("打字机文案", text("副标题")),
        "desktop_light": rows("桌面 · 浅色", IMAGE), "desktop_dark": rows("桌面 · 深色", IMAGE),
        "mobile_light": rows("移动 · 浅色", IMAGE), "mobile_dark": rows("移动 · 深色", IMAGE),
    }),
    "display": ("主题与显示", {
        "theme_mode": choice("深浅模式", dict(system="跟随系统", light="浅色", dark="深色")),
        "hue": Field("色相", "hue"), "style": choice("配色风格", STYLES),
        "spec": choice("配色规范", {"2021": "MD3 2021", "2025": "M3E 2025"}),
        "background": choice("页面背景", dict(solid="纯色", banner="横幅")),
        "layout": choice("文章布局", dict(list="列表", grid="网格（双列瀑布流）")),
        "texture": choice("背景纹理", TEXTURES), "texture_scale": Field("纹理尺寸", "scale"),
        "texture_opacity": Field("纹理不透明度", "fraction"),
        "reduce_motion": Field("减少动效", "bool"),
    }),
    "top_bar": ("顶部导航", {
        "align": choice("对齐", dict(center="居中", left="靠左")),
        "search": Field("搜索", hint="留空隐藏"), "settings": Field("显示设置", hint="留空隐藏"),
        "theme": Field("主题菜单", hint="留空隐藏"), "light_label": text("浅色名称"),
        "dark_label": text("深色名称"), "system_label": text("跟随系统名称"),
        "links": rows("导航项", {**LINK, "children": rows("子菜单", LINK)}, "可添加一级子菜单"),
    }),
    "post_list": ("文章列表", {
        "page_size": Field("每页篇数", "count"),
        "cover_position": choice("列表封面位置", dict(right="右侧", left="左侧")),
        **{f"show_{key}": Field("显示" + label, "bool") for key, label in
           dict(cover="封面", date="日期", category="分类", word_count="字数", description="摘要", tags="标签").items()},
    }),
    "article": ("文章详情", {
        "license_enabled": Field("显示版权声明", "bool"),
        "license_name": text("默认许可协议"),
        "license_url": Field("许可协议链接", "url", required=True),
        "share": Field("显示文章分享", "bool"),
        "include_cover": Field("分享海报使用封面", "bool"),
        "related_count": Field("相关阅读数量", "recommendations", hint="0 表示隐藏"),
        "random_count": Field("随机阅读数量", "recommendations", hint="0 表示隐藏"),
        "last_updated": Field("显示更新提醒", "bool"),
        "minimum_age_days": Field("更新提醒天数", "age", hint="0 表示立即显示"),
    }),
    "friends": ("友链", {
        "title": text("页面标题"), "description": Field("页面说明"),
        "page_size": Field("每页条数", "count"),
        "items": rows("友链", {
            "title": text("网站名称"), "description": Field("简介"),
            "url": Field("网站地址", "website", required=True),
            "avatar_url": Field("头像", "local_asset", hint="留空显示网站名称首字母"),
            "tags": rows("标签", text("标签名")),
        }),
    }),
    "moments": ("动态", {
        "title": text("页面标题"), "description": Field("页面说明"),
        "page_size": Field("每次加载条数", "count"),
    }),
    "anime": ("番剧", {
        **PAGE,
        "page_size": Field("每页条数", "count"),
        "items": rows("番剧", {
            "title": text("番剧名称"), "cover_url": Field("封面", "local_cover", hint="留空或无法读取时显示占位图"),
            "url": Field("条目外链", "website"),
            "status": choice("观看状态", dict(watching="在看", completed="看完", planned="想看", onHold="搁置", dropped="弃番")),
            "rating": Field("个人评分（0–10）", "rating"),
            "watched": Field("已看集数", "episodes"), "total": Field("总集数", "episodes", hint="填 0 隐藏进度"),
            "description": Field("一句话感想"), "year": Field("放送年份"), "studio": Field("制作公司"),
            "genres": rows("题材", text("题材名")),
            "period_start": Field("开看年月", "month"), "period_end": Field("结束年月", "month"),
        }, "按列表顺序展示。开看和结束年月按 YYYY-MM 填写，只保存在本地配置中。"),
    }),
    "compass": ("站点罗盘", {
        **PAGE,
        "groups": rows("分组", {
            "key": Field("分组标识", "group_key", required=True, hint="用于分享链接，以字母或数字开头，可含 - 和 _"),
            "name": text("分组名称"), "icon": COMPASS_ICON, "blurb": Field("分组说明"),
            "entries": rows("站点", {
                "label": text("站点名称"), "url": Field("网站地址", "website", required=True),
                "note": Field("简介", hint="留空显示域名"), "icon": COMPASS_ICON,
                "image_url": Field("自定义图片", "local_cover", hint="优先于图标，图片不可用时显示站点名称首字母"),
            }),
        }, "分组和站点按列表顺序展示，空分组不会发布。"),
    }),
    "albums": ("相册", {
        **PAGE, "description": Field("页面说明", hint="在 content/albums 下为每个相册建立目录，放入 info.json 和照片。"),
    }),
    **SHOWCASES,
    "about": ("关于", {**PAGE, "description": Field("页面说明", hint="在 content/about.md 编写 Markdown 正文。")}),
    "sidebar": ("侧栏", {
        "left": rows("左栏", CARD, "每个组件只能放在一个区域，移除后隐藏"),
        "sticky": rows("左栏吸顶区", CARD, "小屏下取消吸顶"),
        "right": rows("右栏", CARD, "窄屏下隐藏"),
        "category_limit": Field("分类数量", "count"), "series_limit": Field("系列数量", "count"),
        "tag_limit": Field("标签数量", "count"), "statistics": rows("站点统计项目", choice("项目", STATS)),
    }),
    "profile": ("个人资料", {
        "name": text("名称"), "bio": Field("简介", "multiline"), "avatar_url": Field("头像", "asset"),
        "drawer_illustration": Field("移动抽屉插画", "asset"),
        "links": rows("社交平台", LINK, "请选择已打包的图标，地址留空时仅展示图标"),
    }),
    "announcement": ("公告", {
        "id": text("标识"), "enabled": Field("启用", "bool"), "title": Field("标题"),
        "text": Field("正文", "multiline"), "closable": Field("允许关闭", "bool"),
        "action_label": Field("按钮文字"), "action_url": Field("按钮链接", "url"),
        "action_external": Field("外部链接", "bool"),
    }),
    "music": ("音乐", {
        "enabled": Field("启用", "bool"), "default_track_id": Field("默认曲目标识", hint="留空使用首曲"),
        "default_volume": Field("默认音量", "fraction"),
        "default_mode": choice("播放模式", {"sequence": "顺序播放", "repeat-one": "单曲循环", "shuffle": "随机播放"}),
        "tracks": rows("曲目", {"id": text("标识"), "title": text("曲名"), "artist": Field("歌手"),
                              "audio_url": Field("音频", "audio", hint="选择公开目录中的音频文件或填写 HTTP(S) 直链"),
                              "duration_seconds": Field("时长（秒）", "duration"), "cover_url": Field("封面", "asset")}),
    }),
    "footer": ("页脚", {
        "copyright": Field("版权", hint="{year} 当前年份，{name} 个人名称，{site} 站点名称"),
        "links": rows("链接文字", text("文字")), "prefix": Field("署名前缀"),
        "powered_by": rows("技术署名", text("名称")), "suffix": Field("署名后缀"),
        "version_label": Field("版本标签"), "version": Field("版本号", hint="留空隐藏"),
    }),
    "fonts": ("字体", {
        "files": rows("字体文件", Field("字体", "asset", required=True)),
        "families": rows("字体回退顺序", text("字族名"), "使用字体内部字族名，按优先级排列"),
        "medium_family": Field("中等字重字族", hint="仅当 Medium 注册为独立字族时填写"),
        "mono_families": rows("文章等宽字体", text("字族名"), "代码块与行内代码的字体回退顺序"),
        "calendar_families": rows("日历字体", text("字族名"), "留空沿用常规字体"),
    }),
}

BOUNDS = {"count": (1, 10000), "hue": (0, 360), "duration": (-1, 86400), "fraction": (0, 1), "scale": (0.5, 8),
          "game_rating": (0, 5), "hours": (0, 2 ** 31 - 1),
          "recommendations": (0, 6), "age": (0, 36500), "rating": (0, 10), "episodes": (0, 2 ** 31 - 1)}
DECIMALS = {"fraction": 4, "scale": 1, "rating": 1, "game_rating": 1}
OPTIONAL_NUMBERS = {"game_rating": 0.5, "hours": 1}


def load_config(source=SOURCE):
    result = {}
    for key in SECTIONS:
        path = source / "config" / f"{key}.json"
        if key in ("article", "moments") and not path.exists():
            path = SOURCE / "config" / f"{key}.json"
        if (key in SHOWCASES or key == "about") and not path.exists():
            page = result[key] = {"enabled": False, "title": SECTIONS[key][0], "description": ""}
            if key in SHOWCASES:
                page.update(categories=[], items=[])
            if key == "timeline":
                page["order"] = "desc"
            continue
        if key in ("friends", "anime", "compass", "albums") and not path.exists():
            # 旧站点首次升级时保留空列表，避免把示例数据发布到用户站点。
            result[key] = {"title": SECTIONS[key][0], "description": ""}
            if key != "friends":
                result[key]["enabled"] = True
            if key == "compass":
                result[key]["groups"] = []
            elif key != "albums":
                result[key].update(page_size=12, items=[])
            continue
        try:
            result[key] = json.loads(path.read_text(encoding="utf-8-sig"))
        except json.JSONDecodeError as exc:
            raise ValueError(f"{path} 第 {exc.lineno} 行：{exc.msg}") from exc
    result["profile"].setdefault("drawer_illustration", "")
    result["display"].setdefault("texture_scale", 1.0)
    result["post_list"].setdefault("cover_position", "right")
    result["fonts"].setdefault("mono_families", [])
    return result


def check_fields(data, fields, where, output):
    if not isinstance(data, dict):
        raise ValueError(f"{where} 应为对象")
    unknown = data.keys() - fields.keys()
    if unknown:
        raise ValueError(f"{where} 未知配置项：{', '.join(sorted(unknown))}")
    for key, field in fields.items():
        if key not in data and not field.required and (field.kind in ("audio", "duration") or "label" in fields or
                                                      "category" in fields and not field.choices or
                                                      "entries" in fields and key in ("icon", "blurb")):
            continue
        check_field(data.get(key), field, f"{where} / {field.label}", output)


def check_field(value, field, where, output):
    kind = field.kind
    if kind == "list":
        if not isinstance(value, list):
            raise ValueError(f"{where} 应为列表")
        for i, item in enumerate(value, 1):
            check = check_fields if isinstance(field.item, dict) else check_field
            check(item, field.item, f"{where} 第 {i} 项", output)
    elif kind == "bool":
        if not isinstance(value, bool):
            raise ValueError(f"{where} 应为开关")
    elif kind in BOUNDS:
        if value is None and kind in OPTIONAL_NUMBERS:
            return
        lo, hi = BOUNDS[kind]
        types = (int, float) if kind in DECIMALS else (int,)
        if type(value) not in types or not lo <= value <= hi:
            raise ValueError(f"{where} 取值范围为 {lo} 至 {hi}")
        if kind == "rating" and round(value, DECIMALS[kind]) != value:
            raise ValueError(f"{where} 最多保留一位小数")
        if kind == "game_rating" and value % OPTIONAL_NUMBERS[kind]:
            raise ValueError(f"{where} 请按半分填写")
    elif not isinstance(value, str) or (field.required and not value.strip()):
        raise ValueError(f"{where} 需要填写文本")
    elif field.choices and value not in field.choices:
        raise ValueError(f"{where} 不支持 {value}")
    elif kind == "group_key" and not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]*", value):
        raise ValueError(f"{where} 仅支持英文字母、数字、连字符和下划线，且应以字母或数字开头")
    elif kind == "month" and value and not re.fullmatch(r"[0-9]{4}-(0[1-9]|1[0-2])", value):
        raise ValueError(f"{where} 应为 YYYY-MM")
    elif kind == "website" and value:
        url = article_url(value)
        if not url or url.scheme not in ("https", "http") or any(c.isspace() for c in value):
            raise ValueError(f"{where} 需要填写完整的 HTTP(S) 网站地址")
    elif kind == "cover" and value and not valid_image_url(value):
        raise ValueError(f"{where} 请填写公开目录内的路径或图片网址")
    elif kind in ("asset", "audio", "local_asset", "local_cover", "url") and value:
        if kind in ("local_asset", "local_cover") and not valid_image_url(value, local=True):
            raise ValueError(f"{where} 仅支持公开目录内的资源")
        url = article_url(value) if kind == "audio" else urlsplit(value)
        if kind == "audio" and (not url or url.scheme and any(c.isspace() for c in value)):
            raise ValueError(f"{where} 请填写公开目录内的音频路径或 HTTP(S) 直链")
        if url.scheme:
            if url.scheme not in ("https", "http") or not url.hostname:
                raise ValueError(f"{where} 仅支持 HTTP(S) 或站内路径")
        elif kind != "url":
            path = (output / value.lstrip("/")).resolve()
            if url.netloc or not path.is_relative_to(output.resolve()) or (kind != "local_cover" and not path.is_file()):
                raise ValueError(f"{where} 公开目录中找不到资源 {value}")
            if kind == "audio" and path.suffix.lower() not in AUDIO_EXTENSIONS:
                raise ValueError(f"{where} 请指定音频文件")


def validate(config, output):
    for name, (label, fields) in SECTIONS.items():
        check_fields(config[name], fields, label, output)
    site = config["site"]
    try:
        ZoneInfo(site["timezone"])
    except (ZoneInfoNotFoundError, ValueError) as exc:
        raise ValueError("站点基础 / 时区无效，请检查名称及 tzdata 安装") from exc
    if site["started_on"]:
        try:
            date.fromisoformat(site["started_on"])
        except ValueError as exc:
            raise ValueError("站点基础 / 建站日期应为 YYYY-MM-DD") from exc
    for _, key, spec, conversion in Formatter().parse(config["footer"]["copyright"]):
        if key is not None and (key not in {"year", "site", "name"} or spec or conversion):
            raise ValueError("页脚 / 版权仅支持 {year}、{name} 和 {site}")
    bar = config["sidebar"]
    for items, label in [(bar["left"] + bar["sticky"] + bar["right"], "侧栏组件"),
                         (bar["statistics"], "统计项目")]:
        if len(items) != len(set(items)):
            raise ValueError(f"{label}不能重复")
    music = config["music"]
    ids = [t["id"] for t in music["tracks"]]
    if len(ids) != len(set(ids)):
        raise ValueError("音乐 / 曲目标识不能重复")
    if music["default_track_id"] and music["default_track_id"] not in ids:
        raise ValueError("音乐 / 默认曲目标识不存在")
    keys = [group["key"] for group in config["compass"]["groups"]]
    if len(keys) != len(set(keys)):
        raise ValueError("站点罗盘 / 分组标识不能重复")
    for name, (label, _) in SHOWCASES.items():
        page = config[name]
        categories = {c["key"] for c in page["categories"]}
        if len(categories) != len(page["categories"]):
            raise ValueError(f"{label} / 分类标识不能重复")
        for i, item in enumerate(page["items"], 1):
            if item.get("category") and item["category"] not in categories:
                raise ValueError(f"{label} 第 {i} 项 / 分类标识不存在")
    for i, item in enumerate(config["anime"]["items"], 1):
        if item["total"] and item["watched"] > item["total"]:
            raise ValueError(f"番剧 第 {i} 项 / 已看集数不能大于总集数")
        if item["period_end"] and item["period_start"] > item["period_end"]:
            raise ValueError(f"番剧 第 {i} 项 / 结束年月不能早于开看年月")
        if any(not genre.replace("#", "").strip() for genre in item["genres"]):
            raise ValueError(f"番剧 第 {i} 项 / 题材名不能为空")
    for link in config["top_bar"]["links"]:
        if link.get("children") and link.get("url"):
            raise ValueError(f"顶部导航 / {link['label']} 已包含子菜单，请清空该项的链接")
    if any(not link.get("icon") for link in config["profile"]["links"]):
        raise ValueError("个人资料 / 社交平台需要选择图标")
    if not config["fonts"]["families"]:
        raise ValueError("字体 / 请至少指定一个常规字族")
    fonts = config["fonts"]
    for family in fonts["calendar_families"] + fonts["families"] + fonts["mono_families"]:
        if any(char in family for char in "';{}\n"):
            raise ValueError(f"字体 / 字族名包含样式控制字符：{family}")
