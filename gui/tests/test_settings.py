"""Checks SHLM-Manager's ini handling and settings fields without a display.

    python3 gui/tests/test_settings.py

Plain asserts, no test framework. The build workflow runs it.
"""

import os
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "gui"))

from shlm_manager.ini_file import IniFile  # noqa: E402
from shlm_manager.settings_model import build_fields, humanise, infer  # noqa: E402

failures = 0


def check(ok, what):
    global failures
    print(("ok    " if ok else "FAIL  ") + what)
    if not ok:
        failures += 1


SAMPLE = """; a comment line
[Display]
WindowMode = 2          ; 0 full screen, 1 window, 2 borderless
Width = 0               ; screen size in pixels

[Keys]
Toggle = F2             ; camera on and off
Name=Plain
"""

ini = IniFile(SAMPLE)
check(ini.get("Display", "WindowMode") == "2", "value read up to the ;")
check(ini.get("display", "windowmode") == "2", "section and key names ignore case")
check(ini.find("Keys", "Toggle").comment == "camera on and off", "comment read")
check(ini.get("Keys", "Name") == "Plain", "a line with no spaces or comment")

ini.set("Display", "WindowMode", "1")
check(ini.lines[2] == "WindowMode = 1          ; 0 full screen, 1 window, 2 borderless", "comment keeps its column")
ini.set("Display", "Width", "1920")
check(ini.lines[3] == "Width = 1920            ; screen size in pixels", "a longer value eats into the gap")
ini.set("Display", "Width", "123456789012345678901")
check(ini.lines[3].endswith(" ; screen size in pixels") and "123456789012345678901 ;" in ini.lines[3], "a value longer than the gap keeps one space")
ini.set("Keys", "Name", "Other")
check(ini.lines[7] == "Name=Other", "spacing round = kept")
check(ini.lines[0] == "; a comment line" and ini.lines[4] == "", "other lines untouched")

ini.set("Display", "VSync", "1", template="VSync = 0               ; wait for the monitor")
check(ini.lines[4] == "VSync = 1               ; wait for the monitor" and ini.lines[5] == "", "a new key goes at the end of its section, with the default's comment")
ini.set("Minimap", "Size", "Large")
check(ini.lines[-2:] == ["[Minimap]", "Size = Large"], "a new section goes at the end")
try:
    ini.set("Display", "Width", "1; oops")
    check(False, "a ; in a value is refused")
except ValueError:
    check(True, "a ; in a value is refused")

crlf = IniFile("[A]\r\nB = 1 ; x\r\n")
crlf.set("A", "B", "0")
check(crlf.text() == "[A]\r\nB = 0 ; x\r\n", "Windows line endings kept")

with tempfile.TemporaryDirectory() as d:
    # Through a real file: Windows line endings, and a comment an old editor saved in its own encoding
    path = Path(d) / "windows.ini"
    path.write_bytes(b"[A]\r\nB = 1 ; caf\xe9\r\nC = 2\r\n")
    ini_bytes = IniFile.load(path)
    ini_bytes.set("A", "B", "0")
    ini_bytes.save(path)
    check(path.read_bytes() == b"[A]\r\nB = 0 ; caf\xe9\r\nC = 2\r\n", "loaded and saved: only the value changes, byte for byte")

with tempfile.TemporaryDirectory() as d:
    path = Path(d) / "x.ini"
    ini.save(path)
    check(IniFile.load(path).get("Minimap", "Size") == "Large" and not list(Path(d).glob("*.shlm_tmp")), "saved, no temporary file left")

# Fields from the line itself
check(infer("Camera", "Distance", "3.2", "metres behind, 0.3 to 6").kind == "float", "a range with decimals: a number box with decimals")
f = infer("Camera", "FieldOfView", "0", "degrees, 30 to 110. 0 = the game's own")
check(f.kind == "int" and f.minimum == 0 and f.maximum == 110, "a default outside the range widens it")
check(infer("Log", "Enabled", "1", "write a log").kind == "bool", "0 or 1: a checkbox")
check(infer("Keys", "Toggle", "F2", "").kind == "key", "[Keys]: a key picker")
check(infer("Rooms", "Exclude", "", "room IDs").kind == "text", "anything else: text")
check(humanise("MouseSensitivity") == "Mouse sensitivity" and humanise("FOVFactor") == "FOV factor", "labels from key names")

# Every shipped ini and schema builds, and every schema entry names a real key
import json  # noqa: E402

