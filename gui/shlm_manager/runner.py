"""Runs the mods' scripts and other tools, with their output streamed back.

Scripts get no terminal: their input is closed straight away, so every
question they would ask takes its default, and the window passes flags for
anything that should not be the default.
"""

from __future__ import annotations

import codecs
import os
import re
import shutil
import signal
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
        self.stopped = False        # the last command was ended by stop()
        self._own_group = False
        self._partial = ""
        self._decoder = codecs.getincrementaldecoder("utf-8")("replace")

    def running(self) -> bool:
        return self.process is not None and self.process.state() != QProcess.ProcessState.NotRunning

    def start(self, program: str, args: list[str], cwd: Path | None = None) -> None:
        if self.running():
            raise RuntimeError("already running")
        self._partial = ""
        self._decoder.reset()
        self.stopped = False
        p = QProcess(self)
        p.setProcessEnvironment(environment())
        p.setProcessChannelMode(QProcess.ProcessChannelMode.MergedChannels)
        if cwd:
            p.setWorkingDirectory(str(cwd))
        p.readyReadStandardOutput.connect(self._read)
        p.finished.connect(self._done)
        p.errorOccurred.connect(self._error)
        # A session of its own, so stop() reaches what the script started too (Qt 6.7 and newer)
        flag = getattr(getattr(QProcess, "UnixProcessFlag", None), "CreateNewSession", None)
        self._own_group = flag is not None
        if self._own_group:
            p.setUnixProcessParameters(flag)
        self.process = p
        p.start(program, args)
        p.closeWriteChannel()

    def stop(self) -> None:
        if self.running():
            self.stopped = True
            self._signal(signal.SIGTERM)
            if not self.process.waitForFinished(3000):
                self._signal(signal.SIGKILL)

    def _signal(self, number: signal.Signals) -> None:
        """To the script and what it runs: a copy or a download must not go on after Stop."""
        pid = self.process.processId()
        if self._own_group and pid:
            try:
                os.killpg(pid, number)
                return
            except OSError:
                pass
        self.process.terminate() if number == signal.SIGTERM else self.process.kill()

    def _read(self) -> None:
        # Output comes in pieces: one can end inside a character, or between \r and \n
        data = self._decoder.decode(bytes(self.process.readAllStandardOutput()))
        text = _ANSI.sub("", self._partial + data)
        *lines, self._partial = re.split(r"\r\n|\n|\r(?!\Z)", text)
        for l in lines:
            self.line.emit(l)

    def _done(self, code: int, status: QProcess.ExitStatus) -> None:
        if self._partial.strip():
            self.line.emit(_ANSI.sub("", self._partial).rstrip("\r"))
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
