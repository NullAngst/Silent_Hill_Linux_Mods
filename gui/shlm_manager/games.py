"""What SHLM-Manager knows about each game: its scripts, files and folders.

Everything here mirrors what the scripts and plugins already do; if a file
name changes there, it changes here too (maintenance.md lists them).
"""

from __future__ import annotations

import os
import sys
from dataclasses import dataclass, field
from pathlib import Path

REPO = "NullAngst/Silent_Hill_Linux_Mods"
REPO_URL = f"https://github.com/{REPO}"


def resource(rel: str) -> Path:
    """A file from the repository: bundled into the AppImage, or the checkout when run from source."""
    if getattr(sys, "frozen", False):
        return Path(getattr(sys, "_MEIPASS")) / "repo" / rel
    return Path(__file__).resolve().parents[2] / rel


@dataclass(frozen=True)
class Game:
    key: str                    # sh2, sh3, sh4
    title: str
    short: str                  # tab label
    exe_names: tuple[str, ...]  # any of these marks the game folder (case ignored)
    needs_data_folder: bool
    setup_script: str           # repository paths
    update_script: str
    banner: str
    default_ini: str
    schema: str
    ini_path: str               # inside the game folder
    manifest: str
    plugin_name: str            # for messages
    logs: tuple[str, ...]       # inside the game folder; globs allowed
    crash_glob: str
    renderers: tuple[str, ...]  # for a new bottle, the script's default first
    bottle_name: str
    photos: str | None = None
    saves_folder: str | None = None     # inside the game folder, case ignored; "a/b" for a folder inside another
    backups_folder: str | None = None   # inside the saves folder
    minimap_file: str | None = None
    in_place_hint: str = ""
    notes: tuple[str, ...] = field(default_factory=tuple)

    def find_exe(self, folder: Path) -> Path | None:
        """The game's exe in this folder, whatever its case."""
        try:
            names = {p.name.lower(): p for p in folder.iterdir() if p.is_file()}
        except OSError:
            return None
        for exe in self.exe_names:
            if exe.lower() in names:
                return names[exe.lower()]
        return None

    def is_game_folder(self, folder: Path) -> bool:
        if not folder.is_dir() or not self.find_exe(folder):
            return False
        if self.needs_data_folder:
            return any(p.name.lower() == "data" and p.is_dir() for p in folder.iterdir())
        return True

    def saves_dir(self, game: Path) -> Path | None:
        if not self.saves_folder:
            return None
        here = game
        for part in self.saves_folder.split("/"):
            found = None
            try:
                for p in here.iterdir():
                    if p.is_dir() and p.name.lower() == part.lower():
                        found = p
                        break
            except OSError:
                pass
            here = found or here / part
        return here

    def backups_dir(self, game: Path) -> Path | None:
        saves = self.saves_dir(game)
        return saves / self.backups_folder if saves and self.backups_folder else None


