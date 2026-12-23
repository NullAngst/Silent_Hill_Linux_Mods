"""Looks for the games where Bottles, Heroic and Steam keep them.

Only folders are read; nothing is changed. Each search stops a few levels
down, so a large library still takes a second or two at most.
"""

from __future__ import annotations

import json
import os
import re
from collections.abc import Callable
from pathlib import Path

from shlm_manager.games import Game

HOME = Path.home()

BOTTLES_ROOTS = (
    HOME / ".var/app/com.usebottles.bottles/data/bottles/bottles",
    HOME / ".local/share/bottles/bottles",
)
HEROIC_CONFIGS = (
    HOME / ".config/heroic",
    HOME / ".var/app/com.heroicgameslauncher.hgl/config/heroic",
)
STEAM_ROOTS = (
    HOME / ".steam/steam",
    HOME / ".local/share/Steam",
    HOME / ".var/app/com.valvesoftware.Steam/data/Steam",
)
OTHER_ROOTS = (
    HOME / "Games",
    HOME / ".wine/drive_c",
)
SKIP = {"windows", "users", "programdata", "proton_dist", "dxvk", "shadercache", "compatdata", "temp"}


def _walk(root: Path, game: Game, depth: int, found: list[Path], stop: Callable[[], bool]) -> None:
    if depth < 0 or stop():
        return
    try:
        entries = list(os.scandir(root))
    except OSError:
        return
    names = {e.name.lower() for e in entries if e.is_file(follow_symlinks=False)}
    if any(exe.lower() in names for exe in game.exe_names) and game.is_game_folder(root):
        found.append(root)
        return
    for e in entries:
        if e.is_dir(follow_symlinks=False) and e.name.lower() not in SKIP and not e.name.startswith("."):
            _walk(Path(e.path), game, depth - 1, found, stop)


def _steam_libraries() -> list[Path]:
    libraries = []
    for root in STEAM_ROOTS:
        vdf = root / "steamapps/libraryfolders.vdf"
        if (root / "steamapps").is_dir():
            libraries.append(root / "steamapps/common")
        try:
            for path in re.findall(r'"path"\s+"([^"]+)"', vdf.read_text(errors="replace")):
                libraries.append(Path(path) / "steamapps/common")
        except OSError:
            pass
    return libraries


def _heroic_paths() -> list[Path]:
    paths = []
    for config in HEROIC_CONFIGS:
        for name in ("gog_store/installed.json", "legendary_store/installed.json", "sideload_apps/library.json"):
            try:
                data = json.loads((config / name).read_text(errors="replace"))
            except (OSError, ValueError):
                continue
            items = data.get("installed", data.get("games", data)) if isinstance(data, dict) else data
            if isinstance(items, dict):
                items = list(items.values())
            for item in items if isinstance(items, list) else []:
                if isinstance(item, dict):
                    for k in ("install_path", "folder_name", "install"):
                        v = item.get(k)
                        if isinstance(v, str) and v:
                            paths.append(Path(v))
                        elif isinstance(v, dict) and isinstance(v.get("install_path"), str):
                            paths.append(Path(v["install_path"]))
    return paths


def find(game: Game, stop: Callable[[], bool] = lambda: False) -> list[Path]:
    """Every folder holding this game that the usual places have, without repeats. stop() ends it early."""
    found: list[Path] = []
    for root in BOTTLES_ROOTS:
        try:
            bottles = [Path(e.path) for e in os.scandir(root) if e.is_dir()]
        except OSError:
            continue
        for bottle in bottles:
            _walk(bottle / "drive_c", game, 5, found, stop)
    for path in _heroic_paths():
        _walk(path, game, 1, found, stop)
    for library in _steam_libraries():
        _walk(library, game, 2, found, stop)
    for root in OTHER_ROOTS:
        _walk(root, game, 4, found, stop)
    unique: list[Path] = []
    for p in found:
        try:
            r = p.resolve()
        except OSError:
            r = p
        if r not in unique:
            unique.append(r)
    return unique
