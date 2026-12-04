"""The window: a tab per game, the theme switch and the update check."""

from __future__ import annotations

import json
import sys

from PyQt6.QtCore import QSettings, Qt, QTimer
from PyQt6.QtGui import QCloseEvent, QIcon
from PyQt6.QtWidgets import (
    QApplication, QComboBox, QHBoxLayout, QLabel, QMainWindow, QMessageBox, QPushButton, QStatusBar, QTabWidget,
    QVBoxLayout, QWidget,
)

from shlm_manager import theme
from shlm_manager.game_tab import GameTab, version_tuple
from shlm_manager.games import GAMES, REPO, REPO_URL, resource
from shlm_manager.runner import fetch_text, open_path
from shlm_manager.version import __version__

LATEST_API = f"https://api.github.com/repos/{REPO}/releases/latest"


class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.store = QSettings("SHLM", "SHLM-Manager")
        self.setWindowTitle("SHLM-Manager")
        self.setWindowIcon(QIcon(str(resource("gui/shlm-manager.png"))))
        self.latest: dict | None = None

        central = QWidget()
        layout = QVBoxLayout(central)
        layout.setContentsMargins(14, 12, 14, 6)

        top = QHBoxLayout()
        title = QLabel("SILENT HILL")
        title.setObjectName("appTitle")
        sub = QLabel("LINUX MODS MANAGER")
        sub.setObjectName("appTitle")
        sub.setProperty("accent", True)
        top.addWidget(title)
        top.addWidget(sub)
        version = QLabel(__version__)
        version.setObjectName("muted")
        top.addWidget(version, 0, Qt.AlignmentFlag.AlignBottom)
        top.addStretch(1)
        top.addWidget(QLabel("Theme"))
        self.theme_box = QComboBox()
        self.theme_box.addItem("Fog (dark)", "Fog")
        self.theme_box.addItem("Mist (light)", "Mist")
        self.theme_box.setCurrentIndex(max(0, self.theme_box.findData(self.store.value("theme", "Fog", str))))
        self.theme_box.currentIndexChanged.connect(self.change_theme)
        top.addWidget(self.theme_box)
        self.update_button = QPushButton("Check for updates")
        self.update_button.clicked.connect(lambda: self.check_updates(quiet=False))
        top.addWidget(self.update_button)
        layout.addLayout(top)

        self.tabs = QTabWidget()
        self.tabs.setDocumentMode(False)
        self.game_tabs: list[GameTab] = []
        for game in GAMES:
            tab = GameTab(game, self.store)
            tab.status_message.connect(lambda text: self.statusBar().showMessage(text, 8000))
            self.tabs.addTab(tab, game.short.upper())
            self.game_tabs.append(tab)
        self.tabs.setCurrentIndex(int(self.store.value("tab", 1, int)))
        self.tabs.currentChanged.connect(lambda i: self.store.setValue("tab", i))
        layout.addWidget(self.tabs, 1)
        self.setCentralWidget(central)
        self.setStatusBar(QStatusBar())

        geometry = self.store.value("geometry")
        if geometry:
            self.restoreGeometry(geometry)
        else:
            self.resize(1000, 860)
        QTimer.singleShot(400, lambda: self.check_updates(quiet=True))

    def change_theme(self) -> None:
        name = self.theme_box.currentData()
        self.store.setValue("theme", name)
        theme.apply(QApplication.instance(), name)

    # ---- Releases: the mods' newest version, and this app's ----

    def check_updates(self, quiet: bool) -> None:
        self.update_button.setEnabled(False)
        self.statusBar().showMessage("Checking the newest release")
        fetch_text(LATEST_API, lambda text: self._latest(text, quiet), self)

    def _latest(self, text: str | None, quiet: bool) -> None:
        self.update_button.setEnabled(True)
        try:
            data = json.loads(text) if text else None
        except ValueError:
            data = None
        if not data or "tag_name" not in data:
            self.statusBar().showMessage("Could not reach GitHub to check for updates", 8000)
            if not quiet:
                QMessageBox.information(self, "No answer", "GitHub could not be reached. Check the internet connection and try again.")
            return
        tag = data["tag_name"]
        for tab in self.game_tabs:
            tab.set_latest(tag)
        mine, newest = version_tuple(__version__), version_tuple(tag)
        app_name = "SHLM-Manager-x86_64.AppImage"
        has_app = any(a.get("name") == app_name for a in data.get("assets", []))
        if mine and newest and newest > mine and has_app:
            self.statusBar().showMessage(f"SHLM-Manager {tag} is out", 0)
            box = QMessageBox(self)
            box.setWindowTitle("A new SHLM-Manager")
            box.setText(f"SHLM-Manager {tag} is out; this is {__version__}.\n\n"
                        f"Download {app_name} from the release page and use it in place of this one.")
            open_button = box.addButton("Open the release page", QMessageBox.ButtonRole.AcceptRole)
            box.addButton(QMessageBox.StandardButton.Close)
            box.exec()
            if box.clickedButton() is open_button:
                open_path(data.get("html_url") or f"{REPO_URL}/releases/latest")
            return
        self.statusBar().showMessage(f"Newest release: {tag}", 8000)
        if not quiet:
            text = f"The newest release is {tag}."
            if not mine:
                text += f"\n\nThis SHLM-Manager runs from source ({__version__}), so it has nothing to compare."
            else:
                text += " SHLM-Manager is up to date."
            text += "\n\nEach game's tab says whether its mod has an update."
            QMessageBox.information(self, "Up to date", text)

    def closeEvent(self, event: QCloseEvent) -> None:
        if any(t.busy() for t in self.game_tabs):
            answer = QMessageBox.question(self, "A script is running", "A script is still running. Stop it and quit?")
            if answer != QMessageBox.StandardButton.Yes:
                event.ignore()
                return
            for t in self.game_tabs:
                t.runner.stop()
        if any(t.settings_page.has_changes() for t in self.game_tabs):
            answer = QMessageBox.question(self, "Unsaved settings", "Some settings are not saved. Quit anyway?")
            if answer != QMessageBox.StandardButton.Yes:
                event.ignore()
                return
        self.store.setValue("geometry", self.saveGeometry())
        event.accept()


def main() -> int:
    app = QApplication(sys.argv)
    app.setApplicationName("SHLM-Manager")
    app.setOrganizationName("SHLM")
    app.setDesktopFileName("shlm-manager")
    theme.load_fonts()
    theme.apply(app, QSettings("SHLM", "SHLM-Manager").value("theme", "Fog", str))
    window = MainWindow()
    window.show()
    return app.exec()
