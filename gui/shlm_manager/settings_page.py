"""The settings form for one game's ini."""

from __future__ import annotations

from pathlib import Path

from PyQt6.QtCore import Qt, pyqtSignal
from PyQt6.QtWidgets import (
    QCheckBox, QComboBox, QDoubleSpinBox, QFormLayout, QGroupBox, QHBoxLayout, QLabel, QLineEdit, QMessageBox,
    QPushButton, QScrollArea, QSpinBox, QVBoxLayout, QWidget,
)

from shlm_manager.games import Game, resource
from shlm_manager.ini_file import IniFile
from shlm_manager.runner import open_path
from shlm_manager.settings_model import Field, build_fields


class FieldWidget:
    """One field's control: shows a value, gives one back as the ini text."""

    def __init__(self, f: Field, changed):
        self.field = f
        if f.kind == "bool":
            self.widget = QCheckBox()
            self.widget.toggled.connect(changed)
        elif f.kind == "int":
            self.widget = QSpinBox()
            self.widget.setRange(int(f.minimum), int(f.maximum))
            self.widget.valueChanged.connect(changed)
        elif f.kind == "float":
            self.widget = QDoubleSpinBox()
            self.widget.setDecimals(f.decimals)
            self.widget.setRange(f.minimum, f.maximum)
            self.widget.setSingleStep(0.05 if f.decimals >= 2 else 0.1)
            self.widget.valueChanged.connect(changed)
        elif f.kind in ("choice", "key"):
            self.widget = QComboBox()
            self.widget.setEditable(f.editable)
            # Enter must not add the typed text to the list: that entry would have no value behind it
            self.widget.setInsertPolicy(QComboBox.InsertPolicy.NoInsert)
            for value, text in f.choices:
                self.widget.addItem(text, value)
            self.widget.currentIndexChanged.connect(changed)
            if f.editable:
                self.widget.editTextChanged.connect(changed)
        else:
            self.widget = QLineEdit()
            self.widget.textChanged.connect(changed)
        self.widget.setMinimumWidth(220)
        self.widget.setFocusPolicy(Qt.FocusPolicy.StrongFocus)     # no changes from scrolling past
        if isinstance(self.widget, (QSpinBox, QDoubleSpinBox, QComboBox)):
            self.widget.wheelEvent = lambda event: event.ignore()

    def set(self, value: str) -> None:
        f, w = self.field, self.widget
        w.blockSignals(True)
        try:
            if f.kind == "bool":
                w.setChecked(value.strip() not in ("", "0"))
            elif f.kind in ("int", "float"):
                try:
                    number = float(value)
                except ValueError:
                    number = float(f.default or 0)
                if f.kind == "int":
                    w.setValue(int(round(number)))
                else:
                    w.setValue(number)
            elif f.kind in ("choice", "key"):
                index = w.findData(value)
                if index < 0:
                    # a value the list does not have, like FPSLimit = 75: shown as itself
                    for i in range(w.count()):
                        if str(w.itemData(i)).lower() == value.lower():
                            index = i
                            break
                if index < 0:
                    w.addItem(value, value)
                    index = w.count() - 1
                w.setCurrentIndex(index)
            else:
                w.setText(value)
        finally:
            w.blockSignals(False)

    def get(self) -> str:
        f, w = self.field, self.widget
        if f.kind == "bool":
            return "1" if w.isChecked() else "0"
        if f.kind == "int":
            return str(w.value())
        if f.kind == "float":
            return f"{w.value():.{f.decimals}f}"
        if f.kind in ("choice", "key"):
            if f.editable:
                text = w.currentText().strip()
                index = w.findText(text, Qt.MatchFlag.MatchFixedString)     # whole text, any case
                return str(w.itemData(index)) if index >= 0 else text
            return str(w.currentData())
        return w.text().strip()


