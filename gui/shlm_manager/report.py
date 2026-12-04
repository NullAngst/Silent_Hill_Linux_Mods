"""The bug report: one zip with what a bug report needs, saved in your home folder."""

from __future__ import annotations

import platform
import zipfile
from datetime import datetime
from pathlib import Path

from shlm_manager.games import Game, bottle_of
from shlm_manager.version import __version__


def _os_name() -> str:
    try:
        for line in Path("/etc/os-release").read_text().splitlines():
            if line.startswith("PRETTY_NAME="):
                return line.split("=", 1)[1].strip('"')
    except OSError:
        pass
    return platform.system()


def make(game: Game, folder: Path, out_dir: Path | None = None) -> Path:
    out_dir = out_dir or Path.home()
    path = out_dir / f"SHLM_{game.key}_report_{datetime.now():%Y%m%d-%H%M%S}.zip"
    bottle = bottle_of(folder)
    summary = [
        f"SHLM-Manager {__version__}",
        f"Game: {game.title}",
        f"Folder: {folder}",
        f"Bottle: {bottle[1]}" if bottle else "Installed in place (not in a Bottles bottle)",
        f"System: {_os_name()}, Linux {platform.release()}",
        f"Created: {datetime.now():%Y-%m-%d %H:%M:%S}",
        "",
        "Files in the game folder:",
    ]
    try:
        summary += sorted(p.name + ("/" if p.is_dir() else "") for p in folder.iterdir())
    except OSError:
        summary.append("(could not list)")
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("summary.txt", "\n".join(summary) + "\n")
        for name in (*game.logs, game.ini_path, game.manifest, "Xidi.ini", "d3d8.ini", "dxcfg.ini"):
            f = folder / name
            if f.is_file():
                z.write(f, name)
        if game.crash_glob:
            dumps = sorted(folder.glob(game.crash_glob), key=lambda p: p.stat().st_mtime, reverse=True)
            if dumps:
                z.write(dumps[0], dumps[0].name)
    return path
