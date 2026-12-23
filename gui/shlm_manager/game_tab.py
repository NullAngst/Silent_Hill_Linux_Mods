"""One game's tab: its folder, status, the script buttons, settings, backups and output."""

from __future__ import annotations

import re
from datetime import datetime
from pathlib import Path

from PyQt6.QtCore import QSettings, QStandardPaths, Qt, QThread, QTimer, pyqtSignal
from PyQt6.QtGui import QPixmap
from PyQt6.QtWidgets import (
    QApplication, QButtonGroup, QCheckBox, QComboBox, QDialog, QDialogButtonBox, QFileDialog, QFrame, QGridLayout, QHBoxLayout, QLabel, QLineEdit,
    QListWidget, QListWidgetItem, QMessageBox, QPlainTextEdit, QPushButton, QRadioButton, QSizePolicy, QTabWidget, QVBoxLayout, QWidget,
)

from shlm_manager import finder, report
from shlm_manager.games import Game, bottle_of, resource
from shlm_manager.ini_file import IniFile
from shlm_manager.runner import Runner, open_path
from shlm_manager.settings_page import SettingsPage

_STAMP = re.compile(r"^(?P<name>.+)\.(?P<stamp>\d{8}-\d{6})$")
_VERSION = re.compile(r"v(\d+)\.(\d+)\.(\d+)")
_CURL_METER = re.compile(r"^\s*(% Total|Dload|\d{1,3}\s+[\d.]+[kMG]?\s+\d{1,3}\s)")


def version_tuple(text: str | None) -> tuple[int, int, int] | None:
    m = _VERSION.search(text or "")
    return (int(m.group(1)), int(m.group(2)), int(m.group(3))) if m else None


class FindThread(QThread):
    found = pyqtSignal(list)

    def __init__(self, game: Game, parent=None):
        super().__init__(parent)
        self.game = game

    def run(self) -> None:
        self.found.emit([str(p) for p in finder.find(self.game, self.isInterruptionRequested)])


class InstallDialog(QDialog):
    """Where to install: the bottle the game is in, in place, or a new bottle."""

    def __init__(self, game: Game, folder: Path, parent=None):
        super().__init__(parent)
        self.game = game
        self.folder = folder
        self.setWindowTitle(f"Install for {game.short}")
        layout = QVBoxLayout(self)
        layout.setSpacing(10)
        self.bottle = bottle_of(folder)
        self.choice = QButtonGroup(self)
        self.name = QLineEdit(game.bottle_name)
        self.renderer = QComboBox()
        for r in game.renderers:
            self.renderer.addItem(f"{r} (default)" if r == game.renderers[0] else r, r)
        if self.bottle:
            text = QLabel(f"Installs into the Bottles bottle “{self.bottle[1]}”, where this game already is.")
            text.setWordWrap(True)
            layout.addWidget(text)
        else:
            in_place = QRadioButton(f"Install in this folder: {game.in_place_hint}")
            new_bottle = QRadioButton("Copy the game into a new Bottles bottle and install there")
            self.choice.addButton(in_place, 0)
            self.choice.addButton(new_bottle, 1)
            in_place.setChecked(True)
            layout.addWidget(in_place)
            layout.addWidget(new_bottle)
            grid = QGridLayout()
            grid.setContentsMargins(24, 0, 0, 0)
            grid.addWidget(QLabel("Bottle name"), 0, 0)
            grid.addWidget(self.name, 0, 1)
            grid.addWidget(QLabel("Renderer"), 1, 0)
            grid.addWidget(self.renderer, 1, 1)
            layout.addLayout(grid)
            self.choice.idToggled.connect(lambda *_: self._sync())
            self._sync()
        for note in game.notes:
            n = QLabel(note)
            n.setProperty("role", "help")
            n.setWordWrap(True)
            layout.addWidget(n)
        warning = QLabel("The script downloads the newest release, so it needs the internet.")
        warning.setProperty("role", "help")
        layout.addWidget(warning)
        buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Ok | QDialogButtonBox.StandardButton.Cancel)
        buttons.button(QDialogButtonBox.StandardButton.Ok).setText("Install")
        buttons.button(QDialogButtonBox.StandardButton.Ok).setProperty("primary", True)
        buttons.accepted.connect(self.accept)
        buttons.rejected.connect(self.reject)
        layout.addWidget(buttons)
        self.setMinimumWidth(520)

    def _sync(self) -> None:
        new = self.choice.checkedId() == 1
        self.name.setEnabled(new)
        self.renderer.setEnabled(new)

    def args(self) -> list[str]:
        if self.bottle:
            return ["-y", "-c", str(self.bottle[0]), "-g", str(self.folder)]
        if self.choice.checkedId() == 0:
            return ["-y", "-p", "-g", str(self.folder)]
        return ["-y", "-b", self.name.text().strip() or self.game.bottle_name, "-r", self.renderer.currentData(), "-g", str(self.folder)]


