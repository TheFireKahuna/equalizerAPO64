#pragma once
#include <QString>

namespace mixer
{
// Dark, FL-Studio-like look. LED green = #9be31a
inline QString themeStyleSheet()
{
	return QStringLiteral(R"(
QWidget { background: #2f353a; color: #cfd6db; font-size: 12px; }
QMainWindow, #stripArea, #stripHost { background: #23282c; }
QStatusBar { background: #1c2024; color: #8d979e; }
QLabel#title { font-weight: bold; color: #e6ebef; }
QLabel#hint { color: #7f8a91; }

QFrame#strip { background: #3a4147; border: 1px solid #1f2428; border-radius: 3px; }
QFrame#strip[selected="true"] { background: #454d54; border: 1px solid #9be31a; }
QFrame#strip[bypassed="true"] QLabel, QFrame#strip[bypassed="true"] QSlider { color: #6c767d; }
QLabel#stripNumber { background: #50585f; color: #e6ebef; border-radius: 2px; font-weight: bold; padding: 2px; }
QFrame#strip[selected="true"] QLabel#stripNumber { background: #9be31a; color: #1b2108; }
QLabel#kindIn  { background: #d98a1f; color: #1d1405; border-radius: 2px; font-size: 10px; font-weight: bold; padding: 0 4px; }
QLabel#kindOut { background: #3d9bd9; color: #07141d; border-radius: 2px; font-size: 10px; font-weight: bold; padding: 0 4px; }
QLineEdit#stripName { background: transparent; border: none; color: #e6ebef; selection-background-color: #9be31a; selection-color: #000; }
QLineEdit#stripName:focus { background: #23282c; border: 1px solid #9be31a; }
QLabel#virtualName { color: #8d979e; font-size: 10px; }

QCheckBox#led { spacing: 0; }
QCheckBox#led::indicator { width: 14px; height: 14px; border-radius: 8px; border: 2px solid #1c2024; background: #2a3035; }
QCheckBox#led::indicator:checked { background: #9be31a; border: 2px solid #5d8a0e; }

QComboBox { background: #262b30; border: 1px solid #1c2024; border-radius: 2px; padding: 2px 6px; }
QComboBox:hover { border: 1px solid #5d6870; }
QComboBox QAbstractItemView { background: #262b30; selection-background-color: #9be31a; selection-color: #000; outline: 0; }
QLineEdit { background: #262b30; border: 1px solid #1c2024; border-radius: 2px; padding: 2px 4px; selection-background-color: #9be31a; selection-color: #000; }
QLineEdit:focus { border: 1px solid #9be31a; }
QLineEdit:disabled, QComboBox:disabled { color: #5b656c; }

QToolButton, QPushButton { background: #4a525a; border: 1px solid #1c2024; border-radius: 2px; padding: 2px 6px; }
QToolButton { min-height: 18px; }
QToolButton:hover, QPushButton:hover { background: #59626b; }
QToolButton:checked { background: #d9453a; color: white; }
QToolButton#addStrip { font-size: 18px; font-weight: bold; min-width: 28px; }

QSlider::groove:vertical { width: 4px; background: #181c1f; border-radius: 2px; margin: 0 8px; }
QSlider::handle:vertical { background: #c9d0d5; border: 1px solid #1c2024; height: 18px; width: 22px; margin: 0 -10px; border-radius: 2px; }
QSlider::sub-page:vertical { background: #9be31a; border-radius: 2px; }

#rightPanel { background: #2c3237; border-left: 2px solid #1c2024; }
QFrame#slot { background: #394045; border: 1px solid #262b30; border-radius: 2px; }
QFrame#slot[empty="true"] { background: #343b40; }
QLabel#slotIndex { color: #7f8a91; font-style: italic; }
QPlainTextEdit { background: #1c2024; color: #aeb8bf; border: 1px solid #111; font-family: Consolas, monospace; }
QScrollArea { border: none; }
QScrollBar:horizontal { background: #23282c; height: 12px; }
QScrollBar::handle:horizontal { background: #4a525a; border-radius: 5px; min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
)");
}
}