class SettingsPage(QWidget):
    saved = pyqtSignal()

    def __init__(self, game: Game):
        super().__init__()
        self.game = game
        self.folder: Path | None = None
        self.ini: IniFile | None = None
        self.defaults: IniFile | None = None
        self.controls: list[FieldWidget] = []

        outer = QVBoxLayout(self)
        outer.setContentsMargins(0, 0, 0, 0)
        bar = QHBoxLayout()
        self.where = QLabel()
        self.where.setObjectName("muted")
        self.where.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse)
        bar.addWidget(self.where, 1)
        self.reset_button = QPushButton("Reset to defaults")
        self.reset_button.setToolTip("Puts every setting back to the mod's default. Nothing is written until you save.")
        self.reset_button.clicked.connect(self.reset)
        self.revert_button = QPushButton("Undo changes")
        self.revert_button.clicked.connect(self.revert)
        self.text_button = QPushButton("Open the file")
        self.text_button.clicked.connect(lambda: self.ini_path() and open_path(self.ini_path()))
        self.save_button = QPushButton("Save")
        self.save_button.setProperty("primary", True)
        self.save_button.clicked.connect(self.save)
        for b in (self.reset_button, self.revert_button, self.text_button, self.save_button):
            bar.addWidget(b)
        outer.addLayout(bar)

        self.scroll = QScrollArea()
        self.scroll.setWidgetResizable(True)
        outer.addWidget(self.scroll, 1)
        self.set_folder(None)

    def ini_path(self) -> Path | None:
        return self.folder / self.game.ini_path if self.folder else None

    def _show(self, page: QWidget) -> None:
        """Swaps the form. The old one goes once its events are done: one of its boxes may be taking a click right now."""
        old = self.scroll.takeWidget()
        if old:
            old.setParent(self)
            old.hide()
            old.deleteLater()
        self.scroll.setWidget(page)

    def set_folder(self, folder: Path | None) -> None:
        # Read again for the same game (after a script ran): edits not saved yet stay
        pending = self.changes() if folder and folder == self.folder else {}
        self.folder = folder
        path = self.ini_path()
        if not path or not path.is_file():
            self.ini = None
            self.where.setText("")
            message = QLabel(
                "The settings appear here once the mod is installed." if folder else "Pick the game folder above first."
            )
            message.setObjectName("muted")
            message.setWordWrap(True)
            message.setAlignment(Qt.AlignmentFlag.AlignCenter)
            self._show(message)
            self.controls = []
            for b in (self.reset_button, self.revert_button, self.text_button, self.save_button):
                b.setEnabled(False)
            return
        # The newest example the update script left beside it, or the one this app carries
        newer = path.with_name(path.name + ".new")
        self.defaults = IniFile.load(newer if newer.is_file() else resource(self.game.default_ini))
        self.ini = IniFile.load(path)
        self.where.setText(str(path))
        self.build()
        self.revert()
        for c in self.controls:
            if c.field.name in pending:
                c.set(pending[c.field.name])
        self.mark_changed()

    def build(self) -> None:
        fields = build_fields(self.defaults, resource(self.game.schema))
        known = {f.name.lower() for f in fields}
        # Keys in the user's file the default does not have stay editable as text
        for e in self.ini.entries:
            if f"{e.section}.{e.key}".lower() not in known:
                fields.append(Field(e.section, e.key, "text", e.value, help=e.comment, label=e.key))
        page = QWidget()
        page.setObjectName("page")
        layout = QVBoxLayout(page)
        self.controls = []
        groups: dict[str, QFormLayout] = {}
        for f in fields:
            form = groups.get(f.section)
            if form is None:
                box = QGroupBox(f.section.upper())
                form = QFormLayout(box)
                form.setLabelAlignment(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignTop)
                form.setFieldGrowthPolicy(QFormLayout.FieldGrowthPolicy.AllNonFixedFieldsGrow)
                form.setVerticalSpacing(10)
                layout.addWidget(box)
                groups[f.section] = form
            control = FieldWidget(f, self.mark_changed)
            self.controls.append(control)
            cell = QWidget()
            cell.setObjectName("cell")
            cell_layout = QVBoxLayout(cell)
            cell_layout.setContentsMargins(0, 0, 0, 0)
            cell_layout.setSpacing(2)
            cell_layout.addWidget(control.widget, 0, Qt.AlignmentFlag.AlignLeft)
            if f.help:
                help_label = QLabel(f.help)
                help_label.setProperty("role", "help")
                help_label.setWordWrap(True)
                cell_layout.addWidget(help_label)
            label = QLabel(f.label or f.key)
            label.setToolTip(f"{f.section} / {f.key}")
            form.addRow(label, cell)
        layout.addStretch(1)
        self._show(page)

    def current(self, f: Field) -> str:
        value = self.ini.get(f.section, f.key)
        return f.default if value is None else value

    def changes(self) -> dict[str, str]:
        """What the form holds that the file does not, by field name."""
        if not self.ini:
            return {}
        return {c.field.name: c.get() for c in self.controls if c.get() != c.field.normalise(self.current(c.field))}

    def mark_changed(self, *_args) -> None:
        changed = bool(self.changes())
        self.save_button.setEnabled(changed)
        self.revert_button.setEnabled(changed)

    def revert(self) -> None:
        for c in self.controls:
            c.set(self.current(c.field))
        for b in (self.reset_button, self.text_button):
            b.setEnabled(True)
        self.mark_changed()

    def reset(self) -> None:
        for c in self.controls:
            c.set(c.field.default)
        self.mark_changed()

    def save(self) -> bool:
        """False when the file could not be written."""
        if not self.ini:
            return True
        path = self.ini_path()
        try:
            current = IniFile.load(path)     # edits made in a text editor meanwhile are kept
            for c in self.controls:
                value = c.get()
                existing = current.get(c.field.section, c.field.key)
                if existing is None and value == c.field.normalise(c.field.default):
                    continue
                if existing is not None and c.field.normalise(existing) == value:
                    continue
                current.set(c.field.section, c.field.key, value, template=self.defaults.line_of(c.field.section, c.field.key))
            current.save(path)
        except (OSError, ValueError) as error:
            QMessageBox.warning(self, "Not saved", f"The settings could not be written:\n{error}")
            return False
        self.ini = current
        self.mark_changed()
        self.saved.emit()
        return True

    def apply_external(self, section: str, key: str, value: str) -> None:
        """A value written to the file from elsewhere (the Debug logging box): shown here without touching other edits."""
        if not self.ini:
            return
        try:
            self.ini.set(section, key, value)
        except ValueError:
            return
        for c in self.controls:
            if c.field.section.lower() == section.lower() and c.field.key.lower() == key.lower():
                c.set(value)
        self.mark_changed()

    def has_changes(self) -> bool:
        return self.save_button.isEnabled()
