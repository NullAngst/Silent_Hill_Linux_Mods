"""The two looks: Fog (dark) and Mist (light).

Flat on purpose. The mood comes from the palette (wet concrete greys, fog
paper, one rust red taken from the banners' "LINUX FRIENDLY") and Anton, the
banners' typeface, on headings and tabs.
"""

from __future__ import annotations

from PyQt6.QtGui import QColor, QFontDatabase, QPalette
from PyQt6.QtWidgets import QApplication

from shlm_manager.games import resource

THEMES = {
    "Fog": {
        "bg": "#121110", "surface": "#1a1918", "raised": "#23211f", "border": "#36322e", "hover": "#2c2926",
        "text": "#d9d5cd", "muted": "#8f8980", "accent": "#a82c1e", "accent_hover": "#c13626", "on_accent": "#f4efe6",
        "input": "#0e0d0c", "selection": "#5a1f17", "good": "#8fa37a", "bad": "#d0644f", "dark": True,
    },
    "Mist": {
        "bg": "#e6e3dc", "surface": "#efede8", "raised": "#f8f6f2", "border": "#c6c0b5", "hover": "#dcd8cf",
        "text": "#2a2723", "muted": "#6b665e", "accent": "#8f2418", "accent_hover": "#a82c1e", "on_accent": "#f8f4ec",
        "input": "#fbfaf7", "selection": "#e3b9ae", "good": "#4f6b3a", "bad": "#9c2a1a", "dark": False,
    },
}

HEADING_FAMILY = "Anton"


def load_fonts() -> str:
    """Anton for headings; falls back to the desktop's font if it will not load."""
    global HEADING_FAMILY
    font_id = QFontDatabase.addApplicationFont(str(resource("gui/fonts/Anton-Regular.ttf")))
    families = QFontDatabase.applicationFontFamilies(font_id) if font_id >= 0 else []
    HEADING_FAMILY = families[0] if families else QApplication.font().family()
    return HEADING_FAMILY