class BackupsPage(QWidget):
    restore = pyqtSignal(str)

    def __init__(self, game: Game):
        super().__init__()
        self.game = game
        self.folder: Path | None = None
        layout = QVBoxLayout(self)
        layout.setContentsMargins(0, 0, 0, 0)
        intro = QLabel(
            "Each time the game saves, the mod keeps a copy. Restoring one puts it back as it was then; "
            "the save it replaces is kept as a backup too, so a restore can be undone. Close the game first."
        )
        intro.setWordWrap(True)
        intro.setObjectName("muted")
        layout.addWidget(intro)
        self.list = QListWidget()
        self.list.itemSelectionChanged.connect(self._sync)
        self.list.itemDoubleClicked.connect(lambda *_: self._restore())
        layout.addWidget(self.list, 1)
        row = QHBoxLayout()
        self.open_button = QPushButton("Open the backups folder")
        self.open_button.clicked.connect(lambda: self.folder and open_path(self.game.backups_dir(self.folder)))
        refresh = QPushButton("Refresh")
        refresh.clicked.connect(self.refresh)
        self.restore_button = QPushButton("Restore")
        self.restore_button.setProperty("primary", True)
        self.restore_button.clicked.connect(self._restore)
        row.addWidget(self.open_button)
        row.addWidget(refresh)
        row.addStretch(1)
        row.addWidget(self.restore_button)
        layout.addLayout(row)
        self.refresh()

    def set_folder(self, folder: Path | None) -> None:
        self.folder = folder
        self.refresh()

    def refresh(self) -> None:
        self.list.clear()
        backups = self.game.backups_dir(self.folder) if self.folder else None
        entries = []
        if backups and backups.is_dir():
            for p in backups.iterdir():
                m = _STAMP.match(p.name)
                if p.is_file() and m:
                    try:
                        when = datetime.strptime(m.group("stamp"), "%Y%m%d-%H%M%S")
                    except ValueError:
                        continue
                    entries.append((when, m.group("name"), p.name))
        for when, name, file_name in sorted(entries, reverse=True):
            item = QListWidgetItem(f"{when:%Y-%m-%d  %H:%M:%S}      {name.replace('+', ' / ')}")
            item.setData(Qt.ItemDataRole.UserRole, file_name)
            self.list.addItem(item)
        if not entries:
            item = QListWidgetItem("No backups yet. The mod makes one each time the game saves.")
            item.setFlags(Qt.ItemFlag.NoItemFlags)
            self.list.addItem(item)
        self.open_button.setEnabled(bool(backups and backups.is_dir()))
        self._sync()

    def _sync(self) -> None:
        item = self.list.currentItem()
        self.restore_button.setEnabled(bool(item and item.data(Qt.ItemDataRole.UserRole)))

    def _restore(self) -> None:
        item = self.list.currentItem()
        if item and item.data(Qt.ItemDataRole.UserRole):
            self.restore.emit(item.data(Qt.ItemDataRole.UserRole))


