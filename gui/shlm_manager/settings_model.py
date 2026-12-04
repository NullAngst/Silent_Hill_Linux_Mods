"""Turns a mod's default ini into the settings form's fields.

Each key in the default ini becomes a field. Its kind comes from the game's
schema file when the schema names it; otherwise it is worked out from the
line: "a to b" in the comment makes a number box, a value of 0 or 1 a
checkbox, a key in [Keys] a key picker, anything else a text box. So an
option added to an ini shows up in SHLM-Manager without a change here, and
the schema only has to cover the options that need a list of choices.
"""

from __future__ import annotations

import json
import re
from dataclasses import dataclass, field
from pathlib import Path

from shlm_manager.ini_file import IniFile

_RANGE = re.compile(r"(-?\d+(?:\.\d+)?)\s+to\s+(-?\d+(?:\.\d+)?)")

KEY_NAMES = (
    [f"F{i}" for i in range(1, 25)]
    + [chr(c) for c in range(ord("A"), ord("Z") + 1)]
    + [str(i) for i in range(10)]
    + ["Insert", "Delete", "Home", "End", "PageUp", "PageDown"]
    + [f"Numpad{i}" for i in range(10)]
    + ["Mouse4", "Mouse5"]
)


@dataclass
class Field:
    section: str
    key: str
    kind: str                   # bool, int, float, choice, key, text
    default: str
    help: str = ""
    label: str = ""
    choices: list[tuple[str, str]] = field(default_factory=list)    # value, shown text
    editable: bool = False      # a choice list that also takes typed values
    minimum: float = 0.0
    maximum: float = 0.0
    decimals: int = 0

    @property
    def name(self) -> str:
        return f"{self.section}.{self.key}"

    def normalise(self, value: str) -> str:
        """The value the way the form shows it, for comparing with the default."""
        value = value.strip()
        if self.kind == "bool":
            return "1" if value not in ("", "0") else "0"
        if self.kind in ("int", "float"):
            try:
                number = float(value)
            except ValueError:
                return value
            return str(int(round(number))) if self.kind == "int" else f"{number:.{self.decimals}f}"
        if self.kind in ("choice", "key"):
            # the plugins ignore case in names like BottomLeft or Small
            for choice, _ in self.choices:
                if choice.lower() == value.lower():
                    return choice
        return value


def humanise(key: str) -> str:
    """MouseSensitivity to "Mouse sensitivity"; runs of capitals (FOV, HUD) stay together."""
    words = re.findall(r"[A-Z]+(?![a-z])|[A-Z]?[a-z]+|\d+", key)
    if not words:
        return key
    out = [words[0] if words[0].isupper() and len(words[0]) > 1 else words[0].capitalize()]
    for w in words[1:]:
        out.append(w if w.isupper() and len(w) > 1 else w.lower())
    return " ".join(out)


def _decimals(text: str) -> int:
    return len(text.split(".", 1)[1]) if "." in text else 0


def infer(section: str, key: str, value: str, comment: str) -> Field:
    f = Field(section, key, "text", value, help=comment)
    if section.lower() == "keys":
        f.kind = "key"
        f.choices = [(k, k) for k in KEY_NAMES]
        f.editable = True
        return f
    m = _RANGE.search(comment)
    if m and re.fullmatch(r"-?\d+(\.\d+)?", value or "0"):
        low, high = m.group(1), m.group(2)
        f.minimum, f.maximum = float(low), float(high)
        # "0 = the game's own" sits outside a range like 30 to 110
        if value:
            f.minimum = min(f.minimum, float(value))
            f.maximum = max(f.maximum, float(value))
        if "." in value or "." in low or "." in high:
            f.kind = "float"
            f.decimals = max(1, _decimals(value), _decimals(low), _decimals(high))
        else:
            f.kind = "int"
        return f
    if value in ("0", "1"):
        f.kind = "bool"
    return f


def build_fields(default_ini: IniFile, schema_path: Path | None) -> list[Field]:
    schema: dict = {}
    if schema_path and schema_path.is_file():
        schema = json.loads(schema_path.read_text(encoding="utf-8"))
    fields = []
    for e in default_ini.entries:
        f = infer(e.section, e.key, e.value, e.comment)
        override = schema.get(f"{e.section}.{e.key}")
        if override:
            f.kind = override.get("type", f.kind)
            f.label = override.get("label", "")
            f.help = override.get("help", f.help)
            if "choices" in override:
                f.choices = [(str(v), str(t)) for v, t in override["choices"]]
            f.editable = override.get("editable", f.editable)
            if "min" in override:
                f.minimum = float(override["min"])
            if "max" in override:
                f.maximum = float(override["max"])
            if "decimals" in override:
                f.decimals = int(override["decimals"])
            if f.kind == "float" and f.decimals == 0:
                f.decimals = max(1, _decimals(e.value))
        if not f.label:
            f.label = humanise(e.key)
        fields.append(f)
    return fields