GAMES: tuple[Game, ...] = (
    Game(
        key="sh2",
        title="Silent Hill 2: Enhanced Edition",
        short="Silent Hill 2",
        exe_names=("sh2pc.exe",),
        needs_data_folder=False,
        setup_script="Silent_Hill_2_EE/sh2_linux.sh",
        update_script="Silent_Hill_2_EE/sh2_update.sh",
        banner="Silent_Hill_2_EE/art/banner.png",
        default_ini="Silent_Hill_2_EE/sh2_ots.ini",
        schema="gui/shlm_manager/schema/sh2.json",
        ini_path="sh2_ots.ini",
        manifest="_sh2_linux_manifest.txt",
        plugin_name="the SH2EE OTS camera",
        logs=("sh2_ots.log", "sh2_ots.previous.log"),
        crash_glob="",
        renderers=("wined3d", "dxvk"),
        bottle_name="Silent Hill 2 Enhanced Edition",
        photos="sh2_ots_photos",
        saves_folder="data/save",
        backups_folder="sh2_ots_backup",
        minimap_file="sh2_ots_minimap.dat",
        in_place_hint="Steam (Proton) or any other prefix that already runs the game",
        notes=(
            "Installing runs SH2EE's own setup tool the first time: pick the parts you want in its window and let it finish.",
        ),
    ),
    Game(
        key="sh3",
        title="Silent Hill 3",
        short="Silent Hill 3",
        exe_names=("sh3.exe",),
        needs_data_folder=True,
        setup_script="Silent_Hill_3/sh3_linux.sh",
        update_script="Silent_Hill_3/sh3_update.sh",
        banner="Silent_Hill_3/art/banner.png",
        default_ini="Silent_Hill_3/sh3_linux.ini",
        schema="gui/shlm_manager/schema/sh3.json",
        ini_path="scripts/sh3_linux.ini",
        manifest="_sh3_linux_manifest.txt",
        plugin_name="sh3_linux",
        logs=("sh3_linux.log", "sh3_linux.previous.log", "sh3_loader.log"),
        crash_glob="sh3_linux_crash*.dmp",
        renderers=("dxvk", "wined3d"),
        bottle_name="Silent Hill 3",
        photos="sh3_linux_photos",
        saves_folder="savedata",
        backups_folder="sh3_linux_backup",
        minimap_file="sh3_linux_minimap.dat",
        in_place_hint="Steam (Proton) or any other prefix that already runs the game",
    ),
    Game(
        key="sh4",
        title="Silent Hill 4: The Room (GOG)",
        short="Silent Hill 4",
        exe_names=("SILENT HILL 4.exe",),
        needs_data_folder=True,
        setup_script="Silent_Hill_4/sh4_linux.sh",
        update_script="Silent_Hill_4/sh4_update.sh",
        banner="Silent_Hill_4/art/banner.png",
        default_ini="Silent_Hill_4/sh4_linux.ini",
        schema="gui/shlm_manager/schema/sh4.json",
        ini_path="scripts/sh4_linux.ini",
        manifest="_sh4_linux_manifest.txt",
        plugin_name="sh4_linux",
        logs=("sh4_linux.log", "sh4_linux.previous.log", "sh4_loader.log"),
        crash_glob="sh4_linux_crash*.dmp",
        renderers=("dxvk", "wined3d"),
        bottle_name="Silent Hill 4",
        photos="sh4_linux_photos",
        saves_folder="save",
        backups_folder="sh4_linux_backup",
        minimap_file="sh4_linux_minimap.dat",
        in_place_hint="Heroic, Steam (Proton) or any other prefix that already runs the game",
        notes=(
            "Installing in place prints a line to add to the game's environment in Heroic or its launch options in Steam; it shows in the log below.",
        ),
    ),
)


def bundled() -> list[str]:
    """Every repository file the app needs, for gui/build_appimage.sh to put in the AppImage."""
    files = ["gui/fonts/Anton-Regular.ttf", "gui/fonts/OFL.txt", "gui/shlm-manager.png"]
    for g in GAMES:
        files += [g.setup_script, g.update_script, g.banner, g.default_ini, g.schema]
    return files


def bottle_of(game: Path) -> tuple[Path, str] | None:
    """The Bottles drive_c this folder sits in, and the bottle's name; None outside a bottle."""
    for parent in [game, *game.parents]:
        if parent.name == "drive_c" and (parent.parent / "bottle.yml").is_file():
            name = parent.parent.name
            try:
                for line in (parent.parent / "bottle.yml").read_text(errors="replace").splitlines():
                    if line.startswith("Name:"):
                        name = line.split(":", 1)[1].strip().strip("'\"") or name
                        break
            except OSError:
                pass
            return parent, name
    return None


def clean_environment() -> dict[str, str]:
    """The environment for the scripts and xdg-open, without what the AppImage set for its own libraries."""
    env = dict(os.environ)
    for var in ("LD_LIBRARY_PATH", "LD_PRELOAD"):
        original = env.pop(f"{var}_ORIG", None)
        if original is not None:
            env[var] = original
        elif getattr(sys, "frozen", False):
            env.pop(var, None)
    for var in list(env):
        if var.startswith("PYTHON") or var in (
            "QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH", "QML2_IMPORT_PATH", "APPDIR", "APPIMAGE", "ARGV0", "OWD",
            "GDK_PIXBUF_MODULE_FILE", "SSL_CERT_FILE", "SSL_CERT_DIR",
        ):
            env.pop(var, None)
    return env
