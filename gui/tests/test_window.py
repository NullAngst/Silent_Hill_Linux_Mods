"""Uses SHLM-Manager's window the way a person would, without a display.

    python3 gui/tests/test_window.py

Needs PyQt6. Plain asserts, no test framework. The build workflow runs it.
Nothing outside a temporary folder is read or written.
"""

import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "gui"))

_temp = tempfile.TemporaryDirectory()
HOME = Path(_temp.name)
os.environ.update(HOME=str(HOME), XDG_CONFIG_HOME=str(HOME / "config"), QT_QPA_PLATFORM="offscreen")

from PyQt6.QtCore import QPoint, Qt  # noqa: E402
from PyQt6.QtTest import QTest  # noqa: E402
from PyQt6.QtWidgets import QApplication, QMessageBox  # noqa: E402

from shlm_manager import app as app_module, finder  # noqa: E402
from shlm_manager.games import GAMES  # noqa: E402
from shlm_manager.runner import Runner  # noqa: E402

failures = 0


def check(ok, what):
    global failures
    print(("ok    " if ok else "FAIL  ") + what, flush=True)
    if not ok:
        failures += 1


# Every message box is answered here and noted down
asked: list[str] = []
answer = QMessageBox.StandardButton.Yes


def _box(_parent, title, *_args):
    asked.append(title)
    return answer


for name in ("question", "warning", "information"):
    setattr(QMessageBox, name, staticmethod(_box))
slot_errors: list[str] = []
sys.excepthook = lambda kind, value, _trace: slot_errors.append(f"{kind.__name__}: {value}")
app_module.fetch_text = lambda _url, done, _parent=None: done(None)     # no internet

qt = QApplication(sys.argv)
sh3 = GAMES[1]


def make_game(name: str) -> Path:
    folder = HOME / name
    (folder / "data").mkdir(parents=True)
    (folder / "scripts").mkdir()
    (folder / sh3.exe_names[0]).write_bytes(b"MZ")
    (folder / sh3.ini_path).write_bytes((ROOT / sh3.default_ini).read_bytes())
    (folder / sh3.manifest).write_text("version=v1.5.0\n")
    return folder


first, second = make_game("first"), make_game("second")
window = app_module.MainWindow()
window.show()
window.tabs.setCurrentIndex(1)
tab = window.game_tabs[1]
tab.set_folder(str(first))
QTest.qWait(50)
page = tab.settings_page


def control(name):
    return next(c for c in page.controls if c.field.name == name)


def type_path(text):
    tab.path.setFocus()
    tab.path.lineEdit().selectAll()
    QTest.keyClicks(tab.path.lineEdit(), text)


# A click on a setting while the cursor is still in the path box, as it is at start
tab.path.setFocus()
box = control("Display.VSync").widget
was = box.isChecked()
page.scroll.ensureWidgetVisible(box)
QTest.qWait(20)
QTest.mouseClick(box, Qt.MouseButton.LeftButton, pos=QPoint(8, box.height() // 2))
QTest.qWait(50)
check(control("Display.VSync").widget.isChecked() != was, "a click from the path box to a setting reaches the setting")
check(page.has_changes(), "and counts as a change")
tab.path.setFocus()
QTest.keyClick(tab.path.lineEdit(), Qt.Key.Key_Return)
QTest.qWait(50)
check(page.has_changes() and not asked, "Enter on the same path keeps the change and asks nothing")

# Another folder with a change not saved
answer = QMessageBox.StandardButton.Cancel
type_path(str(second))
QTest.keyClick(tab.path.lineEdit(), Qt.Key.Key_Return)
QTest.qWait(50)
check(asked == ["Unsaved settings"] and tab.folder == first and tab.path.currentText() == str(first) and page.has_changes(),
      "another folder asks first; Cancel stays")
answer = QMessageBox.StandardButton.Discard
type_path(str(second))
QTest.keyClick(tab.path.lineEdit(), Qt.Key.Key_Return)
QTest.qWait(50)
check(tab.folder == second and not page.has_changes(), "Discard goes there")

# Values the lists do not have
limit = control("Fixes.FPSLimit")
limit.widget.setFocus()
limit.widget.lineEdit().selectAll()
QTest.keyClicks(limit.widget.lineEdit(), "75")
QTest.keyClick(limit.widget.lineEdit(), Qt.Key.Key_Return)
key = control("Keys.Minimap")
key.widget.setFocus()
key.widget.lineEdit().selectAll()
QTest.keyClicks(key.widget.lineEdit(), "f7")
QTest.keyClick(key.widget.lineEdit(), Qt.Key.Key_Return)
page.save()
check(page.ini.get("Fixes", "FPSLimit") == "75", "a number typed into a list is saved as typed")
check(page.ini.get("Keys", "Minimap") == "F7", "a key typed in lower case is saved by its name")

# A script finishing reads the settings again; what was not saved yet stays
control("Camera.Distance").widget.setValue(4.5)
tab.set_folder(str(second))
check(control("Camera.Distance").get() == "4.5" and page.has_changes(), "a refresh of the same folder keeps unsaved changes")
page.revert()

# A folder without the game
(HOME / "no game here").mkdir()
type_path(str(HOME / "no game here"))
QTest.keyClick(tab.path.lineEdit(), Qt.Key.Key_Return)
QTest.qWait(50)
check(tab.folder is None and not page.controls and not page.save_button.isEnabled(), "a folder without the game clears the settings page")
check(tab.backups_page.folder is None and not tab.backups_page.restore_button.isEnabled(), "and the save backups")

# Stop ends what the script started too
lines: list[str] = []
codes: list[int] = []
runner = Runner()
runner.line.connect(lines.append)
runner.finished.connect(codes.append)
runner.start("bash", ["-c", "printf 'one\\r\\ncaf\\303'; sleep 0.3; printf '\\251\\n'; sleep 97.531 & wait"])
QTest.qWait(900)


def child_runs() -> bool:
    return bool(subprocess.run(["pgrep", "-fx", "sleep 97.531"], capture_output=True).stdout)


check(lines == ["one", "café"], "output cut inside a character and at \\r\\n comes out whole")
check(child_runs(), "the script's own command runs")
runner.stop()
QTest.qWait(200)
check(not child_runs() and runner.stopped and len(codes) == 1, "Stop ends it with the script")


# Closing while Find is still looking
def slow_find(_game, stop=lambda: False):
    end = time.monotonic() + 20
    while time.monotonic() < end and not stop():
        time.sleep(0.01)
    return []


finder.find = slow_find
tab.find()
QTest.qWait(50)
check(tab.find_thread.isRunning(), "Find is looking")
answer = QMessageBox.StandardButton.Yes
start = time.monotonic()
window.close()
check(not tab.find_thread.isRunning() and time.monotonic() - start < 5, "closing the window ends it")

check(not slot_errors, "no errors behind the scenes" + (f": {slot_errors}" if slot_errors else ""))
print("all passed" if not failures else f"{failures} FAILED")
sys.stdout.flush()
sys.exit(1 if failures else 0)