for ini_rel, schema_rel in (("Silent_Hill_2_EE/sh2_ots.ini", "sh2"), ("Silent_Hill_3/sh3_linux.ini", "sh3"),
                            ("Silent_Hill_4/sh4_linux.ini", "sh4")):
    default = IniFile.load(ROOT / ini_rel)
    schema_path = ROOT / "gui/shlm_manager/schema" / f"{schema_rel}.json"
    fields = build_fields(default, schema_path)
    names = {f.name for f in fields}
    unknown = [k for k in json.loads(schema_path.read_text()) if k not in names]
    check(not unknown, f"{schema_rel}.json names only keys {ini_rel} has" + (f" (not: {', '.join(unknown)})" if unknown else ""))
    bad = [f.name for f in fields if f.kind == "choice" and f.normalise(f.default) not in [c for c, _ in f.choices] and not f.editable]
    check(not bad, f"{ini_rel}: every default is one of its choices" + (f" (not: {', '.join(bad)})" if bad else ""))
    out_of_range = [f.name for f in fields if f.kind in ("int", "float") and not (f.minimum <= float(f.default) <= f.maximum)]
    check(not out_of_range, f"{ini_rel}: every default is inside its range" + (f" (not: {', '.join(out_of_range)})" if out_of_range else ""))

# The form offers nothing the plugins would change: every number and choice is
# inside the range the plugin's config.cpp gives that key
import re  # noqa: E402

_READ = re.compile(r'ini\.(?:number|integer)\(L"(\w+)", L"(\w+)", [\w.]+, (-?[\d.]+)f?, (-?[\d.]+)f?\)')
for config_rel, ini_rel, schema_rel in (("Silent_Hill_2_EE/src/config.cpp", "Silent_Hill_2_EE/sh2_ots.ini", "sh2"),
                                        ("Silent_Hill_3/src/config.cpp", "Silent_Hill_3/sh3_linux.ini", "sh3"),
                                        ("Silent_Hill_4/src/config.cpp", "Silent_Hill_4/sh4_linux.ini", "sh4")):
    ranges = {f"{s}.{k}": (float(low), float(high)) for s, k, low, high in _READ.findall((ROOT / config_rel).read_text())}
    check(len(ranges) > 10, f"{config_rel}: ranges found")
    outside = []
    for f in build_fields(IniFile.load(ROOT / ini_rel), ROOT / "gui/shlm_manager/schema" / f"{schema_rel}.json"):
        if f.name not in ranges:
            continue
        low, high = ranges[f.name]
        offered = [f.minimum, f.maximum] if f.kind in ("int", "float") else [float(c) for c, _ in f.choices]
        if any(v < low or v > high for v in offered):
            outside.append(f"{f.name} (the plugin takes {low:g} to {high:g})")
    check(not outside, f"{schema_rel}: the form offers only what the plugin takes" + (f" (not: {', '.join(outside)})" if outside else ""))

size = next(f for f in build_fields(IniFile.load(ROOT / "Silent_Hill_3/sh3_linux.ini"), ROOT / "gui/shlm_manager/schema/sh3.json")
            if f.name == "Minimap.Size")
check(size.normalise("small") == "Small", "choices ignore case, as the plugin does")

# Download logs: the zip's name, and nested save folders found whatever their case
import tempfile  # noqa: E402
import zipfile  # noqa: E402

from shlm_manager import report  # noqa: E402
from shlm_manager.games import GAMES  # noqa: E402

sh2, sh3 = GAMES[0], GAMES[1]
check(report.file_name(sh3, "v1.4.0", 1764850000) == "sh3-v1.4.0-1764850000.zip", "logs zip named game-version-unixtime")
check(report.file_name(sh2, None, 5) == "sh2-unknown-5.zip", "no recorded version: unknown")
with tempfile.TemporaryDirectory() as d:
    game = Path(d)
    (game / "Data" / "SAVE").mkdir(parents=True)
    check(sh2.saves_dir(game) == game / "Data" / "SAVE" and sh2.backups_dir(game) == game / "Data" / "SAVE" / "sh2_ots_backup",
          "data/save found whatever the case of each folder")
    (game / "sh2_ots.log").write_text("log\n")
    (game / "sh2_ots.ini").write_text("[Log]\nDebug = 1\n")
    out = game / "out"
    zipped = report.make(sh2, game, "v1.5.0", out)
    names = zipfile.ZipFile(zipped).namelist()
    check(zipped.name.startswith("sh2-v1.5.0-") and {"sh2_ots.log", "sh2_ots.ini", "summary.txt"} <= set(names),
          "the zip holds the log, the settings and a summary")

    old_file = game / "sh2_ots.log"
    os.utime(old_file, (0, 0))      # a date zip files cannot hold, as copies from some discs have
    check(report.make(sh2, game, "v1.5.0", game / "out2").is_file(), "a file dated 1970 does not stop the zip")

print("all passed" if not failures else f"{failures} FAILED")
sys.exit(1 if failures else 0)