class GameTab(QWidget):
    status_message = pyqtSignal(str)

    def __init__(self, game: Game, settings: QSettings):
        super().__init__()
        self.game = game
        self.store = settings
        self.latest: str | None = None
        self.folder: Path | None = None
        self.runner = Runner(self)
        self.runner.line.connect(self._output)
        self.runner.finished.connect(self._finished)
        self.after_run = None
        self.script_game: str | None = None
        self.find_thread: FindThread | None = None

        layout = QVBoxLayout(self)
        layout.setContentsMargins(14, 12, 14, 12)
        layout.setSpacing(10)

        self.banner = QLabel()
        self.banner.setObjectName("banner")
        self.banner.setAlignment(Qt.AlignmentFlag.AlignCenter)
        self._banner = QPixmap(str(resource(game.banner)))
        self._banner_width = 0
        # The pixmap never asks for width, so the window can shrink past it
        self.banner.setSizePolicy(QSizePolicy.Policy.Ignored, QSizePolicy.Policy.Fixed)
        layout.addWidget(self.banner)

        # The game folder and what is in it
        card = QFrame()
        card.setObjectName("card")
        grid = QGridLayout(card)
        grid.setContentsMargins(12, 10, 12, 10)
        heading = QLabel("GAME FOLDER")
        heading.setObjectName("heading")
        grid.addWidget(heading, 0, 0, 1, 4)
        self.path = QComboBox()
        self.path.setEditable(True)
        self.path.lineEdit().setPlaceholderText(f"The folder holding {game.exe_names[0]}")
        # A moment later, not at once: this signal also comes from a click elsewhere,
        # and a new folder replaces the settings form that click may be going to
        self.path_entered = QTimer(self)
        self.path_entered.setSingleShot(True)
        self.path_entered.setInterval(0)
        self.path_entered.timeout.connect(self._path_entered)
        self.path.lineEdit().editingFinished.connect(self.path_entered.start)
        self.path.activated.connect(lambda _i: self.path_entered.start())
        grid.addWidget(self.path, 1, 0, 1, 2)
        browse = QPushButton("Browse")
        browse.clicked.connect(self.browse)
        grid.addWidget(browse, 1, 2)
        self.find_button = QPushButton("Find")
        self.find_button.setToolTip("Looks in Bottles, Heroic, Steam and ~/Games")
        self.find_button.clicked.connect(self.find)
        grid.addWidget(self.find_button, 1, 3)
        self.where = QLabel()
        self.where.setObjectName("muted")
        grid.addWidget(self.where, 2, 0, 1, 4)
        self.status = QLabel()
        grid.addWidget(self.status, 3, 0, 1, 4)
        grid.setColumnStretch(0, 1)
        layout.addWidget(card)

        # What the scripts do
        actions = QHBoxLayout()
        self.install_button = QPushButton("Install")
        self.install_button.clicked.connect(self.install)
        self.update_button = QPushButton("Update")
        self.update_button.clicked.connect(self.update_mod)
        self.uninstall_button = QPushButton("Uninstall")
        self.uninstall_button.clicked.connect(self.uninstall)
        self.cancel_button = QPushButton("Stop")
        self.cancel_button.clicked.connect(self.runner.stop)
        self.cancel_button.setVisible(False)
        for b in (self.install_button, self.update_button, self.uninstall_button, self.cancel_button):
            actions.addWidget(b)
        actions.addStretch(1)
        self.folder_button = QPushButton("Game folder")
        self.folder_button.clicked.connect(lambda: self.folder and open_path(self.folder))
        actions.addWidget(self.folder_button)
        self.photos_button = None
        if game.photos:
            self.photos_button = QPushButton("Photos")
            self.photos_button.clicked.connect(self.open_photos)
            actions.addWidget(self.photos_button)
        self.log_button = QPushButton("Log")
        self.log_button.setToolTip(game.logs[0])
        self.log_button.clicked.connect(self.open_log)
        actions.addWidget(self.log_button)
        self.minimap_button = None
        if game.minimap_file:
            self.minimap_button = QPushButton("Clear minimap")
            self.minimap_button.setToolTip(f"Deletes {game.minimap_file}: the rooms you have been in leave the minimap")
            self.minimap_button.clicked.connect(self.clear_minimap)
            actions.addWidget(self.minimap_button)
        self.debug_box = QCheckBox("Debug logging")
        self.debug_box.setToolTip("More detail in the mod's log (state changes, lookups, timings), for testing and bug reports.\n"
                                  "Sets Debug = 1 under [Log] in the mod's settings; takes effect the next time the game starts.")
        self.debug_box.toggled.connect(self.set_debug)
        actions.addWidget(self.debug_box)
        self.logs_button = QPushButton("Download logs")
        self.logs_button.setToolTip("Zips the logs, the settings and the newest crash report into your Downloads folder, "
                                    "named after the game, the mod's version and the time")
        self.logs_button.clicked.connect(self.download_logs)
        actions.addWidget(self.logs_button)
        layout.addLayout(actions)

        # Settings, backups, script output
        self.pages = QTabWidget()
        self.settings_page = SettingsPage(game)
        self.settings_page.saved.connect(self.refresh_debug)
        self.pages.addTab(self.settings_page, "Settings")
        self.backups_page = None
        if game.backups_folder:
            self.backups_page = BackupsPage(game)
            self.backups_page.restore.connect(self.restore)
            self.pages.addTab(self.backups_page, "Save backups")
        self.output = QPlainTextEdit()
        self.output.setObjectName("log")
        self.output.setReadOnly(True)
        self.output.setMaximumBlockCount(5000)
        self.output.setPlaceholderText("What the scripts print shows here.")
        self.pages.addTab(self.output, "Output")
        layout.addWidget(self.pages, 1)

        saved = self.store.value(f"folder/{game.key}", "", str)
        if saved:
            self.set_folder(saved)
        else:
            self.set_folder(None)

    # ---- The banner keeps its shape at any width ----

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        if self._banner.isNull():
            return
        width = max(200, min(self.width() - 28, 900))
        if width == self._banner_width:
            return
        self._banner_width = width
        scaled = self._banner.scaled(width, 190, Qt.AspectRatioMode.KeepAspectRatio, Qt.TransformationMode.SmoothTransformation)
        self.banner.setFixedHeight(scaled.height())
        self.banner.setPixmap(scaled)

    # ---- The folder ----

    def browse(self) -> None:
        start = str(self.folder or Path.home())
        chosen = QFileDialog.getExistingDirectory(self, f"The folder holding {self.game.exe_names[0]}", start)
        if chosen and self.settle_changes():
            self.set_folder(chosen)

    def _path_entered(self) -> None:
        """The path box was confirmed or left."""
        if QApplication.activeModalWidget():
            return
        text = self.path.currentText().strip()
        if (Path(text).expanduser() if text else None) == self.folder:
            return
        if self.settle_changes():
            self.set_folder(text)
        else:
            self.path.setEditText(str(self.folder) if self.folder else "")

    def settle_changes(self) -> bool:
        """Saves or drops unsaved settings, whichever the answer is. False: cancelled, or they could not be saved."""
        if not self.settings_page.has_changes():
            return True
        answer = QMessageBox.question(self, "Unsaved settings", "Save the settings you changed first?",
                                      QMessageBox.StandardButton.Save | QMessageBox.StandardButton.Discard | QMessageBox.StandardButton.Cancel)
        if answer == QMessageBox.StandardButton.Save:
            return self.settings_page.save()
        if answer == QMessageBox.StandardButton.Discard:
            self.settings_page.revert()
            return True
        return False

    def find(self, quiet: bool = False) -> None:
        if self.find_thread and self.find_thread.isRunning():
            return
        self.find_button.setEnabled(False)
        self.find_button.setText("Looking")
        self.find_thread = FindThread(self.game, self)
        self.find_thread.found.connect(lambda paths: self._found(paths, quiet))
        self.find_thread.start()

    def _found(self, paths: list[str], quiet: bool) -> None:
        self.find_button.setEnabled(True)
        self.find_button.setText("Find")
        current = str(self.folder) if self.folder else ""
        self.path.blockSignals(True)
        self.path.clear()
        for p in paths:
            self.path.addItem(p)
        self.path.setEditText(current or (paths[0] if paths else ""))
        self.path.blockSignals(False)
        if not paths:
            if not quiet:
                self.status_message.emit(f"No {self.game.short} found in Bottles, Heroic, Steam or ~/Games; use Browse.")
            return
        if not self.folder:
            self.set_folder(paths[0])
        if not quiet:
            self.status_message.emit(f"Found {len(paths)} {self.game.short} folder(s); pick one in the list.")
            if len(paths) > 1:
                self.path.showPopup()

    def set_folder(self, folder) -> None:
        path = Path(folder).expanduser() if folder else None
        if path and not self.game.is_game_folder(path):
            self.status.setText(f"No {self.game.exe_names[0]}" + (" and data folder" if self.game.needs_data_folder else "") + " in that folder.")
            self.status.setProperty("status", "bad")
            self.status.style().polish(self.status)
            path = None
        if path is None and folder:
            # Nothing of the last folder may stay in reach: its settings and backups would act on no folder
            self.folder = None
            self.where.setText("")
            self.settings_page.set_folder(None)
            self.refresh_debug()
            if self.backups_page:
                self.backups_page.set_folder(None)
            self._sync()
            return
        self.folder = path
        self.store.setValue(f"folder/{self.game.key}", str(path) if path else "")
        self.path.blockSignals(True)
        if path and self.path.findText(str(path)) < 0:
            self.path.addItem(str(path))
        self.path.setEditText(str(path) if path else "")
        self.path.blockSignals(False)
        self.settings_page.set_folder(path)
        self.refresh_debug()
        if self.backups_page:
            self.backups_page.set_folder(path)
        self.refresh_status()
        if not path and not folder:
            self.find(quiet=True)

    # ---- What is installed ----

    def installed_version(self) -> tuple[bool, str | None]:
        if not self.folder:
            return False, None
        manifest = self.folder / self.game.manifest
        if not manifest.is_file():
            return False, None
        version = None
        try:
            for line in manifest.read_text(errors="replace").splitlines():
                if line.startswith("version="):
                    version = line.split("=", 1)[1].strip()
                elif line.startswith("updated=") and not version:
                    version = line.split()[-1]
        except OSError:
            pass
        if not version_tuple(version):
            # the plugin's log names its version on its first line
            try:
                first = (self.folder / self.game.logs[0]).read_text(errors="replace").splitlines()[0]
                if version_tuple(first):
                    version = "v" + ".".join(map(str, version_tuple(first)))
            except (OSError, IndexError):
                pass
        return True, version

    def set_latest(self, tag: str | None) -> None:
        self.latest = tag
        self.refresh_status()

    def refresh_status(self) -> None:
        if not self.folder:
            self.where.setText("")
            self.status.setText("Pick the game folder: Find looks in the usual places, Browse lets you choose.")
            self.status.setProperty("status", "")
        else:
            bottle = bottle_of(self.folder)
            self.where.setText(f"In the Bottles bottle “{bottle[1]}”" if bottle else "Outside Bottles: Heroic, Steam or another prefix")
            installed, version = self.installed_version()
            latest = version_tuple(self.latest)
            if not installed:
                self.status.setText(f"{self.game.plugin_name} is not installed here yet.")
                self.status.setProperty("status", "warn")
            elif latest and version_tuple(version) and version_tuple(version) < latest:
                self.status.setText(f"{self.game.plugin_name} {version} is installed. {self.latest} is out: press Update.")
                self.status.setProperty("status", "warn")
            else:
                shown = version if version and version not in ("latest",) else "(version not recorded)"
                self.status.setText(f"{self.game.plugin_name} {shown} is installed" + (" and up to date." if latest and version_tuple(version) else "."))
                self.status.setProperty("status", "good")
        self.status.style().polish(self.status)
        self._sync()

    def _sync(self) -> None:
        busy = self.runner.running()
        installed = bool(self.folder) and self.installed_version()[0]
        update_ready = installed and version_tuple(self.latest) and version_tuple(self.installed_version()[1]) and \
            version_tuple(self.installed_version()[1]) < version_tuple(self.latest)
        self.install_button.setEnabled(bool(self.folder) and not busy)
        self.install_button.setText("Reinstall" if installed else "Install")
        self.install_button.setProperty("primary", bool(self.folder) and not installed)
        self.update_button.setEnabled(installed and not busy)
        self.update_button.setProperty("primary", bool(update_ready))
        self.uninstall_button.setEnabled(installed and not busy)
        self.cancel_button.setVisible(busy)
        for b in (self.install_button, self.update_button):
            b.style().polish(b)
        has = bool(self.folder)
        self.folder_button.setEnabled(has)
        self.log_button.setEnabled(has and (self.folder / self.game.logs[0]).is_file())
        self.logs_button.setEnabled(has and not busy)
        self.debug_box.setEnabled(has and (self.folder / self.game.ini_path).is_file())
        if self.photos_button:
            self.photos_button.setEnabled(has)
        if self.minimap_button:
            self.minimap_button.setEnabled(has and (self.folder / self.game.minimap_file).is_file() and not busy)

    # ---- The scripts ----

    def run_script(self, script: str, args: list[str], what: str, after=None) -> bool:
        if self.runner.running():
            return False
        if not self.settle_changes():
            return False
        self.pages.setCurrentWidget(self.output)
        self.output.appendPlainText(f"\n==== {what}: {datetime.now():%Y-%m-%d %H:%M:%S}")
        self.output.appendPlainText("$ bash " + " ".join([Path(script).name, *[f'"{a}"' if " " in a else a for a in args]]))
        self.after_run = after
        self.runner.start("bash", [str(resource(script)), *args], cwd=Path.home())
        self.status_message.emit(f"{what} running")
        self._sync()
        return True

    def _output(self, line: str) -> None:
        # curl's progress meter means nothing once it is cut into lines
        if _CURL_METER.match(line):
            return
        self.output.appendPlainText(line)
        # The scripts name the folder they worked in: after copying into a new bottle, that copy
        m = re.match(r"^==> Game(?: \([^)]*\))?: (.+)$", line)
        if m:
            self.script_game = m.group(1).strip()

    def _finished(self, code: int) -> None:
        stopped = self.runner.stopped
        self.output.appendPlainText("==== stopped" if stopped else f"==== finished ({'done' if code == 0 else f'exit code {code}'})")
        self.status_message.emit("Stopped" if stopped else "Done" if code == 0 else f"The script stopped with exit code {code}; see Output")
        after, self.after_run = self.after_run, None
        if after:
            after(code)
        self.set_folder(str(self.folder) if self.folder else None)
        if code != 0 and not stopped:
            QMessageBox.warning(self, "Something went wrong", "The script did not finish. Its last lines in Output say why.")

    def install(self) -> None:
        if not self.folder:
            return
        dialog = InstallDialog(self.game, self.folder, self)
        if dialog.exec() != QDialog.DialogCode.Accepted:
            return
        self.script_game = None

        def after(code: int) -> None:
            # A copy made in a new bottle is the game from now on
            if code == 0 and self.script_game and Path(self.script_game) != self.folder and self.game.is_game_folder(Path(self.script_game)):
                self.folder = Path(self.script_game)
                self.status_message.emit(f"Now managing the copy in the bottle: {self.folder}")

        self.run_script(self.game.setup_script, dialog.args(), "Install", after)

    def update_mod(self) -> None:
        if self.folder:
            self.run_script(self.game.update_script, [str(self.folder)], "Update")

    def location_args(self) -> list[str]:
        bottle = bottle_of(self.folder)
        if bottle:
            return ["-c", str(bottle[0]), "-g", str(self.folder)]
        return ["-p", "-g", str(self.folder)]

    def uninstall(self) -> None:
        if not self.folder:
            return
        answer = QMessageBox.question(self, "Uninstall",
                                      f"Remove {self.game.plugin_name} from {self.folder}?\n\n"
                                      "The game's own files the install replaced are put back. Your saves, photos and backups stay.")
        if answer == QMessageBox.StandardButton.Yes:
            self.run_script(self.game.setup_script, ["-y", "-u", *self.location_args()], "Uninstall")

    def restore(self, file_name: str) -> None:
        name = _STAMP.match(file_name).group("name") if _STAMP.match(file_name) else file_name
        answer = QMessageBox.question(self, "Restore a save",
                                      f"Put back {name} from this backup?\n\nClose the game first. The save it replaces is kept as a backup.")
        if answer == QMessageBox.StandardButton.Yes:
            self.run_script(self.game.setup_script, ["-S", file_name, *self.location_args()], "Restore",
                            lambda code: self.backups_page and self.backups_page.refresh())

    # ---- Folders, logs, minimap, report ----

    def open_photos(self) -> None:
        photos = self.folder / self.game.photos
        if photos.is_dir():
            open_path(photos)
        else:
            QMessageBox.information(self, "No photos yet", f"Photos go to {photos} once you take one in photo mode.")

    def open_log(self) -> None:
        log = self.folder / self.game.logs[0]
        if log.is_file():
            open_path(log)

    def clear_minimap(self) -> None:
        data = self.folder / self.game.minimap_file
        answer = QMessageBox.question(self, "Clear the minimap",
                                      "Forget every room the minimap remembers? It fills in again as you play.\n\nClose the game first, or it writes them back.")
        if answer == QMessageBox.StandardButton.Yes:
            try:
                data.unlink(missing_ok=True)
                self.status_message.emit("Minimap cleared")
            except OSError as error:
                QMessageBox.warning(self, "Not cleared", str(error))
            self._sync()

    # ---- Debug logging and the logs zip ----

    def refresh_debug(self) -> None:
        """The checkbox shows what the mod's settings file says."""
        on = False
        if self.folder and (self.folder / self.game.ini_path).is_file():
            try:
                value = IniFile.load(self.folder / self.game.ini_path).get("Log", "Debug")
                on = (value or "0").strip() not in ("", "0")
            except (OSError, ValueError):
                pass
        self.debug_box.blockSignals(True)
        self.debug_box.setChecked(on)
        self.debug_box.blockSignals(False)

    def set_debug(self, on: bool) -> None:
        if not self.folder:
            return
        path = self.folder / self.game.ini_path
        value = "1" if on else "0"
        try:
            ini = IniFile.load(path)
            defaults = IniFile.load(resource(self.game.default_ini))
            ini.set("Log", "Debug", value, template=defaults.line_of("Log", "Debug"))
            ini.save(path)
        except (OSError, ValueError) as error:
            QMessageBox.warning(self, "Not saved", f"Debug logging could not be set:\n{error}")
            self.refresh_debug()
            return
        self.settings_page.apply_external("Log", "Debug", value)
        self.status_message.emit(f"Debug logging {'on' if on else 'off'}; it takes effect the next time the game starts")

    def download_logs(self) -> None:
        if not self.folder:
            return
        downloads = QStandardPaths.writableLocation(QStandardPaths.StandardLocation.DownloadLocation)
        out_dir = Path(downloads) if downloads and Path(downloads).is_dir() else Path.home()
        try:
            path = report.make(self.game, self.folder, self.installed_version()[1], out_dir)
        except OSError as error:
            QMessageBox.warning(self, "No zip", f"The logs could not be zipped:\n{error}")
            return
        box = QMessageBox(self)
        box.setWindowTitle("Logs saved")
        box.setTextFormat(Qt.TextFormat.RichText)
        box.setText(f"Saved as<br><b>{path}</b><br><br>Attach it to a new issue on "
                    f"<a href='https://github.com/NullAngst/Silent_Hill_Linux_Mods/issues'>the project's issues page</a>, "
                    "with what you did and what happened. It holds your logs and settings, which name your folders."
                    + ("" if self.debug_box.isChecked() else "<br><br>For more detail, tick Debug logging, play until it happens again, "
                       "and download the logs again."))
        box.addButton("Show the file", QMessageBox.ButtonRole.ActionRole).clicked.connect(lambda: open_path(path.parent))
        box.addButton(QMessageBox.StandardButton.Close)
        box.exec()

    def busy(self) -> bool:
        return self.runner.running()

    def shut_down(self) -> None:
        """Before the window goes: a thread or script still running would take the app down with it."""
        self.runner.stop()
        if self.find_thread:
            self.find_thread.requestInterruption()
            self.find_thread.wait()
