"""The mods' ini files, read and written the way the plugins read them.

A value is everything after "=" up to the first ";", trimmed (common/ini.cpp
does the same). Writing changes only the value: the key, the spacing, the
comment and every other line stay as they were, and the comment keeps its
column where the new value leaves room for it. A key the file does not have
yet goes at the end of its section (the section is added if missing), with
the comment from the default file.
"""

from __future__ import annotations

import re
from dataclasses import dataclass
from pathlib import Path

_SECTION = re.compile(r"^\s*\[([^\]]+)\]\s*(;.*)?$")
_KEY = re.compile(r"^(?P<indent>\s*)(?P<key>[^=;\[\s][^=]*?)(?P<eq>\s*=\s*)(?P<rest>.*)$")


@dataclass
class Entry:
    section: str
    key: str
    value: str
    comment: str    # without the leading ";"
    line: int       # index into lines


def _split_rest(rest: str) -> tuple[str, str, str]:
    """value, the spaces after it, and the comment including its ";" (or "")."""
    cut = rest.find(";")
    if cut < 0:
        return rest.strip(), "", ""
    before = rest[:cut]
    value = before.strip()
    spaces = before[len(before.rstrip()):]
    return value, spaces, rest[cut:]


class IniFile:
    def __init__(self, text: str = ""):
        # Not splitlines(): it also breaks on characters like U+2028, which are not line ends in an ini
        self.lines: list[str] = re.split(r"\r\n|\n|\r", text)
        if not self.lines[-1]:
            self.lines.pop()
        self.newline_at_end = text.endswith("\n") or not text
        self.eol = "\r\n" if "\r\n" in text else "\n"
        self.entries: list[Entry] = []
        self._parse()

    @classmethod
    def load(cls, path: Path) -> "IniFile":
        # Bytes, since read_text() turns \r\n into \n; and whatever is not UTF-8
        # (an old editor's accented comment) goes back out as it came in
        return cls(path.read_bytes().decode("utf-8", errors="surrogateescape"))

    def _parse(self) -> None:
        self.entries.clear()
        section = ""
        for i, line in enumerate(self.lines):
            m = _SECTION.match(line)
            if m:
                section = m.group(1).strip()
                continue
            if line.lstrip().startswith(";") or not line.strip():
                continue
            m = _KEY.match(line)
            if not m:
                continue
            value, _, comment = _split_rest(m.group("rest"))
            self.entries.append(Entry(section, m.group("key").strip(), value, comment[1:].strip() if comment else "", i))

    def sections(self) -> list[str]:
        seen: list[str] = []
        for e in self.entries:
            if e.section not in seen:
                seen.append(e.section)
        return seen

    def find(self, section: str, key: str) -> Entry | None:
        for e in self.entries:
            if e.section.lower() == section.lower() and e.key.lower() == key.lower():
                return e
        return None

    def get(self, section: str, key: str, default: str | None = None) -> str | None:
        e = self.find(section, key)
        return e.value if e else default

    def set(self, section: str, key: str, value: str, template: str | None = None) -> None:
        """Change a value in place, or add the key (template: the default file's line for it)."""
        value = value.strip()
        if ";" in value or "\n" in value:
            raise ValueError(f"{section}.{key}: a value cannot hold ; or a line break")
        e = self.find(section, key)
        if e:
            m = _KEY.match(self.lines[e.line])
            assert m
            old_value, spaces, comment = _split_rest(m.group("rest"))
            if old_value == value:
                return
            head = m.group("indent") + m.group("key") + m.group("eq")
            if comment:
                column = len(head) + len(old_value) + len(spaces)
                gap = max(1, column - len(head) - len(value))
                self.lines[e.line] = head + value + " " * gap + comment
            else:
                self.lines[e.line] = head + value
            self._parse()
            return
        # A new key: copy the default file's line, with this value
        new_line = f"{key} = {value}"
        if template:
            m = _KEY.match(template)
            if m:
                _, spaces, comment = _split_rest(m.group("rest"))
                head = m.group("indent") + m.group("key") + m.group("eq")
                old_value = _split_rest(m.group("rest"))[0]
                if comment:
                    column = len(head) + len(old_value) + len(spaces)
                    new_line = head + value + " " * max(1, column - len(head) - len(value)) + comment
                else:
                    new_line = head + value
        insert_at = None
        current = ""
        last_in_section = None
        for i, line in enumerate(self.lines):
            m = _SECTION.match(line)
            if m:
                if current.lower() == section.lower() and last_in_section is not None:
                    insert_at = last_in_section + 1
                    break
                current = m.group(1).strip()
                if current.lower() == section.lower():
                    last_in_section = i
                continue
            if current.lower() == section.lower() and line.strip():
                last_in_section = i
        if insert_at is None and last_in_section is not None:
            insert_at = last_in_section + 1
        if insert_at is None:
            if self.lines and self.lines[-1].strip():
                self.lines.append("")
            self.lines.append(f"[{section}]")
            insert_at = len(self.lines)
        self.lines.insert(insert_at, new_line)
        self._parse()

    def text(self) -> str:
        out = self.eol.join(self.lines)
        return out + self.eol if self.newline_at_end and out else out

    def save(self, path: Path) -> None:
        """Written to a temporary file first, so a crash never leaves half a file."""
        temp = path.with_name(path.name + ".shlm_tmp")
        temp.write_bytes(self.text().encode("utf-8", errors="surrogateescape"))
        temp.replace(path)

    def line_of(self, section: str, key: str) -> str | None:
        e = self.find(section, key)
        return self.lines[e.line] if e else None
