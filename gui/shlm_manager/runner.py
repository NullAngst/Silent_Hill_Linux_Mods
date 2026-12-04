"""Runs the mods' scripts and other tools, with their output streamed back.

Scripts get no terminal: their input is closed straight away, so every
question they would ask takes its default, and the window passes flags for
anything that should not be the default.
"""

from __future__ import annotations

import re
import shutil
from pathlib import Path

from PyQt6.QtCore import QObject, QProcess, QProcessEnvironment, pyqtSignal

from shlm_manager.games import clean_environment

_ANSI = re.compile(r"\x1b\[[0-9;?]*[A-Za-z]")


def environment() -> QProcessEnvironment:
    env = QProcessEnvironment()
    for k, v in clean_environment().items():
        env.insert(k, v)
    return env


class Runner(QObject):
    """One command at a time; lines as they come, then the exit code."""

    line = pyqtSignal(str)
    finished = pyqtSignal(int)

    def __init__(self, parent: QObject | None = None):
        super().__init__(parent)
        self.process: QProcess | None = None
        self._partial = ""

    def running(self) -> bool:
        return self.process is not None and self.process.state() != QProcess.ProcessState.NotRunning

    def start(self, program: str, args: list[str], cwd: Path | None = None) -> None:
        if self.running():
            raise RuntimeError("already running")
        self._partial = ""
        p = QProcess(self)
        p.setProcessEnvironment(environment())
        p.setProcessChannelMode(QProcess.ProcessChannelMode.MergedChannels)
        if cwd:
            p.setWorkingDirectory(str(cwd))
        p.readyReadStandardOutput.connect(self._read)
        p.finished.connect(self._done)
        p.errorOccurred.connect(self._error)
        self.process = p
        p.start(program, args)
        p.closeWriteChannel()

    def stop(self) -> None:
        if self.running():
            self.process.terminate()
            if not self.process.waitForFinished(3000):
                self.process.kill()

    def _read(self) -> None:
        data = bytes(self.process.readAllStandardOutput()).decode("utf-8", errors="replace")
        text = _ANSI.sub("", self._partial + data).replace("\r\n", "\n")
        *lines, self._partial = re.split(r"[\n\r]", text)
        for l in lines:
            self.line.emit(l)

    def _done(self, code: int, status: QProcess.ExitStatus) -> None:
        if self._partial:
            self.line.emit(_ANSI.sub("", self._partial))
            self._partial = ""
        self.finished.emit(code if status == QProcess.ExitStatus.NormalExit else -1)

    def _error(self, error: QProcess.ProcessError) -> None:
        if error == QProcess.ProcessError.FailedToStart:
            self.line.emit(f"Could not start {self.process.program()}.")
            self.finished.emit(-1)


def open_path(path: Path) -> bool:
    """Opens a folder or file in the desktop's own program, outside the AppImage's libraries."""
    opener = shutil.which("xdg-open")
    if not opener:
        return False
    p = QProcess()
    p.setProgram(opener)
    p.setArguments([str(path)])
    p.setProcessEnvironment(environment())
    ok, _ = p.startDetached()
    return ok


def fetch_text(url: str, done, parent: QObject | None = None) -> None:
    """Downloads a small text with curl, as the scripts do; done(text or None) when it ends."""
    curl = shutil.which("curl")
    if not curl:
        done(None)
        return
    p = QProcess(parent)
    p.setProcessEnvironment(environment())

    def finished(code: int, _status) -> None:
        text = bytes(p.readAllStandardOutput()).decode("utf-8", errors="replace") if code == 0 else None
        p.deleteLater()
        done(text)

    p.finished.connect(finished)
    p.start(curl, ["-fsSL", "--max-time", "15", "-H", "Accept: application/vnd.github+json", url])
