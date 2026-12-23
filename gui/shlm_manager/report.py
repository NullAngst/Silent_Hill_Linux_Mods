"""Download logs: one zip with what a bug report needs.

Named <game>-<mod version>-<unix time>.zip, like sh3-v1.4.0-1764850000.zip,
and saved in the Downloads folder (or the home folder when there is none).
"""

from __future__ import annotations

import platform
import time
import zipfile
from datetime import datetime
from pathlib import Path

from shlm_manager.games import Game, bottle_of
from shlm_manager.version import __version__

# Other programs' settings worth seeing beside the mod's own
_OTHER_SETTINGS = ("Xidi.ini", "d3d8.ini", "dxcfg.ini", "dxvk.conf")


def _os_name() -> str:
    try:
        for line in Path("/etc/os-release").read_text().splitlines():
            if line.startswith("PRETTY_NAME="):
                return line.split("=", 1)[1].strip('"')
    except OSError:
        pass
    return platform.system()


def file_name(game: Game, version: str | None, now: float | None = None) -> str:
    version = (version or "unknown").strip() or "unknown"
    safe = "".join(c if c.isalnum() or c in ".-_" else "_" for c in version)
    return f"{game.key}-{safe}-{int(now if now is not None else time.time())}.zip"


def make(game: Game, folder: Path, version: str | None, out_dir: Path) -> Path:
    out_dir.mkdir(parents=True, exist_ok=True)
    path = out_dir / file_name(game, version)
    bottle = bottle_of(folder)
    summary = [
        f"SHLM-Manager {__version__}",
        f"Game: {game.title}",
        f"Mod: {game.plugin_name} {version or '(version not recorded)'}",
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
    added: list[str] = []
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, strict_timestamps=False) as z:
        for name in (*game.logs, game.ini_path, game.manifest, *_OTHER_SETTINGS):
            for f in sorted(folder.glob(name)) if any(c in name for c in "*?[") else [folder / name]:
                if f.is_file() and f.name not in added:
                    z.write(f, f.relative_to(folder).as_posix())
                    added.append(f.name)
        if game.crash_glob:
            dumps = sorted(folder.glob(game.crash_glob), key=lambda p: p.stat().st_mtime, reverse=True)
            if dumps:
                z.write(dumps[0], dumps[0].name)
                added.append(dumps[0].name)
        summary += ["", "In this zip:", *added]
        z.writestr("summary.txt", "\n".join(summary) + "\n")
    return path