def stylesheet(name: str) -> str:
    c = THEMES[name]
    h = HEADING_FAMILY
    return f"""
QWidget {{ background: {c['bg']}; color: {c['text']}; selection-background-color: {c['selection']}; selection-color: {c['text']}; }}
QMainWindow, QDialog {{ background: {c['bg']}; }}
QLabel, QCheckBox, QRadioButton, QWidget#cell, QWidget#page {{ background: transparent; }}
QToolTip {{ background: {c['raised']}; color: {c['text']}; border: 1px solid {c['border']}; padding: 4px; }}

QLabel#appTitle {{ font-family: "{h}"; font-size: 22px; letter-spacing: 2px; color: {c['text']}; }}
QLabel#appTitle[accent="true"] {{ color: {c['accent']}; }}
QLabel#heading {{ font-family: "{h}"; font-size: 17px; letter-spacing: 1px; color: {c['text']}; }}
QLabel#muted, QLabel[role="help"] {{ color: {c['muted']}; }}
QLabel[role="help"] {{ font-size: 11px; }}
QLabel[status="good"] {{ color: {c['good']}; }}
QLabel[status="warn"] {{ color: {c['accent_hover']}; }}
QLabel[status="bad"] {{ color: {c['bad']}; }}
QLabel#banner {{ background: transparent; }}

QTabWidget::pane {{ border: 1px solid {c['border']}; border-top: 2px solid {c['accent']}; background: {c['surface']}; top: -1px; }}
QTabBar::tab {{ font-family: "{h}"; font-size: 15px; letter-spacing: 1px; background: {c['bg']}; color: {c['muted']};
    padding: 8px 22px; border: 1px solid {c['border']}; border-bottom: none; margin-right: 2px; }}
QTabBar::tab:selected {{ background: {c['accent']}; color: {c['on_accent']}; border-color: {c['accent']}; }}
QTabBar::tab:hover:!selected {{ background: {c['hover']}; color: {c['text']}; }}

QGroupBox {{ background: {c['surface']}; border: 1px solid {c['border']}; margin-top: 18px; padding: 12px 10px 8px 10px; }}
QGroupBox::title {{ subcontrol-origin: margin; left: 10px; padding: 0 6px; font-family: "{h}"; font-size: 14px;
    letter-spacing: 1px; color: {c['accent']}; background: {c['surface']}; }}
QFrame#card {{ background: {c['surface']}; border: 1px solid {c['border']}; }}

QPushButton {{ background: {c['raised']}; color: {c['text']}; border: 1px solid {c['border']}; padding: 6px 14px; }}
QPushButton:hover {{ background: {c['hover']}; border-color: {c['muted']}; }}
QPushButton:pressed {{ background: {c['border']}; }}
QPushButton:disabled {{ color: {c['muted']}; background: {c['surface']}; border-color: {c['border']}; }}
QPushButton[primary="true"] {{ background: {c['accent']}; color: {c['on_accent']}; border-color: {c['accent']}; }}
QPushButton[primary="true"]:hover {{ background: {c['accent_hover']}; border-color: {c['accent_hover']}; }}
QPushButton[primary="true"]:disabled {{ background: {c['border']}; color: {c['muted']}; border-color: {c['border']}; }}
QPushButton[flat="true"] {{ background: transparent; border: none; color: {c['muted']}; padding: 4px 8px; }}
QPushButton[flat="true"]:hover {{ color: {c['text']}; }}

QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QPlainTextEdit, QListWidget {{
    background: {c['input']}; color: {c['text']}; border: 1px solid {c['border']}; padding: 4px 6px; }}
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QListWidget:focus {{ border-color: {c['accent']}; }}
QComboBox QAbstractItemView {{ background: {c['raised']}; border: 1px solid {c['border']}; selection-background-color: {c['accent']};
    selection-color: {c['on_accent']}; }}
QListWidget::item {{ padding: 5px; }}
QListWidget::item:selected {{ background: {c['accent']}; color: {c['on_accent']}; }}
QPlainTextEdit#log {{ font-family: monospace; font-size: 12px; }}

QCheckBox::indicator, QRadioButton::indicator {{ width: 14px; height: 14px; border: 1px solid {c['muted']}; background: {c['input']}; }}
QRadioButton::indicator {{ border-radius: 7px; }}
QCheckBox::indicator:checked, QRadioButton::indicator:checked {{ background: {c['accent']}; border-color: {c['accent']}; }}

QScrollArea {{ border: none; background: transparent; }}
QScrollArea > QWidget > QWidget {{ background: transparent; }}
QScrollBar:vertical {{ background: {c['bg']}; width: 10px; margin: 0; }}
QScrollBar::handle:vertical {{ background: {c['border']}; min-height: 30px; }}
QScrollBar::handle:vertical:hover {{ background: {c['muted']}; }}
QScrollBar::add-line, QScrollBar::sub-line {{ height: 0; width: 0; }}
QScrollBar:horizontal {{ background: {c['bg']}; height: 10px; }}
QScrollBar::handle:horizontal {{ background: {c['border']}; min-width: 30px; }}
QSplitter::handle {{ background: {c['border']}; }}
"""


def apply(app: QApplication, name: str) -> None:
    c = THEMES[name]
    palette = QPalette()
    for role, key in (
        (QPalette.ColorRole.Window, "bg"), (QPalette.ColorRole.Base, "input"), (QPalette.ColorRole.AlternateBase, "surface"),
        (QPalette.ColorRole.Text, "text"), (QPalette.ColorRole.WindowText, "text"), (QPalette.ColorRole.Button, "raised"),
        (QPalette.ColorRole.ButtonText, "text"), (QPalette.ColorRole.Highlight, "accent"), (QPalette.ColorRole.HighlightedText, "on_accent"),
        (QPalette.ColorRole.ToolTipBase, "raised"), (QPalette.ColorRole.ToolTipText, "text"), (QPalette.ColorRole.PlaceholderText, "muted"),
        (QPalette.ColorRole.Link, "accent"),
    ):
        palette.setColor(role, QColor(c[key]))
    app.setPalette(palette)
    app.setStyleSheet(stylesheet(name))
