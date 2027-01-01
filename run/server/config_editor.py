"""用项目虚拟环境运行 python config_editor.py。仅编辑本地文件，不上传站点。"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path
from zoneinfo import available_timezones

import yaml
from PySide6.QtCore import Qt, QUrl
from PySide6.QtGui import QDesktopServices
from PySide6.QtWidgets import (
    QApplication, QCheckBox, QComboBox, QDialog, QDialogButtonBox, QDoubleSpinBox,
    QFileDialog, QFormLayout, QHBoxLayout, QLabel, QLineEdit, QListWidget, QMainWindow,
    QMessageBox, QPlainTextEdit, QPushButton, QScrollArea, QSpinBox, QSplitter,
    QStackedWidget, QVBoxLayout, QWidget, QTabWidget, QTableWidget, QTableWidgetItem,
    QAbstractItemView, QHeaderView,
)

from post_editor import PostManager
from generator.build import json_files, prepare, publication
from generator.config import (
    AUDIO_EXTENSIONS, BOUNDS, DECIMALS, OPTIONAL_NUMBERS, OUTPUT, SECTIONS, SOURCE, check_field, load_config, validate,
)
from generator.diagnostics import grouped_diagnostics
from generator.file_plan import changed_files, preview_text, write_files


def button(label, action):
    widget = QPushButton(label)
    widget.setAutoDefault(False)
    widget.clicked.connect(action)
    return widget


class AssetInput(QWidget):
    def __init__(self, value, output, kind):
        super().__init__()
        self.output = output
        self.file_filter = "音频文件 (" + " ".join("*" + ext for ext in AUDIO_EXTENSIONS) + ")" if kind == "audio" else ""
        layout = QHBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        self.path = QLineEdit(value)
        self.path.setPlaceholderText("公开目录内的路径" if kind.startswith("local_") else "公开目录内的路径或 https://…")
        layout.addWidget(self.path)
        layout.addWidget(button("选择文件…", self.browse))

    def browse(self):
        path, _ = QFileDialog.getOpenFileName(self, "选择站点资源", str(self.output), self.file_filter)
        if path:
            try:
                self.path.setText(Path(path).resolve().relative_to(self.output.resolve()).as_posix())
            except ValueError:
                QMessageBox.warning(self, "无法引用", f"请先将资源复制到公开目录内，再选择文件。\n{self.output}")


class RowList(QWidget):
    """有序的纯文本、选项或记录列表。只有对话框确认后才改动本地草稿。"""
    def __init__(self, field, values, output):
        super().__init__()
        self.field = field
        self.values = list(values)
        self.output = output
        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        self.view = QListWidget()
        self.view.setFixedHeight(118)
        self.view.itemDoubleClicked.connect(lambda: self.edit(False))
        layout.addWidget(self.view)
        actions = QHBoxLayout()
        actions.addWidget(button("添加", lambda: self.edit(True)))
        actions.addWidget(button("编辑", lambda: self.edit(False)))
        actions.addWidget(button("移除", self.remove))
        actions.addWidget(button("上移", lambda: self.move(-1)))
        actions.addWidget(button("下移", lambda: self.move(1)))
        actions.addStretch()
        layout.addLayout(actions)
        self.refresh(0)

    def refresh(self, selected):
        self.view.clear()
        for value in self.values:
            if isinstance(value, dict):
                label = value.get("label") or value.get("title") or value.get("name", "")
                detail = value.get("url") or value.get("artist") or value.get("key", "")
                if value.get("enabled") is False:
                    label = "[隐藏] " + label
                if value.get("children"):
                    detail = f'{len(value["children"])} 个子项'
                elif "entries" in value:
                    detail = f'{len(value["entries"])} 个站点'
                if detail:
                    label += "    " + detail
            else:
                label = (self.field.item.choices or {}).get(value, value)
            self.view.addItem(label)
        self.view.setCurrentRow(min(selected, len(self.values) - 1))

    def move(self, step):
        i = self.view.currentRow()
        if i >= 0 and 0 <= i + step < len(self.values):
            self.values.insert(i + step, self.values.pop(i))
            self.refresh(i + step)

    def remove(self):
        i = self.view.currentRow()
        if i >= 0:
            self.values.pop(i)
            self.refresh(i)

    def edit(self, adding):
        i = len(self.values) if adding else self.view.currentRow()
        if i < 0:
            return
        item = self.field.item
        record = isinstance(item, dict)
        fields = item if record else {"value": item}
        initial = {} if adding else self.values[i] if record else {"value": self.values[i]}
        dialog = QDialog(self)
        dialog.setWindowTitle(("添加" if adding else "编辑") + self.field.label)
        dialog.setMinimumWidth(540)
        layout = QVBoxLayout(dialog)
        form = Form(fields, initial, self.output)
        # 番剧等长表单在小屏上保留可见的确认按钮。
        limit = dialog.screen().availableGeometry().height() * 3 // 4
        if form.sizeHint().height() > limit:
            area = QScrollArea()
            area.setWidgetResizable(True)
            area.setMinimumHeight(limit)
            area.setWidget(form)
            layout.addWidget(area)
        else:
            layout.addWidget(form)
        actions = QDialogButtonBox(QDialogButtonBox.Ok | QDialogButtonBox.Cancel)
        actions.button(QDialogButtonBox.Ok).setText("确定")
        actions.button(QDialogButtonBox.Cancel).setText("取消")
        actions.rejected.connect(dialog.reject)

        def accept():
            value = form.read()
            if record:
                if not value.get("children"):
                    value.pop("children", None)
                if value.get("children") and not value.get("url"):
                    value.pop("url", None)
            else:
                value = value["value"]
            try:
                check_field([value], self.field, self.field.label, self.output)
            except ValueError as exc:
                QMessageBox.warning(dialog, "请检查输入", str(exc))
                return
            self.values[i:i + 1] = [value]
            self.refresh(i)
            dialog.accept()

        actions.accepted.connect(accept)
        layout.addWidget(actions)
        dialog.exec()
        dialog.deleteLater()


class Form(QWidget):
    def __init__(self, fields, values, output):
        super().__init__()
        layout = QFormLayout(self)
        layout.setFieldGrowthPolicy(QFormLayout.AllNonFixedFieldsGrow)
        layout.setVerticalSpacing(10)
        self.inputs = {}
        self.readers = {}
        for key, field in fields.items():
            value = values.get(key)
            kind = field.kind
            if kind == "list":
                widget = RowList(field, value or [], output)
                read = lambda w=widget: w.values
            elif kind in ("asset", "audio", "cover", "local_asset", "local_cover"):
                widget = AssetInput(value or "", output, kind)
                read = widget.path.text
            elif kind == "bool":
                widget = QCheckBox()
                widget.setChecked(key == "enabled" if value is None else bool(value))
                read = widget.isChecked
            elif kind in BOUNDS:
                widget = QDoubleSpinBox() if kind in DECIMALS else QSpinBox()
                if kind in DECIMALS:
                    widget.setDecimals(DECIMALS[kind])
                    widget.setSingleStep(0.01 if kind == "fraction" else 0.1)
                widget.setRange(*BOUNDS[kind])
                if kind == "duration":
                    widget.setSpecialValueText("播放时读取")
                if kind in OPTIONAL_NUMBERS:
                    # 未填写和 0 小时、0 分是不同的展示状态。
                    step = OPTIONAL_NUMBERS[kind]
                    widget.setMinimum(-step)
                    widget.setSingleStep(step)
                    widget.setSpecialValueText("不显示")
                    read = lambda w=widget: None if w.value() == w.minimum() else w.value()
                else:
                    read = widget.value
                widget.setValue(value if value is not None else widget.minimum())
            elif field.choices:
                widget = QComboBox()
                for code, label in field.choices.items():
                    widget.addItem(label, code)
                widget.setCurrentIndex(max(0, widget.findData(value)))
                read = widget.currentData
            elif kind == "timezone":
                widget = QComboBox()
                widget.setEditable(True)
                widget.addItems(sorted(available_timezones()))
                widget.setCurrentText(value or "")
                read = widget.currentText
            elif kind == "multiline":
                widget = QPlainTextEdit(value or "")
                widget.setFixedHeight(104)
                read = widget.toPlainText
            else:
                widget = QLineEdit(value or "")
                read = widget.text
            widget.setObjectName(key)
            self.inputs[key] = widget
            self.readers[key] = read
            layout.addRow(field.label, widget)
            if field.hint:
                note = QLabel(field.hint)
                note.setWordWrap(True)
                layout.addRow("", note)

    def read(self):
        return {key: read() for key, read in self.readers.items()}


class Review(QDialog):
    """左侧列出全部计划文件，右侧显示所选文件的实际差异或生成结果。"""
    def __init__(self, parent, plan, summary, action, posts=None, diagnostics=()):
        super().__init__(parent)
        self.setWindowTitle("检查待写入内容")
        self.resize(900, 580)
        layout = QVBoxLayout(self)
        changes = changed_files(plan)
        self.changes = changes
        layout.addWidget(QLabel(f"{summary}    ·    {len(changes)} 个文件有变更"))
        split = QSplitter()
        paths = QListWidget()
        preview = QPlainTextEdit()
        preview.setReadOnly(True)
        preview.setLineWrapMode(QPlainTextEdit.NoWrap)
        split.addWidget(paths)
        split.addWidget(preview)
        split.setStretchFactor(1, 1)
        if posts is None:
            layout.addWidget(split)
        else:
            tabs = QTabWidget()
            if diagnostics:
                report = QPlainTextEdit()
                report.setReadOnly(True)
                report.setPlainText("\n\n".join(grouped_diagnostics(diagnostics)))
                tabs.addTab(report, f"文章诊断（{len(diagnostics)}）")
            tabs.addTab(self.post_table(posts), "公开文章（按首页顺序）")
            tabs.addTab(split, "文件变更")
            layout.addWidget(tabs)
        articles = {parent.output / post["body_url"].partition("?")[0]: post["title"]
                    for post in posts or [] if post.get("body_url")}
        ordered = sorted(plan, key=lambda p: p not in changes)
        for path in ordered:
            prefix = "公开" if path.is_relative_to(parent.output) else "配置源"
            status = "− " if plan[path] is None else "● " if path in changes else "   "
            label = "正文 / " + articles[path] if path in articles else prefix + " / " + path.name
            paths.addItem(status + label)
            paths.item(paths.count() - 1).setToolTip(str(path))

        def show_file(index):
            path = ordered[index]
            try:
                preview.setPlainText(preview_text(path, plan[path], path in changes))
            except (OSError, UnicodeError) as exc:
                preview.setPlainText(f"无法预览 {path.name}：{exc}")

        paths.currentRowChanged.connect(show_file)
        paths.setCurrentRow(0)
        actions = QHBoxLayout()
        actions.addWidget(QLabel("● 待写入    − 待删除文件或行    + 新增行"))
        actions.addStretch()
        actions.addWidget(button("返回编辑", self.reject))
        apply = button(action, self.accept)
        apply.setEnabled(bool(changes))
        actions.addWidget(apply)
        layout.addLayout(actions)


    @staticmethod
    def post_table(posts):
        table = QTableWidget(len(posts), 5)
        table.setHorizontalHeaderLabels(["标题", "发布日期", "分类", "封面", "正文"])
        table.setEditTriggers(QAbstractItemView.NoEditTriggers)
        table.setSelectionBehavior(QAbstractItemView.SelectRows)
        table.horizontalHeader().setSectionResizeMode(0, QHeaderView.Stretch)
        for i, post in enumerate(posts):
            title = ("[置顶] " if post["pinned"] else "") + post["title"]
            cells = (title, post["published_at"][:10], post["category_name"],
                     "有" if post["cover_url"] else "无", "加密，跳过" if post["encrypted"] else "发布")
            for j, value in enumerate(cells):
                cell = QTableWidgetItem(value)
                cell.setToolTip({3: post["cover_url"], 4: post["body_url"]}.get(j) or value)
                table.setItem(i, j, cell)
        return table


class Editor(QMainWindow):
    def __init__(self, source=SOURCE, output=OUTPUT):
        super().__init__()
        self.source = source.resolve()
        self.output = output.resolve()
        self.setWindowTitle("Shirone · 静态站点配置")
        self.resize(960, 710)
        self.forms = {}
        root = QWidget()
        self.setCentralWidget(root)
        layout = QVBoxLayout(root)
        layout.setContentsMargins(16, 16, 16, 14)
        layout.addWidget(QLabel(f"配置源    {self.source / 'config'}"))
        layout.addWidget(QLabel(f"公开目录    {self.output}"))
        self.menu = QListWidget()
        self.menu.setFixedWidth(155)
        self.pages = QStackedWidget()
        body = QHBoxLayout()
        body.addWidget(self.menu)
        body.addWidget(self.pages, 1)
        layout.addLayout(body, 1)
        actions = QHBoxLayout()
        actions.addWidget(button("重新载入", self.reload))
        actions.addWidget(button("打开公开目录", lambda: QDesktopServices.openUrl(QUrl.fromLocalFile(str(self.output)))))
        actions.addStretch()
        actions.addWidget(button("检查并保存配置…", lambda: self.review(False)))
        actions.addWidget(button("预览并生成站点…", lambda: self.review(True)))
        layout.addLayout(actions)
        self.menu.currentRowChanged.connect(self.pages.setCurrentIndex)
        self.load()
        self.statusBar().showMessage("保存只写入配置源。生成会同时保存配置，更新公开文件，不上传。")

    def load(self):
        data = load_config(self.source)
        pages = {}
        for key, (_, fields) in SECTIONS.items():
            if not isinstance(data[key], dict) or data[key].keys() != fields.keys():
                raise ValueError(f"{key}.json 字段不匹配，请检查配置版本")
            pages[key] = Form(fields, data[key], self.output)
            if pages[key].read() != data[key]:
                raise ValueError(f"{key}.json 包含无法编辑的值，请检查类型及范围")
        self.original = data
        self.forms = pages
        self.menu.clear()
        while self.pages.count():
            page = self.pages.widget(0)
            self.pages.removeWidget(page)
            page.deleteLater()
        for key, (label, _) in SECTIONS.items():
            self.menu.addItem(label)
            area = QScrollArea()
            area.setWidgetResizable(True)
            area.setWidget(pages[key])
            self.pages.addWidget(area)
        self.menu.addItem("文章管理")
        self.pages.addWidget(PostManager(self.source, self.output))
        self.menu.setCurrentRow(0)

    def draft(self):
        return {key: form.read() for key, form in self.forms.items()}

    def can_discard(self):
        return self.draft() == self.original or QMessageBox.question(
            self, "尚未保存", "放弃当前未保存的修改？", QMessageBox.Yes | QMessageBox.No, QMessageBox.No
        ) == QMessageBox.Yes

    def closeEvent(self, event):
        if not self.can_discard():
            event.ignore()

    def reload(self):
        if self.can_discard():
            try:
                self.load()
            except (ValueError, TypeError, OSError) as exc:
                QMessageBox.warning(self, "无法载入", str(exc))

    def review(self, publish):
        config = self.draft()
        try:
            if load_config(self.source) != self.original:
                raise ValueError("配置文件已被其他程序修改，请重新载入后再编辑。")
            plan = json_files(self.source, config)
            posts = None
            if publish:
                files = prepare(self.source, self.output, config)
                plan.update(publication(self.output, config, files))
                posts = files["posts"]
                summary = f'公开文章 {len(files["posts"])} 篇，分类 {len(files["categories"])} 个，标签 {len(files["tags"])} 个'
                action = "保存并生成"
            else:
                validate(config, self.output)
                summary, action = "仅保存配置源，公开目录保持不变", "保存配置"
            dialog = Review(self, plan, summary, action, posts, files.diagnostics if publish else ())
            accepted = dialog.exec()
            changes = dialog.changes
            dialog.deleteLater()
            if accepted:
                if load_config(self.source) != self.original:
                    raise ValueError("预览期间配置已变更，请重新载入。")
                write_files(changes)
                self.original = load_config(self.source)
                self.statusBar().showMessage(f"已写入 {len(changes)} 个文件。{summary}")
        except (OSError, ValueError, KeyError, yaml.YAMLError) as exc:
            QMessageBox.warning(self, "无法完成，请检查配置与原稿", str(exc))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=SOURCE)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    args = parser.parse_args()
    app = QApplication(sys.argv[:1])
    try:
        editor = Editor(args.source, args.output)
    except (OSError, TypeError, ValueError) as exc:
        QMessageBox.critical(None, "无法打开配置", str(exc))
        return 1
    editor.show()
    return app.exec()


if __name__ == "__main__":
    sys.exit(main())
