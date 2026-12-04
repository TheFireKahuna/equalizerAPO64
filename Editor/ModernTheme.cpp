/*
    This file is part of Equalizer APO, a system-wide equalizer.
    Copyright (C) 2017  Jonas Thedering

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#include <QApplication>
#include <QPalette>
#include <QStyleHints>
#include <QGuiApplication>
#include "Editor/helpers/GUIHelper.h"
#include "ModernTheme.h"

static ModernColors currentColors;

static ModernColors makeColors(bool dark)
{
	ModernColors c;
	c.dark = dark;
	if (dark)
	{
		c.window = QColor(0x16, 0x18, 0x1d);
		c.surface = QColor(0x1e, 0x21, 0x28);
		c.surfaceAlt = QColor(0x27, 0x2b, 0x34);
		c.border = QColor(0x34, 0x39, 0x45);
		c.text = QColor(0xe7, 0xe9, 0xef);
		c.textMuted = QColor(0x8d, 0x95, 0xa6);
		c.accent = QColor(0x5b, 0x8d, 0xef);
		c.accentText = QColor(0xff, 0xff, 0xff);
		c.ok = QColor(0x3d, 0xd6, 0x8c);
		c.warn = QColor(0xf2, 0xb7, 0x3f);
		c.danger = QColor(0xf0, 0x5d, 0x5e);
	}
	else
	{
		c.window = QColor(0xf3, 0xf4, 0xf8);
		c.surface = QColor(0xff, 0xff, 0xff);
		c.surfaceAlt = QColor(0xec, 0xee, 0xf4);
		c.border = QColor(0xd6, 0xda, 0xe3);
		c.text = QColor(0x1b, 0x1e, 0x26);
		c.textMuted = QColor(0x63, 0x6a, 0x7a);
		c.accent = QColor(0x3b, 0x6e, 0xf0);
		c.accentText = QColor(0xff, 0xff, 0xff);
		c.ok = QColor(0x1f, 0xa8, 0x66);
		c.warn = QColor(0xd9, 0x8e, 0x04);
		c.danger = QColor(0xd9, 0x3c, 0x3d);
	}
	return c;
}

const ModernColors& ModernTheme::colors()
{
	return currentColors;
}

void ModernTheme::apply(QApplication& application)
{
	bool dark = GUIHelper::isDarkMode();
	ModernColors c = makeColors(dark);
	currentColors = c;

	QPalette p;
	p.setColor(QPalette::Window, c.window);
	p.setColor(QPalette::WindowText, c.text);
	p.setColor(QPalette::Base, c.surface);
	p.setColor(QPalette::AlternateBase, c.surfaceAlt);
	p.setColor(QPalette::Text, c.text);
	p.setColor(QPalette::Button, c.surfaceAlt);
	p.setColor(QPalette::ButtonText, c.text);
	p.setColor(QPalette::BrightText, c.danger);
	p.setColor(QPalette::Highlight, c.accent);
	p.setColor(QPalette::HighlightedText, c.accentText);
	p.setColor(QPalette::ToolTipBase, c.surfaceAlt);
	p.setColor(QPalette::ToolTipText, c.text);
	p.setColor(QPalette::PlaceholderText, c.textMuted);
	p.setColor(QPalette::Link, c.accent);
	p.setColor(QPalette::Disabled, QPalette::Text, c.textMuted);
	p.setColor(QPalette::Disabled, QPalette::ButtonText, c.textMuted);
	p.setColor(QPalette::Disabled, QPalette::WindowText, c.textMuted);
	application.setPalette(p);

	application.setStyleSheet(styleSheet(c));
}

QString ModernTheme::styleSheet(const ModernColors& c)
{
	// All pixel values go through GUIHelper::scale because the editor does its own DPI scaling.
	auto px = [](double v) { return QString::number(GUIHelper::scale(v)) + "px"; };
	auto col = [](const QColor& q) { return q.name(QColor::HexRgb); };
	QColor hover = c.dark ? c.surfaceAlt.lighter(120) : c.surfaceAlt.darker(104);
	QColor pressed = c.dark ? c.surfaceAlt.lighter(145) : c.surfaceAlt.darker(112);

	QString s;
	s += QString(
		"QMainWindow, QDialog { background: %1; }"
		"QToolTip { background: %2; color: %3; border: 1px solid %4; padding: %5; border-radius: %6; }"
		"QMenuBar { background: %1; color: %3; }"
		"QMenuBar::item { padding: %7 %8; border-radius: %6; background: transparent; }"
		"QMenuBar::item:selected { background: %9; }"
		"QMenu { background: %2; color: %3; border: 1px solid %4; border-radius: %10; padding: %5; }"
		"QMenu::item { padding: %7 %11 %7 %8; border-radius: %6; }"
		"QMenu::item:selected { background: %12; color: %13; }"
		"QMenu::separator { height: 1px; background: %4; margin: %5 %7; }"
		"QToolBar { background: %1; border: none; spacing: %5; padding: %5; }"
		"QToolBar::separator { width: 1px; background: %4; margin: %7; }"
	).arg(col(c.window), col(c.surfaceAlt), col(c.text), col(c.border), px(4), px(6))
	 .arg(px(5), px(10), col(hover), px(8), px(26), col(c.accent), col(c.accentText));

	s += QString(
		"QPushButton { background: %1; color: %2; border: 1px solid %3; border-radius: %4; padding: %5 %6; min-height: %7; }"
		"QPushButton:hover { background: %8; }"
		"QPushButton:pressed { background: %9; }"
		"QPushButton:default, QPushButton:checked { background: %10; color: %11; border-color: %10; }"
		"QPushButton:disabled { color: %12; background: %13; }"
		"QToolButton { background: transparent; color: %2; border: 1px solid transparent; border-radius: %4; padding: %14; }"
		"QToolButton:hover { background: %8; border-color: %3; }"
		"QToolButton:pressed, QToolButton:checked { background: %9; }"
	).arg(col(c.surfaceAlt), col(c.text), col(c.border), px(7), px(5), px(14), px(18))
	 .arg(col(hover), col(pressed), col(c.accent), col(c.accentText), col(c.textMuted), col(c.surface), px(4));

	s += QString(
		"QLineEdit, QPlainTextEdit, QTextEdit, QAbstractSpinBox, QComboBox {"
		" background: %1; color: %2; border: 1px solid %3; border-radius: %4; padding: %5 %6;"
		" selection-background-color: %7; selection-color: %8; }"
		"QLineEdit:focus, QPlainTextEdit:focus, QAbstractSpinBox:focus, QComboBox:focus { border-color: %7; }"
		"QComboBox::drop-down { border: none; width: %9; }"
		"QComboBox QAbstractItemView { background: %10; color: %2; border: 1px solid %3; selection-background-color: %7; selection-color: %8; outline: 0; }"
		"QGroupBox { background: transparent; border: 1px solid %3; border-radius: %11; margin-top: %12; padding: %12 %6 %6 %6; }"
		"QGroupBox::title { subcontrol-origin: margin; left: %6; padding: 0 %5; color: %13; }"
		"QCheckBox, QRadioButton { spacing: %5; }"
	).arg(col(c.surface), col(c.text), col(c.border), px(7), px(4), px(8), col(c.accent), col(c.accentText), px(22))
	 .arg(col(c.surfaceAlt), px(10), px(10), col(c.textMuted));

	s += QString(
		"QTabWidget::pane { border: 1px solid %1; border-radius: %2; top: -1px; background: %3; }"
		"QTabBar::tab { background: transparent; color: %4; padding: %5 %6; margin-right: %7; border: none;"
		" border-top-left-radius: %2; border-top-right-radius: %2; }"
		"QTabBar::tab:selected { background: %3; color: %8; border: 1px solid %1; border-bottom-color: %3; }"
		"QTabBar::tab:hover:!selected { background: %9; }"
		"QDockWidget { color: %8; }"
		"QDockWidget::title { background: %10; padding: %5; border-radius: %2; }"
		"QStatusBar { background: %11; color: %4; }"
		"QScrollBar:vertical { background: transparent; width: %12; margin: 0; }"
		"QScrollBar::handle:vertical { background: %1; border-radius: %13; min-height: %14; }"
		"QScrollBar::handle:vertical:hover { background: %4; }"
		"QScrollBar:horizontal { background: transparent; height: %12; margin: 0; }"
		"QScrollBar::handle:horizontal { background: %1; border-radius: %13; min-width: %14; }"
		"QScrollBar::handle:horizontal:hover { background: %4; }"
		"QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }"
		"QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }"
	).arg(col(c.border), px(8), col(c.surface), col(c.textMuted), px(7), px(14), px(2), col(c.text), col(hover))
	 .arg(col(c.surfaceAlt), col(c.window), px(12), px(5), px(28));

	// Plugin panels (see VSTPluginFilterGUI.ui)
	s += QString(
		"#vstCard { background: %1; border: 1px solid %2; border-radius: %3; }"
		"#vstHeader { background: transparent; }"
		"#formatBadge { background: %4; color: %5; border-radius: %6; padding: %7 %8; font-weight: 600; }"
		"#vstCard #frame { background: %10; border: 1px solid %2; border-radius: %6; }"
		"#vstCard #warningTextEdit { background: %11; color: %12; border: 1px solid %13; border-radius: %6; }"
		"#monitorPanel { background: %10; border: 1px solid %2; border-radius: %3; }"
		"#monitorTitle { color: %9; font-weight: 600; }"
		"#liveDot[live=\"true\"] { background: %14; border-radius: %15; }"
		"#liveDot[live=\"false\"] { background: %9; border-radius: %15; }"
	).arg(col(c.surface), col(c.border), px(12), col(c.accent), col(c.accentText), px(6), px(2), px(8), col(c.textMuted))
	 .arg(col(c.window), col(c.dark ? QColor(0x3a, 0x30, 0x12) : QColor(0xff, 0xf4, 0xd0)), col(c.text), col(c.warn), col(c.ok), px(4));

	return s;
}
