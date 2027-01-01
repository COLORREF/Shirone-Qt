"""文章管理页。只写私有原稿，公开内容由站点生成器统一发布。"""
import re
from datetime import datetime
from pathlib import Path
from zoneinfo import ZoneInfo

import yaml
from PySide6.QtCore import QDate, Qt, QUrl
from PySide6.QtGui import QDesktopServices
from PySide6.QtWidgets import (
    QCalendarWidget, QCheckBox, QComboBox, QDialog, QFileDialog, QFormLayout, QHBoxLayout,
    QLabel, QLineEdit, QListWidget, QListWidgetItem, QMessageBox, QPlainTextEdit,
    QPushButton, QSplitter, QVBoxLayout, QWidget,
)

from generator.build import timestamp
from generator.config import load_config
from generator.file_plan import write_files
from generator.posts import EXTENSIONS, attachments, destination, is_encrypted, split_post, suggested_title


def action(text, callback):
    btn = QPushButton(text)
    btn.setAutoDefault(False)
    btn.clicked.connect(callback)
    return btn


class PostDialog(QDialog):
    def __init__(self, parent, path, importing):
        super().__init__(parent)
        self.source = parent.source
        self.output = parent.output
        self.path = path
        self.importing = importing
        self.original = path.read_bytes()
        self.meta, self.body = split_post(self.original.decode("utf-8-sig"))
        self.tz = ZoneInfo(load_config(self.source)["site"]["timezone"])
        self.setWindowTitle("导入文章副本" if importing else "编辑文章属性")
        self.resize(930, 620)
        root = QVBoxLayout(self)
        root.addWidget(QLabel(f"原稿    {path}"))
        split = QSplitter()
        root.addWidget(split, 1)
        fields = QWidget()
        form = QFormLayout(fields)
        split.addWidget(fields)
        preview = QPlainTextEdit()
        preview.setReadOnly(True)
        preview.setPlainText(self.body)
        split.addWidget(preview)
        split.setSizes([440, 450])
        meta = self.meta
        if importing:
            name = path.parent.name if path.stem == "index" else path.stem
            self.slug = QLineEdit(re.sub(r"[^\w-]+", "-", name).strip("-"))
            form.addRow("文章标识", self.slug)

        def field(label, value="", button=None):
            widget = QLineEdit(str(value or ""))
            if button:
                row = QHBoxLayout()
                row.addWidget(widget)
                row.addWidget(action(button[0], lambda: button[1](widget)))
                form.addRow(label, row)
            else:
                form.addRow(label, widget)
            return widget

        self.title = field("标题 *", meta.get("title") or suggested_title(self.body, path))
        self.published = field("发布时间 *", meta.get("publishedAt") or meta.get("published")
                               or datetime.now(self.tz).date(), ("日历", self.pick_date))
        self.updated = field("更新时间", meta.get("updatedAt") or meta.get("updated"), ("日历", self.pick_date))
        hint = QLabel(f"例  2026-12-20 或 2026-12-20 15:30    {self.tz}")
        hint.setMaximumHeight(hint.sizeHint().height())
        form.addRow(hint)
        self.category = field("分类", meta.get("category"))
        tags = meta.get("tags") or []
        self.tags = field("标签", tags if isinstance(tags, str) else "，".join(map(str, tags)))
        self.tags.setPlaceholderText("使用中文或英文逗号分隔")
        self.series = QComboBox()
        self.series.addItem("无", "")
        choices = {p.stem for p in (self.source / "series").glob("*.md")}
        if meta.get("series"):
            choices.add(str(meta["series"]))
        for name in sorted(choices):
            self.series.addItem(name, name)
        self.series.setCurrentIndex(self.series.findData(str(meta.get("series") or "")))
        form.addRow("系列", self.series)
        self.cover = field("封面", meta.get("image") or meta.get("cover"), ("选择…", self.pick_cover))
        self.cover.setPlaceholderText("./cover.webp、Images/… 或 https://…")
        self.summary = QPlainTextEdit(str(meta.get("description") or ""))
        self.summary.setFixedHeight(74)
        self.summary.setPlaceholderText("留空时自动提取正文摘要")
        form.addRow("摘要", self.summary)
        flags = QHBoxLayout()
        self.flags = {}
        for key, label in (("draft", "草稿"), ("hidden", "隐藏"), ("pinned", "置顶")):
            check = QCheckBox(label)
            check.setChecked(bool(meta.get(key, False)) or (key == "draft" and (importing or not meta)))
            self.flags[key] = check
            flags.addWidget(check)
        form.addRow("状态", flags)
        if is_encrypted(meta):
            form.addRow(QLabel("保留原稿加密设置，不发布正文。"))
        self.copy_images = QCheckBox("复制原稿同目录及子目录内引用的图片")
        self.copy_images.setChecked(True)
        if importing:
            form.addRow(self.copy_images)
        root.addWidget(QLabel("保存仅更新私有原稿。取消草稿和隐藏后，使用“预览并生成站点”发布到本地公开目录。"))
        buttons = QHBoxLayout()
        buttons.addStretch()
        buttons.addWidget(action("取消", self.reject))
        buttons.addWidget(action("检查并导入…" if importing else "保存文章属性", self.save))
        root.addLayout(buttons)

    def pick_date(self, field):
        dialog = QDialog(self)
        dialog.setWindowTitle("选择日期")
        calendar = QCalendarWidget()
        QVBoxLayout(dialog).addWidget(calendar)
        text = field.text().strip()
        date = QDate.fromString(text[:10], Qt.ISODate)
        if date.isValid():
            calendar.setSelectedDate(date)
        calendar.clicked.connect(dialog.accept)
        if dialog.exec():
            suffix = text[10:] if date.isValid() else ""
            field.setText(calendar.selectedDate().toString(Qt.ISODate) + suffix)

    def pick_cover(self, field):
        base = self.path.parent if self.importing else self.output
        name, _ = QFileDialog.getOpenFileName(self, "选择封面", str(base),
                                               "图片 (*.jpg *.jpeg *.webp *.png *.gif *.avif)")
        if not name:
            return
        path = Path(name).resolve()
        if path.is_relative_to(self.output):
            field.setText("/" + path.relative_to(self.output).as_posix())
        elif self.importing and path.is_relative_to(base):
            field.setText("./" + path.relative_to(base).as_posix())
            self.copy_images.setChecked(True)
        else:
            QMessageBox.warning(self, "无法引用", f"请从以下目录或其子目录选择图片。\n{base}")

    def metadata(self):
        data = self.meta.copy()
        data["title"] = self.title.text().strip()
        if not data["title"]:
            raise ValueError("请填写文章标题。")
        for key, widget in (("published", self.published), ("updated", self.updated)):
            value = widget.text().strip()
            name = key + "At" if key + "At" in data else key
            data.pop(key, None)
            if value or key == "published":
                try:
                    timestamp(value, self.tz)
                except ValueError:
                    raise ValueError("请检查日期，示例 2026-12-20 15:30。") from None
                data[name] = value
            else:
                data.pop(name, None)
        image = "image" if "image" in data else "cover"
        data.pop("cover", None)
        for key, value in ((image, self.cover.text().strip()), ("category", self.category.text().strip()),
                           ("description", self.summary.toPlainText().strip()), ("series", self.series.currentData())):
            if value:
                data[key] = value
            else:
                data.pop(key, None)
        tags = re.split("[,，]", self.tags.text())
        data["tags"] = list(dict.fromkeys(t.strip() for t in tags if t.strip()))
        for key, check in self.flags.items():
            if key in data or check.isChecked():
                data[key] = check.isChecked()
        return data

    def plan(self):
        data = self.metadata()
        header = yaml.safe_dump(data, allow_unicode=True, sort_keys=False)
        raw = ("---\n" + header + "---\n" + self.body).encode("utf8")
        if not self.importing:
            return self.path, {self.path: raw}, []
        slug = self.slug.text().strip()
        target = destination(self.source / "posts", slug, self.path.suffix)
        directory = self.source / "post-assets" / slug
        if directory.exists():
            raise ValueError("图片目录已存在，请更换文章标识。")
        files, skipped = {}, []
        if self.copy_images.isChecked():
            files, skipped = attachments(self.path, self.body, self.cover.text().strip(), directory)
        files[target] = raw
        return target, files, skipped

    def save(self):
        try:
            target, files, skipped = self.plan()
            if self.importing:
                details = "\n".join(str(p.relative_to(self.source)) for p in files)
                if skipped:
                    details += "\n\n未复制，请手动检查路径或格式\n" + "\n".join(skipped)
                box = QMessageBox(self)
                box.setWindowTitle("确认导入")
                box.setText(f"创建 {target.relative_to(self.source)}\n复制 {len(files)-1} 张图片，跳过 {len(skipped)} 个引用。"
                            "\n外部原稿保持不变。可展开详细信息核对清单。")
                box.setDetailedText(details)
                box.setStandardButtons(QMessageBox.Ok | QMessageBox.Cancel)
                if box.exec() != QMessageBox.Ok:
                    return
                if any(p.exists() for p in files):
                    raise ValueError("目标文件已存在，请重新检查。")
            if self.path.read_bytes() != self.original:
                raise ValueError("原稿已被其他程序修改，请关闭对话框后重新打开。")
            write_files(files)
            self.saved = target
            self.accept()
        except (OSError, ValueError, yaml.YAMLError) as exc:
            QMessageBox.warning(self, "无法保存文章", str(exc))


class PostManager(QWidget):
    def __init__(self, source, output):
        super().__init__()
        self.source = source
        self.output = output
        self.posts = source / "posts"
        layout = QVBoxLayout(self)
        row = QHBoxLayout()
        row.addWidget(action("导入 Markdown…", self.choose))
        row.addWidget(action("编辑属性…", self.edit))
        row.addWidget(action("刷新", self.refresh))
        row.addStretch()
        row.addWidget(action("打开原稿目录", lambda: QDesktopServices.openUrl(QUrl.fromLocalFile(str(self.posts)))))
        layout.addLayout(row)
        self.search = QLineEdit()
        self.search.setPlaceholderText("搜索标题或文件路径")
        layout.addWidget(self.search)
        self.items = QListWidget()
        self.items.itemDoubleClicked.connect(self.edit)
        layout.addWidget(self.items)
        self.search.textChanged.connect(self.filter)
        self.hint = QLabel("双击编辑属性。外部原稿将复制到 content/posts，默认保存为草稿。")
        self.hint.setWordWrap(True)
        layout.addWidget(self.hint)
        self.refresh()

    def refresh(self):
        self.items.clear()
        for path in sorted(self.posts.rglob("*")):
            if not path.is_file() or path.suffix.lower() not in EXTENSIONS:
                continue
            try:
                meta, _ = split_post(path.read_text(encoding="utf-8-sig"))
                states = [label for key, label in (("draft", "草稿"), ("hidden", "隐藏"), ("pinned", "置顶"))
                          if meta.get(key)]
                date = meta.get("publishedAt") or meta.get("published")
                if not date or not meta.get("title"):
                    states.append("待补齐")
                title = meta.get("title") or path.stem
                label = f"{title}    {' · '.join(states)}    {date or ''}"
            except (OSError, ValueError, yaml.YAMLError):
                label = "读取失败"
            item = QListWidgetItem(f"{label}\n{path.relative_to(self.posts)}")
            item.setData(Qt.UserRole, path)
            self.items.addItem(item)
        self.filter(self.search.text())

    def filter(self, text):
        for i in range(self.items.count()):
            item = self.items.item(i)
            item.setHidden(text.casefold() not in item.text().casefold())

        if not self.items.currentItem() or self.items.currentItem().isHidden():
            for i in range(self.items.count()):
                if not self.items.item(i).isHidden():
                    self.items.setCurrentRow(i)
                    break

    def choose(self):
        name, _ = QFileDialog.getOpenFileName(self, "选择原稿", "", "Markdown (*.md *.mdx)")
        if name:
            self.open_post(Path(name).resolve())

    def edit(self):
        item = self.items.currentItem()
        if item and not item.isHidden():
            self.open_post(item.data(Qt.UserRole))

    def open_post(self, path):
        try:
            if path.is_relative_to(self.posts) and not path.resolve().is_relative_to(self.posts.resolve()):
                raise ValueError("不能通过链接编辑原稿目录外的文件。")
            if path.is_relative_to(self.output):
                raise ValueError("请从公开目录外选择私有原稿，避免公开原始 Markdown。")
            dialog = PostDialog(self, path, not path.is_relative_to(self.posts))
            if dialog.exec():
                self.search.clear()
                self.refresh()
                for i in range(self.items.count()):
                    if self.items.item(i).data(Qt.UserRole) == dialog.saved:
                        self.items.setCurrentRow(i)
                        break
                self.hint.setText(f"已保存 {dialog.saved.relative_to(self.source)}，尚未更新公开站点。")
            dialog.deleteLater()
        except (OSError, ValueError, yaml.YAMLError) as exc:
            QMessageBox.warning(self, "无法打开文章", str(exc))
